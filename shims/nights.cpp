// Imports Nights.exe uses that the DiRT 3 shims do not cover.
#include <SDL3/SDL_keyboard.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <unistd.h>

#include "shim.h"
#include "vfs.h"

using namespace shim;

namespace shim {
uint32_t register_class(uint32_t wc, bool wide);
// SDL scancode -> Windows virtual-key code, 0 if none.
uint32_t virtual_key(int sc) {
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return 'A' + uint32_t(sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return '1' + uint32_t(sc - SDL_SCANCODE_1);
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return 0x70 + uint32_t(sc - SDL_SCANCODE_F1);
    switch (sc) {
        case SDL_SCANCODE_0: return '0';
        case SDL_SCANCODE_BACKSPACE: return 0x08;
        case SDL_SCANCODE_TAB: return 0x09;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return 0x0D;
        case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return 0x10;
        case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return 0x11;
        case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return 0x12;
        case SDL_SCANCODE_ESCAPE: return 0x1B;
        case SDL_SCANCODE_SPACE: return 0x20;
        case SDL_SCANCODE_PAGEUP: return 0x21;
        case SDL_SCANCODE_PAGEDOWN: return 0x22;
        case SDL_SCANCODE_END: return 0x23;
        case SDL_SCANCODE_HOME: return 0x24;
        case SDL_SCANCODE_LEFT: return 0x25;
        case SDL_SCANCODE_UP: return 0x26;
        case SDL_SCANCODE_RIGHT: return 0x27;
        case SDL_SCANCODE_DOWN: return 0x28;
        case SDL_SCANCODE_INSERT: return 0x2D;
        case SDL_SCANCODE_DELETE: return 0x2E;
        default: return 0;
    }
}
}

// ---- multimedia timers: a guest thread per timer calls the game's procedure ----
namespace {
struct Timer {
    uint32_t id, delay, proc, user;
    bool periodic;
    bool event;  // TIME_CALLBACK_EVENT_*: proc is an event handle
    std::atomic<bool> stop{false};
};
std::mutex g_timer_mu;
std::map<uint32_t, std::shared_ptr<Timer>> g_timers;
uint32_t g_next_timer = 1;
const auto g_start = std::chrono::steady_clock::now();

void timer_thread(X86* c) {
    const uint32_t id = rd32(c->esp + 4);
    std::shared_ptr<Timer> t;
    {
        std::lock_guard lk(g_timer_mu);
        t = g_timers[id];
    }
    auto next = std::chrono::steady_clock::now();
    while (t && !t->stop) {
        next += std::chrono::milliseconds(t->delay ? t->delay : 1);
        std::this_thread::sleep_until(next);
        if (t->stop) break;
        if (t->event) set_event(t->proc);
        else rt::invoke(c, t->proc, {t->id, 0, t->user, 0, 0}, true);  // LPTIMECALLBACK
        if (!t->periodic) break;
    }
    c->eax = 0;
    c->esp += 8;
}
}  // namespace

STDCALL(winmm, timeGetTime, 0) {
    using namespace std::chrono;
    return uint32_t(duration_cast<milliseconds>(steady_clock::now() - g_start).count() + 10000);
}
STDCALL(winmm, timeSetEvent, 5) {  // (delay, resolution, proc, user, flags)
    auto t = std::make_shared<Timer>();
    {
        std::lock_guard lk(g_timer_mu);
        t->id = g_next_timer++;
        t->delay = a[0];
        t->proc = a[2];
        t->user = a[3];
        t->periodic = a[4] & 1;
        t->event = a[4] & 0x30;
        g_timers[t->id] = t;
    }
    static const uint32_t entry = rt::alloc_thunk(&timer_thread);
    rt::start_thread(entry, t->id, 1u << 20, false, [](uint32_t) {});
    return t->id;
}
STDCALL(winmm, timeKillEvent, 1) {
    std::lock_guard lk(g_timer_mu);
    auto it = g_timers.find(a[0]);
    if (it == g_timers.end()) return 97;  // MMSYSERR_INVALPARAM
    it->second->stop = true;
    g_timers.erase(it);
    return 0;
}

// ---- windows ----
STDCALL(user32, RegisterClassA, 1) { return register_class(a[0] - 4, false); }  // WNDCLASSEX without cbSize
STDCALL(user32, SetCursor, 1) { return 0; }
STDCALL(user32, SetForegroundWindow, 1) { return 1; }
STDCALL(user32, GetKeyState, 1) {
    int n = 0;
    const bool* keys = SDL_GetKeyboardState(&n);
    for (int sc = 0; keys && sc < n; ++sc)
        if (keys[sc]) {
            const uint32_t vk = virtual_key(sc);
            const bool shift = a[0] == 0x10 && (sc == SDL_SCANCODE_LSHIFT || sc == SDL_SCANCODE_RSHIFT);
            const bool ctrl = a[0] == 0x11 && (sc == SDL_SCANCODE_LCTRL || sc == SDL_SCANCODE_RCTRL);
            const bool alt = a[0] == 0x12 && (sc == SDL_SCANCODE_LALT || sc == SDL_SCANCODE_RALT);
            if (vk == a[0] || shift || ctrl || alt) return 0xFFFF8000;  // held
        }
    return 0;
}
STDCALL(user32, GetCursorPos, 1) {
    wr64(a[0], 0);
    return 1;
}
STDCALL(shell32, ShellExecuteA, 6) { return 33; }

// ---- COM: only used to ask WMI which pads are XInput ----
STDCALL(ole32, CoInitialize, 1) { return 0; }
STDCALL(ole32, CoInitializeEx, 2) { return 0; }
STDCALL(ole32, CoUninitialize, 0) { return 0; }
STDCALL(ole32, CoSetProxyBlanket, 8) { return 0; }
STDCALL(ole32, CoCreateInstance, 5) {
    if (a[4]) wr32(a[4], 0);
    return 0x80040154;  // REGDB_E_CLASSNOTREG
}
STDCALL_ORD(oleaut32, 2, 1) {  // SysAllocString
    if (!a[0]) return 0;
    uint32_t n = 0;
    while (rd16(a[0] + 2 * n)) ++n;
    const uint32_t p = rt::heap_alloc(4 + 2 * n + 2);
    wr32(p, 2 * n);
    std::memcpy(rt::host_ptr(p + 4), rt::host_ptr(a[0]), 2 * n + 2);
    return p + 4;
}
STDCALL_ORD(oleaut32, 6, 1) {  // SysFreeString
    if (a[0]) rt::heap_free(a[0] - 4);
    return 0;
}

// ---- files ----
STDCALL(kernel32, MoveFileA, 2) {
    const std::string from = vfs::host_path(a.str(0)), to = vfs::host_path(a.str(1));
    vfs::invalidate(from.substr(0, from.rfind('/')));
    vfs::invalidate(to.substr(0, to.rfind('/')));
    return std::rename(from.c_str(), to.c_str()) == 0 ? 1 : 0;
}
STDCALL(kernel32, SetFileTime, 4) { return 1; }
