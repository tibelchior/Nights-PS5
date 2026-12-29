// Compares runtime/include/recomp/mmx.h with the real instructions (x86-64 host).
#include <mmintrin.h>
#include <xmmintrin.h>
#include <stdio.h>
#include <stdlib.h>
#include "recomp/mmx.h"
static uint64_t rnd(void) {
    static const uint16_t edge[] = {0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF};
    uint64_t v = 0;
    for (int k = 0; k < 4; ++k) v |= (uint64_t)(uint16_t)((rand() & 1) ? edge[rand() & 7] : rand()) << (16 * k);
    return v;
}
#define CHECK(name, native, ours) do { uint64_t n_ = (uint64_t)(native), o_ = (ours); if (n_ != o_) { \
    printf("%s a=%016llx b=%016llx native=%016llx ours=%016llx\n", name, (unsigned long long)a, (unsigned long long)b, \
           (unsigned long long)n_, (unsigned long long)o_); return 1; } } while (0)
#define M(v) ((__m64)(v))
int main(void) {
    for (int i = 0; i < 200000; ++i) {
        const uint64_t a = rnd(), b = rnd(), n = (uint64_t)(rand() % 70);
        CHECK("paddb", _mm_add_pi8(M(a), M(b)), mmx_paddb(a, b));
        CHECK("paddw", _mm_add_pi16(M(a), M(b)), mmx_paddw(a, b));
        CHECK("paddd", _mm_add_pi32(M(a), M(b)), mmx_paddd(a, b));
        CHECK("psubb", _mm_sub_pi8(M(a), M(b)), mmx_psubb(a, b));
        CHECK("psubw", _mm_sub_pi16(M(a), M(b)), mmx_psubw(a, b));
        CHECK("psubd", _mm_sub_pi32(M(a), M(b)), mmx_psubd(a, b));
        CHECK("paddsb", _mm_adds_pi8(M(a), M(b)), mmx_paddsb(a, b));
        CHECK("paddsw", _mm_adds_pi16(M(a), M(b)), mmx_paddsw(a, b));
        CHECK("psubsb", _mm_subs_pi8(M(a), M(b)), mmx_psubsb(a, b));
        CHECK("psubsw", _mm_subs_pi16(M(a), M(b)), mmx_psubsw(a, b));
        CHECK("paddusb", _mm_adds_pu8(M(a), M(b)), mmx_paddusb(a, b));
        CHECK("paddusw", _mm_adds_pu16(M(a), M(b)), mmx_paddusw(a, b));
        CHECK("psubusb", _mm_subs_pu8(M(a), M(b)), mmx_psubusb(a, b));
        CHECK("psubusw", _mm_subs_pu16(M(a), M(b)), mmx_psubusw(a, b));
        CHECK("pavgb", _mm_avg_pu8(M(a), M(b)), mmx_pavgb(a, b));
        CHECK("pavgw", _mm_avg_pu16(M(a), M(b)), mmx_pavgw(a, b));
        CHECK("psadbw", _mm_sad_pu8(M(a), M(b)), mmx_psadbw(a, b));
        CHECK("pminub", _mm_min_pu8(M(a), M(b)), mmx_pminub(a, b));
        CHECK("pmaxub", _mm_max_pu8(M(a), M(b)), mmx_pmaxub(a, b));
        CHECK("pminsw", _mm_min_pi16(M(a), M(b)), mmx_pminsw(a, b));
        CHECK("pmaxsw", _mm_max_pi16(M(a), M(b)), mmx_pmaxsw(a, b));
        CHECK("pmullw", _mm_mullo_pi16(M(a), M(b)), mmx_pmullw(a, b));
        CHECK("pmulhw", _mm_mulhi_pi16(M(a), M(b)), mmx_pmulhw(a, b));
        CHECK("pmulhuw", _mm_mulhi_pu16(M(a), M(b)), mmx_pmulhuw(a, b));
        CHECK("pmaddwd", _mm_madd_pi16(M(a), M(b)), mmx_pmaddwd(a, b));
        CHECK("pcmpeqb", _mm_cmpeq_pi8(M(a), M(b)), mmx_pcmpeqb(a, b));
        CHECK("pcmpeqw", _mm_cmpeq_pi16(M(a), M(b)), mmx_pcmpeqw(a, b));
        CHECK("pcmpeqd", _mm_cmpeq_pi32(M(a), M(b)), mmx_pcmpeqd(a, b));
        CHECK("pcmpgtb", _mm_cmpgt_pi8(M(a), M(b)), mmx_pcmpgtb(a, b));
        CHECK("pcmpgtw", _mm_cmpgt_pi16(M(a), M(b)), mmx_pcmpgtw(a, b));
        CHECK("pcmpgtd", _mm_cmpgt_pi32(M(a), M(b)), mmx_pcmpgtd(a, b));
        CHECK("punpcklbw", _mm_unpacklo_pi8(M(a), M(b)), mmx_punpcklbw(a, b));
        CHECK("punpcklwd", _mm_unpacklo_pi16(M(a), M(b)), mmx_punpcklwd(a, b));
        CHECK("punpckldq", _mm_unpacklo_pi32(M(a), M(b)), mmx_punpckldq(a, b));
        CHECK("punpckhbw", _mm_unpackhi_pi8(M(a), M(b)), mmx_punpckhbw(a, b));
        CHECK("punpckhwd", _mm_unpackhi_pi16(M(a), M(b)), mmx_punpckhwd(a, b));
        CHECK("punpckhdq", _mm_unpackhi_pi32(M(a), M(b)), mmx_punpckhdq(a, b));
        CHECK("packsswb", _mm_packs_pi16(M(a), M(b)), mmx_packsswb(a, b));
        CHECK("packuswb", _mm_packs_pu16(M(a), M(b)), mmx_packuswb(a, b));
        CHECK("packssdw", _mm_packs_pi32(M(a), M(b)), mmx_packssdw(a, b));
        CHECK("psllw", _mm_sll_pi16(M(a), M(n)), mmx_psllw(a, n));
        CHECK("pslld", _mm_sll_pi32(M(a), M(n)), mmx_pslld(a, n));
        CHECK("psllq", _mm_sll_si64(M(a), M(n)), mmx_psllq(a, n));
        CHECK("psrlw", _mm_srl_pi16(M(a), M(n)), mmx_psrlw(a, n));
        CHECK("psrld", _mm_srl_pi32(M(a), M(n)), mmx_psrld(a, n));
        CHECK("psrlq", _mm_srl_si64(M(a), M(n)), mmx_psrlq(a, n));
        CHECK("psraw", _mm_sra_pi16(M(a), M(n)), mmx_psraw(a, n));
        CHECK("psrad", _mm_sra_pi32(M(a), M(n)), mmx_psrad(a, n));
        CHECK("pmovmskb", _mm_movemask_pi8(M(a)), mmx_pmovmskb(a));
        CHECK("pshufw", _mm_shuffle_pi16(M(a), 0x1B), mmx_pshufw(a, 0x1B));
        CHECK("pshufw", _mm_shuffle_pi16(M(a), 0xD8), mmx_pshufw(a, 0xD8));
    }
    puts("mmx: all operations match");
    return 0;
}
