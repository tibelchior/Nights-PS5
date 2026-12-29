// DirectSound8 on SDL3: the game's buffers live in guest memory (it Locks and
// writes them), and SDL's audio thread mixes the playing ones at 48 kHz stereo.
// Adapted from the Interstate '76 port's mixer.
// NIGHTS_TRACE_SOUND=1 logs buffers; NIGHTS_AUDIO_DUMP=<file> also saves the mix (raw float stereo).
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include "../shim.h"
#if defined(__PROSPERO__)
#include "../../platform/ps5/ps5_console.h"
#endif

using namespace shim;

namespace {
constexpr int kRate = 48000;
constexpr uint32_t DS_OK = 0, DSERR_INVALIDPARAM = 0x80070057, DSERR_NODRIVER = 0x88780078, E_NOINTERFACE = 0x80004002;

struct Memory {
    uint32_t guest;
    explicit Memory(uint32_t bytes) : guest(rt::heap_alloc(bytes + 16, true)) {}
    ~Memory() { rt::heap_free(guest); }
};
struct Buffer {
    std::shared_ptr<Memory> mem;  // shared by duplicates
    uint32_t bytes = 0, freq = 0, refs = 1;
    int ch = 1, bits = 16, rate = 22050, align = 2;
    bool primary = false, playing = false, looping = false;
    double pos = 0;  // play position in frames
    int32_t volume = 0, pan = 0;
};
std::mutex g_mu;
std::map<uint32_t, std::shared_ptr<Buffer>> g_buffers;  // guest object -> buffer
uint32_t g_vt_ds, g_vt_buf;
bool g_trace_sound = false;

std::shared_ptr<Buffer> buf(uint32_t g) {
    auto it = g_buffers.find(g);
    return it == g_buffers.end() ? nullptr : it->second;
}
float db_gain(int32_t v) { return v <= -10000 ? 0.0f : std::pow(10.0f, float(v) / 2000.0f); }

// The game's sounds add up past full scale on a busy moment, and cutting the peaks
// off crackles. Leave headroom, and turn the volume down for as long as a peak
// would still not fit: at once on the way down, over about 0.2 s back up.
constexpr float kMaster = 0.7f, kCeiling = 0.98f, kRecover = 1.0f / (0.2f * kRate);
void limit(float* out, int frames) {
    static float gain = 1.0f, loudest = 0.0f;
    static uint32_t held = 0, count = 0;
    for (int i = 0; i < frames; ++i) {
        float& l = out[i * 2];
        float& r = out[i * 2 + 1];
        const float peak = std::max(std::fabs(l), std::fabs(r)) * kMaster;
        loudest = std::max(loudest, peak);
        gain += (1.0f - gain) * kRecover;
        if (peak * gain > kCeiling) gain = kCeiling / peak;
        if (gain < 0.99f) ++held;
        l *= kMaster * gain;
        r *= kMaster * gain;
    }
    if ((count += uint32_t(frames)) >= kRate * 20u) {  // tells loudness from other causes
        rt::log("audio: loudest %.2f of full scale, turned down for %u ms of the last 20 s", loudest, held / (kRate / 1000));
        loudest = 0.0f;
        held = count = 0;
    }
}

void mix(float* out, int frames) {
    std::fill(out, out + frames * 2, 0.0f);
    std::lock_guard lk(g_mu);
    for (auto& [g, b] : g_buffers) {
        if (!b->playing || b->primary || !b->mem) continue;
        const uint32_t total = b->bytes / uint32_t(b->align);
        if (!total) continue;
        const double step = double(b->freq ? b->freq : uint32_t(b->rate)) / kRate;
        const float gain = db_gain(b->volume);
        const float gl = gain * (b->pan > 0 ? db_gain(-b->pan) : 1.0f), gr = gain * (b->pan < 0 ? db_gain(b->pan) : 1.0f);
        const uint8_t* mem = rt::host_ptr(b->mem->guest);
        auto sample = [&](uint32_t f, int c) -> float {
            const uint8_t* p = mem + size_t(f) * size_t(b->align) + size_t(c) * size_t(b->bits / 8);
            return b->bits == 8 ? (float(*p) - 128.0f) / 128.0f : float(int16_t(p[0] | p[1] << 8)) / 32768.0f;
        };
        for (int i = 0; i < frames; ++i) {
            if (b->pos >= total) {
                if (!b->looping) { b->playing = false; b->pos = 0; break; }
                b->pos = std::fmod(b->pos, double(total));
            }
            const uint32_t f0 = uint32_t(b->pos), f1 = f0 + 1 < total ? f0 + 1 : (b->looping ? 0 : f0);
            const float t = float(b->pos - f0);
            const float l0 = sample(f0, 0), l1 = sample(f1, 0);
            const float r0 = b->ch > 1 ? sample(f0, 1) : l0, r1 = b->ch > 1 ? sample(f1, 1) : l1;
            out[i * 2] += (l0 + (l1 - l0) * t) * gl;
            out[i * 2 + 1] += (r0 + (r1 - r0) * t) * gr;
            b->pos += step;
        }
    }
    limit(out, frames);
}

void SDLCALL feed(void*, SDL_AudioStream* stream, int need, int) {
    static FILE* dump = std::getenv("NIGHTS_AUDIO_DUMP") ? std::fopen(std::getenv("NIGHTS_AUDIO_DUMP"), "wb") : nullptr;
    float block[512 * 2];
    while (need > 0) {
        const int frames = std::min(512, (need + 7) / 8);
        mix(block, frames);
        SDL_PutAudioStreamData(stream, block, frames * 8);
        if (dump) std::fwrite(block, 8, size_t(frames), dump);
        need -= frames * 8;
    }
}

#if defined(__PROSPERO__)
// SDL has no PS5 audio driver: the console's output thread asks for 16-bit blocks.
void fill_console(int16_t* out, int count, void*) {
    float block[512 * 2];
    while (count > 0) {
        const int frames = std::min(512, count);
        mix(block, frames);
        for (int i = 0; i < frames * 2; ++i) out[i] = int16_t(block[i] * 32767.0f);
        out += frames * 2;
        count -= frames;
    }
}
#endif

bool start_output() {
    static const bool ok = [] {
        g_trace_sound = std::getenv("NIGHTS_TRACE_SOUND") != nullptr;
#if defined(__PROSPERO__)
        if (!ps5::audio_start(fill_console, nullptr)) { rt::log("audio: the console output did not open"); return false; }
        rt::log("audio: console output open");
#else
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kRate};
        SDL_AudioStream* s = nullptr;
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)) s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, nullptr);
        if (!s) { rt::log("audio: %s", SDL_GetError()); return false; }
        SDL_ResumeAudioStreamDevice(s);
        rt::log("audio: 48 kHz stereo output open");
#endif
        return true;
    }();
    return ok;
}

#define M(name, n)                                                                              \
    static uint32_t name##_impl(X86* c, const shim::Args& a);                                   \
    static void name(X86* c) { const shim::Args a{c}; const uint32_t r = name##_impl(c, a);     \
                               c->eax = r; c->esp += 4 + 4 * (n); }                             \
    static uint32_t name##_impl([[maybe_unused]] X86* c, [[maybe_unused]] const shim::Args& a)

uint32_t new_obj(uint32_t vt) {
    const uint32_t o = rt::heap_alloc(8, true);
    wr32(o, vt);
    return o;
}

// IDirectSound8
M(ds_QI, 3) { wr32(a[2], a[0]); return DS_OK; }
M(ds_AddRef, 1) { return 1; }
M(ds_Release, 1) { return 0; }
M(ds_CreateSoundBuffer, 4) {
    const uint32_t desc = a[1], wfx = rd32(desc + 16);
    auto b = std::make_shared<Buffer>();
    b->primary = (rd32(desc + 4) & 1) != 0;
    if (!b->primary) {
        b->bytes = rd32(desc + 8);
        if (!b->bytes || !wfx) return DSERR_INVALIDPARAM;
        b->ch = std::clamp<int>(rd16(wfx + 2), 1, 2);
        b->rate = int(rd32(wfx + 4));
        b->bits = rd16(wfx + 14) == 8 ? 8 : 16;
        b->align = std::max<int>(rd16(wfx + 12), b->ch * b->bits / 8);
        b->mem = std::make_shared<Memory>(b->bytes);
        if (b->bits == 8) std::memset(rt::host_ptr(b->mem->guest), 0x80, b->bytes);
    }
    const uint32_t o = new_obj(g_vt_buf);
    if (g_trace_sound)
        rt::log("audio: buffer %08X %s %u bytes, %d ch %d bit %d Hz", o, b->primary ? "primary" : "secondary", b->bytes, b->ch, b->bits, b->rate);
    std::lock_guard lk(g_mu);
    g_buffers[o] = b;
    wr32(a[2], o);
    return DS_OK;
}
M(ds_GetCaps, 2) {
    const uint32_t p = a[1];
    for (uint32_t i = 4; i < 96; i += 4) wr32(p + i, 0);
    wr32(p + 4, 0xF1F);  // primary and secondary, mono and stereo, 8 and 16 bit
    wr32(p + 8, 100);
    wr32(p + 12, 200000);
    return DS_OK;
}
M(ds_DuplicateSoundBuffer, 3) {
    const uint32_t o = new_obj(g_vt_buf);
    std::lock_guard lk(g_mu);
    auto from = buf(a[1]);
    if (!from) return DSERR_INVALIDPARAM;
    auto b = std::make_shared<Buffer>(*from);
    b->playing = false;
    b->pos = 0;
    b->refs = 1;
    g_buffers[o] = b;
    wr32(a[2], o);
    return DS_OK;
}
M(ds_SetCooperativeLevel, 3) { return DS_OK; }
M(ds_Compact, 1) { return DS_OK; }
M(ds_GetSpeakerConfig, 2) { wr32(a[1], 4); return DS_OK; }  // stereo
M(ds_SetSpeakerConfig, 2) { return DS_OK; }
M(ds_Initialize, 2) { return DS_OK; }
M(ds_VerifyCertification, 2) { wr32(a[1], 0); return DS_OK; }

// IDirectSoundBuffer8
M(b_QI, 3) {
    const uint32_t iid = rd32(a[1]);
    if (iid == 0x6825A449 || iid == 0x279AFA85) {  // IDirectSoundBuffer8, IDirectSoundBuffer
        std::lock_guard lk(g_mu);
        if (auto b = buf(a[0])) ++b->refs;
        wr32(a[2], a[0]);
        return DS_OK;
    }
    rt::log("audio: interface %08X not offered", iid);
    wr32(a[2], 0);
    return E_NOINTERFACE;
}
M(b_AddRef, 1) { std::lock_guard lk(g_mu); auto b = buf(a[0]); return b ? ++b->refs : 0; }
M(b_Release, 1) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b) return 0;
    const uint32_t n = --b->refs;
    if (!n) g_buffers.erase(a[0]);
    return n;
}
M(b_GetCaps, 2) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b) return DSERR_INVALIDPARAM;
    wr32(a[1] + 4, b->primary ? 1 : 0x100F8);  // software, frequency, pan, volume, accurate position
    wr32(a[1] + 8, b->bytes);
    wr32(a[1] + 12, 0);
    wr32(a[1] + 16, 0);
    return DS_OK;
}
M(b_GetCurrentPosition, 3) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b) return DSERR_INVALIDPARAM;
    const uint32_t play = b->bytes ? (uint32_t(b->pos) * uint32_t(b->align)) % b->bytes : 0;
    const uint32_t ahead = (b->freq ? b->freq : uint32_t(b->rate)) / 50 * uint32_t(b->align);  // 20 ms
    if (a[1]) wr32(a[1], play);
    if (a[2]) wr32(a[2], b->bytes ? (play + ahead) % b->bytes : 0);
    return DS_OK;
}
M(b_GetFormat, 4) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b) return DSERR_INVALIDPARAM;
    if (a[1] && a[2] >= 16) {
        wr16(a[1], 1);
        wr16(a[1] + 2, uint16_t(b->ch));
        wr32(a[1] + 4, uint32_t(b->rate));
        wr32(a[1] + 8, uint32_t(b->rate * b->align));
        wr16(a[1] + 12, uint16_t(b->align));
        wr16(a[1] + 14, uint16_t(b->bits));
        if (a[2] >= 18) wr16(a[1] + 16, 0);
    }
    if (a[3]) wr32(a[3], 18);
    return DS_OK;
}
M(b_GetVolume, 2) { std::lock_guard lk(g_mu); auto b = buf(a[0]); wr32(a[1], uint32_t(b ? b->volume : 0)); return DS_OK; }
M(b_GetPan, 2) { std::lock_guard lk(g_mu); auto b = buf(a[0]); wr32(a[1], uint32_t(b ? b->pan : 0)); return DS_OK; }
M(b_GetFrequency, 2) { std::lock_guard lk(g_mu); auto b = buf(a[0]); wr32(a[1], b ? (b->freq ? b->freq : uint32_t(b->rate)) : 0); return DS_OK; }
M(b_GetStatus, 2) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    wr32(a[1], b && b->playing ? (1 | (b->looping ? 4 : 0)) : 0);
    return DS_OK;
}
M(b_Initialize, 3) { return DS_OK; }
M(b_Lock, 8) {  // (offset, bytes, ptr1, bytes1, ptr2, bytes2, flags)
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b || !b->mem) return DSERR_INVALIDPARAM;
    uint32_t off = a[1], n = a[2];
    if (a[7] & 1) off = (uint32_t(b->pos) * uint32_t(b->align)) % b->bytes;  // from the write cursor
    if (a[7] & 2) n = b->bytes;                                             // whole buffer
    off %= b->bytes;
    n = std::min(n, b->bytes);
    const uint32_t first = std::min(n, b->bytes - off);
    wr32(a[3], b->mem->guest + off);
    wr32(a[4], first);
    if (a[5]) wr32(a[5], n > first ? b->mem->guest : 0);
    if (a[6]) wr32(a[6], n - first);
    return DS_OK;
}
M(b_Play, 4) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b) return DSERR_INVALIDPARAM;
    if (!b->primary) { b->playing = true; b->looping = (a[3] & 1) != 0; }
    return DS_OK;
}
M(b_SetCurrentPosition, 2) {
    std::lock_guard lk(g_mu);
    auto b = buf(a[0]);
    if (!b) return DSERR_INVALIDPARAM;
    b->pos = double(a[1] / uint32_t(b->align));
    return DS_OK;
}
M(b_SetFormat, 2) { return DS_OK; }  // primary buffer: the mix is always 48 kHz stereo
M(b_SetVolume, 2) { std::lock_guard lk(g_mu); if (auto b = buf(a[0])) b->volume = std::clamp(int32_t(a[1]), -10000, 0); return DS_OK; }
M(b_SetPan, 2) { std::lock_guard lk(g_mu); if (auto b = buf(a[0])) b->pan = std::clamp(int32_t(a[1]), -10000, 10000); return DS_OK; }
M(b_SetFrequency, 2) { std::lock_guard lk(g_mu); if (auto b = buf(a[0])) b->freq = a[1]; return DS_OK; }
M(b_Stop, 1) { std::lock_guard lk(g_mu); if (auto b = buf(a[0])) b->playing = false; return DS_OK; }
M(b_Unlock, 5) { return DS_OK; }
M(b_Restore, 1) { return DS_OK; }
M(b_SetFX, 4) { return DS_OK; }
M(b_AcquireResources, 4) { return DS_OK; }
M(b_GetObjectInPath, 5) { return E_NOINTERFACE; }

uint32_t vtable(std::initializer_list<recomp_fn> fns) {
    const uint32_t vt = rt::heap_alloc(uint32_t(fns.size()) * 4, true);
    uint32_t i = 0;
    for (recomp_fn f : fns) wr32(vt + 4 * i++, rt::alloc_thunk(f));
    return vt;
}
}  // namespace

STDCALL_ORD(dsound, 11, 3) {  // DirectSoundCreate8(guid, IDirectSound8**, outer)
    if (!start_output()) return DSERR_NODRIVER;
    static const uint32_t object = [] {
        g_vt_ds = vtable({ds_QI, ds_AddRef, ds_Release, ds_CreateSoundBuffer, ds_GetCaps, ds_DuplicateSoundBuffer, ds_SetCooperativeLevel,
                          ds_Compact, ds_GetSpeakerConfig, ds_SetSpeakerConfig, ds_Initialize, ds_VerifyCertification});
        g_vt_buf = vtable({b_QI, b_AddRef, b_Release, b_GetCaps, b_GetCurrentPosition, b_GetFormat, b_GetVolume, b_GetPan, b_GetFrequency,
                           b_GetStatus, b_Initialize, b_Lock, b_Play, b_SetCurrentPosition, b_SetFormat, b_SetVolume, b_SetPan,
                           b_SetFrequency, b_Stop, b_Unlock, b_Restore, b_SetFX, b_AcquireResources, b_GetObjectInPath});
        return new_obj(g_vt_ds);
    }();
    wr32(a[1], object);
    return DS_OK;
}
