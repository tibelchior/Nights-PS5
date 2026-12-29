/* MMX (and the SSE additions on MMX registers) as portable C on 64-bit values.
 * The registers are kept apart from the x87 stack: the game's MMX routines end
 * in EMMS, so the aliasing of the real CPU is never observed. */
#ifndef RECOMP_MMX_H
#define RECOMP_MMX_H
#include <math.h>
#include <stdint.h>

typedef union M64 {
    uint8_t b[8]; int8_t sb[8]; uint16_t w[4]; int16_t sw[4];
    uint32_t u[2]; int32_t i[2]; float f[2]; uint64_t q;
} M64;

static inline int32_t mmx_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

#define MMX_LANES(name, lane, n, expr)                                  \
    static inline uint64_t mmx_##name(uint64_t a, uint64_t b) {         \
        M64 x, y, r; x.q = a; y.q = b;                                  \
        for (int k = 0; k < n; ++k) r.lane[k] = (expr);                 \
        return r.q;                                                     \
    }
MMX_LANES(paddb, b, 8, (uint8_t)(x.b[k] + y.b[k]))
MMX_LANES(paddw, w, 4, (uint16_t)(x.w[k] + y.w[k]))
MMX_LANES(paddd, u, 2, x.u[k] + y.u[k])
MMX_LANES(psubb, b, 8, (uint8_t)(x.b[k] - y.b[k]))
MMX_LANES(psubw, w, 4, (uint16_t)(x.w[k] - y.w[k]))
MMX_LANES(psubd, u, 2, x.u[k] - y.u[k])
MMX_LANES(paddsb, sb, 8, (int8_t)mmx_clamp(x.sb[k] + y.sb[k], -128, 127))
MMX_LANES(paddsw, sw, 4, (int16_t)mmx_clamp(x.sw[k] + y.sw[k], -32768, 32767))
MMX_LANES(psubsb, sb, 8, (int8_t)mmx_clamp(x.sb[k] - y.sb[k], -128, 127))
MMX_LANES(psubsw, sw, 4, (int16_t)mmx_clamp(x.sw[k] - y.sw[k], -32768, 32767))
MMX_LANES(paddusb, b, 8, (uint8_t)mmx_clamp(x.b[k] + y.b[k], 0, 255))
MMX_LANES(paddusw, w, 4, (uint16_t)mmx_clamp(x.w[k] + y.w[k], 0, 65535))
MMX_LANES(psubusb, b, 8, (uint8_t)mmx_clamp(x.b[k] - y.b[k], 0, 255))
MMX_LANES(psubusw, w, 4, (uint16_t)mmx_clamp(x.w[k] - y.w[k], 0, 65535))
MMX_LANES(pavgb, b, 8, (uint8_t)((x.b[k] + y.b[k] + 1) >> 1))
MMX_LANES(pavgw, w, 4, (uint16_t)((x.w[k] + y.w[k] + 1) >> 1))
MMX_LANES(pminub, b, 8, x.b[k] < y.b[k] ? x.b[k] : y.b[k])
MMX_LANES(pmaxub, b, 8, x.b[k] > y.b[k] ? x.b[k] : y.b[k])
MMX_LANES(pminsw, sw, 4, x.sw[k] < y.sw[k] ? x.sw[k] : y.sw[k])
MMX_LANES(pmaxsw, sw, 4, x.sw[k] > y.sw[k] ? x.sw[k] : y.sw[k])
MMX_LANES(pmullw, w, 4, (uint16_t)(x.sw[k] * y.sw[k]))
MMX_LANES(pmulhw, w, 4, (uint16_t)((x.sw[k] * y.sw[k]) >> 16))
MMX_LANES(pmulhuw, w, 4, (uint16_t)(((uint32_t)x.w[k] * y.w[k]) >> 16))
MMX_LANES(pmaddwd, u, 2, (uint32_t)(x.sw[2 * k] * y.sw[2 * k]) + (uint32_t)(x.sw[2 * k + 1] * y.sw[2 * k + 1]))
MMX_LANES(pcmpeqb, b, 8, x.b[k] == y.b[k] ? 0xFF : 0)
MMX_LANES(pcmpeqw, w, 4, x.w[k] == y.w[k] ? 0xFFFF : 0)
MMX_LANES(pcmpeqd, u, 2, x.u[k] == y.u[k] ? 0xFFFFFFFFu : 0)
MMX_LANES(pcmpgtb, b, 8, x.sb[k] > y.sb[k] ? 0xFF : 0)
MMX_LANES(pcmpgtw, w, 4, x.sw[k] > y.sw[k] ? 0xFFFF : 0)
MMX_LANES(pcmpgtd, u, 2, x.i[k] > y.i[k] ? 0xFFFFFFFFu : 0)
MMX_LANES(punpcklbw, b, 8, (k & 1) ? y.b[k >> 1] : x.b[k >> 1])
MMX_LANES(punpcklwd, w, 4, (k & 1) ? y.w[k >> 1] : x.w[k >> 1])
MMX_LANES(punpckldq, u, 2, (k & 1) ? y.u[0] : x.u[0])
MMX_LANES(punpckhbw, b, 8, (k & 1) ? y.b[4 + (k >> 1)] : x.b[4 + (k >> 1)])
MMX_LANES(punpckhwd, w, 4, (k & 1) ? y.w[2 + (k >> 1)] : x.w[2 + (k >> 1)])
MMX_LANES(punpckhdq, u, 2, (k & 1) ? y.u[1] : x.u[1])
MMX_LANES(packsswb, sb, 8, (int8_t)mmx_clamp(k < 4 ? x.sw[k] : y.sw[k - 4], -128, 127))
MMX_LANES(packuswb, b, 8, (uint8_t)mmx_clamp(k < 4 ? x.sw[k] : y.sw[k - 4], 0, 255))
MMX_LANES(packssdw, sw, 4, (int16_t)mmx_clamp(k < 2 ? x.i[k] : y.i[k - 2], -32768, 32767))
#undef MMX_LANES

static inline uint64_t mmx_psadbw(uint64_t a, uint64_t b) {
    M64 x, y; x.q = a; y.q = b; uint32_t s = 0;
    for (int k = 0; k < 8; ++k) s += x.b[k] > y.b[k] ? x.b[k] - y.b[k] : y.b[k] - x.b[k];
    return s;
}
static inline uint32_t mmx_pmovmskb(uint64_t a) {
    uint32_t m = 0;
    for (int k = 0; k < 8; ++k) m |= (uint32_t)((a >> (8 * k + 7)) & 1) << k;
    return m;
}
static inline uint64_t mmx_pshufw(uint64_t a, unsigned imm) {
    M64 s, r; s.q = a;
    for (int k = 0; k < 4; ++k) r.w[k] = s.w[(imm >> (2 * k)) & 3];
    return r.q;
}
static inline uint64_t mmx_pinsrw(uint64_t a, uint32_t v, unsigned imm) {
    M64 r; r.q = a; r.w[imm & 3] = (uint16_t)v; return r.q;
}

#define MMX_SHIFT(name, lane, n, bits, expr, over)                      \
    static inline uint64_t mmx_##name(uint64_t a, uint64_t count) {     \
        M64 x, r; x.q = a;                                              \
        const int s = count >= bits ? bits : (int)count;                \
        for (int k = 0; k < n; ++k) r.lane[k] = s == bits ? (over) : (expr); \
        return r.q;                                                     \
    }
MMX_SHIFT(psllw, w, 4, 16, (uint16_t)(x.w[k] << s), 0)
MMX_SHIFT(pslld, u, 2, 32, x.u[k] << s, 0)
MMX_SHIFT(psrlw, w, 4, 16, (uint16_t)(x.w[k] >> s), 0)
MMX_SHIFT(psrld, u, 2, 32, x.u[k] >> s, 0)
MMX_SHIFT(psraw, sw, 4, 16, (int16_t)(x.sw[k] >> s), (int16_t)(x.sw[k] >> 15))
MMX_SHIFT(psrad, i, 2, 32, x.i[k] >> s, x.i[k] >> 31)
#undef MMX_SHIFT
static inline uint64_t mmx_psllq(uint64_t a, uint64_t n) { return n >= 64 ? 0 : a << n; }
static inline uint64_t mmx_psrlq(uint64_t a, uint64_t n) { return n >= 64 ? 0 : a >> n; }

/* float pair to int32 pair; out of range and NaN give the x86 "indefinite" value */
static inline int32_t mmx_f2i(float v) {
    return v >= -2147483648.0f && v < 2147483648.0f ? (int32_t)v : (int32_t)0x80000000u;
}
static inline uint64_t mmx_cvttps2pi(float a, float b) {
    M64 r; r.i[0] = mmx_f2i(a); r.i[1] = mmx_f2i(b); return r.q;
}
static inline uint64_t mmx_cvtps2pi(float a, float b) {
    return mmx_cvttps2pi(nearbyintf(a), nearbyintf(b)); /* follows the host rounding mode */
}
#endif
