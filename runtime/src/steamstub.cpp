// The Steam copy of Nights.exe has its code section encrypted by Valve's SteamStub
// wrapper (variant 2.1). The recompiled code replaces the instructions, but the game
// still reads tables that live in that section, so the loader decrypts it in memory
// from the player's own file. Nothing is written to disk and no key is stored here:
// the keys come out of the file's own payload. Format as documented by Steamless.
// The offsets below belong to the one build this port was recompiled from (the
// loader checks the file's sha256 first).
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "recomp/sha256.h"
#include "steamstub.h"

namespace rt {
namespace {

constexpr const char* kWrappedSha = "6395ad7027cb4b606534f763d815a8c3b0cbcac442b230fb6541f432bca16c3e";
constexpr const char* kCodeSha = "2351b3ae5ce678930ecd7488413fa6b52f01fe7883b62ffcd9de7bb85ce0025d";
constexpr uint32_t kBindRva = 0x23B1000, kBindRaw = 0x540600;
constexpr uint32_t kHeaderRva = 0x23B2AEC, kHeaderSize = 0x300, kHeaderKey = 0xC61AAE06;
constexpr uint32_t kAesKeyAt = 0xFD8, kAesIvAt = 0x1E4, kStolenAt = 0x1F4, kCodeSizeAt = 0xA98;
constexpr uint32_t kCodeRaw = 0x400;

uint32_t rd(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }

// Each word is XORed with the previous encrypted word; returns the last one.
uint32_t stub_xor(uint8_t* p, size_t n, uint32_t key) {
    for (size_t i = 0; i + 4 <= n; i += 4) {
        const uint32_t v = rd(p + i), out = v ^ key;
        std::memcpy(p + i, &out, 4);
        key = v;
    }
    return key;
}

// AES-256, decryption only (FIPS-197).
struct Aes256 {
    uint8_t sbox[256], inv[256], rk[240];
    static uint8_t dbl(uint8_t a) { return uint8_t((a << 1) ^ ((a >> 7) * 0x1B)); }
    static uint8_t mul(uint8_t a, uint8_t b) {
        uint8_t r = 0;
        for (; b; b >>= 1, a = dbl(a))
            if (b & 1) r ^= a;
        return r;
    }
    explicit Aes256(const uint8_t* key) {
        uint8_t p = 1, q = 1;
        do {  // p runs through GF(2^8), q is its inverse
            p = uint8_t(p ^ dbl(p));
            q ^= uint8_t(q << 1); q ^= uint8_t(q << 2); q ^= uint8_t(q << 4);
            if (q & 0x80) q ^= 0x09;
            auto rot = [](uint8_t x, int s) { return uint8_t((x << s) | (x >> (8 - s))); };
            sbox[p] = uint8_t(q ^ rot(q, 1) ^ rot(q, 2) ^ rot(q, 3) ^ rot(q, 4) ^ 0x63);
        } while (p != 1);
        sbox[0] = 0x63;
        for (int i = 0; i < 256; ++i) inv[sbox[i]] = uint8_t(i);
        std::memcpy(rk, key, 32);
        uint8_t rcon = 1;
        for (int i = 8; i < 60; ++i) {
            uint8_t t[4];
            std::memcpy(t, rk + 4 * (i - 1), 4);
            if (i % 8 == 0) {
                const uint8_t a = t[0];
                t[0] = uint8_t(sbox[t[1]] ^ rcon); t[1] = sbox[t[2]]; t[2] = sbox[t[3]]; t[3] = sbox[a];
                rcon = dbl(rcon);
            } else if (i % 8 == 4) {
                for (auto& b : t) b = sbox[b];
            }
            for (int k = 0; k < 4; ++k) rk[4 * i + k] = uint8_t(rk[4 * (i - 8) + k] ^ t[k]);
        }
    }
    void decrypt(uint8_t* s) const {
        auto add = [&](int r) { for (int i = 0; i < 16; ++i) s[i] ^= rk[16 * r + i]; };
        add(14);
        for (int round = 13; round >= 0; --round) {
            uint8_t t[16];
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r) t[4 * ((c + r) % 4) + r] = inv[s[4 * c + r]];  // InvShiftRows, InvSubBytes
            std::memcpy(s, t, 16);
            add(round);
            if (!round) break;
            for (int c = 0; c < 4; ++c) {  // InvMixColumns
                uint8_t* x = s + 4 * c;
                const uint8_t a = x[0], b = x[1], d = x[2], e = x[3];
                x[0] = uint8_t(mul(a, 14) ^ mul(b, 11) ^ mul(d, 13) ^ mul(e, 9));
                x[1] = uint8_t(mul(a, 9) ^ mul(b, 14) ^ mul(d, 11) ^ mul(e, 13));
                x[2] = uint8_t(mul(a, 13) ^ mul(b, 9) ^ mul(d, 14) ^ mul(e, 11));
                x[3] = uint8_t(mul(a, 11) ^ mul(b, 13) ^ mul(d, 9) ^ mul(e, 14));
            }
        }
    }
};

}  // namespace

bool is_wrapped_exe(const std::string& sha256) { return sha256 == kWrappedSha; }

bool unwrap_exe(std::vector<uint8_t>& file, std::string& error) {
    auto at = [&](uint32_t rva) { return file.data() + (rva - kBindRva + kBindRaw); };
    std::vector<uint8_t> header(at(kHeaderRva), at(kHeaderRva) + kHeaderSize);
    const uint32_t key = stub_xor(header.data(), header.size(), kHeaderKey);
    const uint32_t payload_rva = rd(header.data() + 9 * 4) - 0x400000, payload_size = rd(header.data() + 10 * 4);
    if (payload_rva < kBindRva || uint64_t(payload_rva - kBindRva) + kBindRaw + payload_size > file.size() || payload_size != 0x1000) {
        error = "unexpected SteamStub header";
        return false;
    }
    std::vector<uint8_t> payload(at(payload_rva), at(payload_rva) + payload_size);
    stub_xor(payload.data(), payload.size(), key);
    const uint32_t size = rd(payload.data() + kCodeSizeAt);
    if (size % 16 || size < 16 || uint64_t(kCodeRaw) + size > file.size()) { error = "unexpected SteamStub code size"; return false; }

    const Aes256 aes(payload.data() + kAesKeyAt);
    uint8_t chain[16];
    std::memcpy(chain, payload.data() + kAesIvAt, 16);
    aes.decrypt(chain);  // the stored IV is itself encrypted
    std::vector<uint8_t> data(16 + size);
    std::memcpy(data.data(), payload.data() + kStolenAt, 16);
    std::memcpy(data.data() + 16, file.data() + kCodeRaw, size);
    for (size_t i = 0; i < data.size(); i += 16) {  // CBC
        uint8_t cipher[16];
        std::memcpy(cipher, data.data() + i, 16);
        aes.decrypt(data.data() + i);
        for (int k = 0; k < 16; ++k) data[i + k] ^= chain[k];
        std::memcpy(chain, cipher, 16);
    }
    if (recomp::sha256_hex(data.data(), size) != kCodeSha) { error = "the decrypted code does not match the recompiled build"; return false; }
    std::memcpy(file.data() + kCodeRaw, data.data(), size);
    return true;
}

}  // namespace rt
