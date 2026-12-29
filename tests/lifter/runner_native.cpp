// Differential runner without an emulator: the case's bytes (register and [eax]
// forms decode the same in 64-bit mode) run natively, under Rosetta on Apple
// silicon, against the lifted C from the same random state.
#include <sys/mman.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "case_table.h"
#include "recomp/ops.h"

extern "C" {
uint8_t* recomp_mem = nullptr;
static bool g_bad = false;
void recomp_call(X86*, uint32_t) { g_bad = true; }
void recomp_unimpl(X86*, uint32_t, const char*) { g_bad = true; }
void recomp_trap(X86*, uint32_t, const char*) { g_bad = true; }
void recomp_cpuid(X86*) { g_bad = true; }
uint64_t recomp_rdtsc(void) { return 0; }
void recomp_div_error(X86*, uint32_t) { g_bad = true; }
fp_t recomp_rdf80(uint32_t) { return 0; }
void recomp_wrf80(uint32_t, fp_t) {}
}

struct State {
    uint8_t xmm[8][16];
    uint64_t mm[8];
    uint64_t rax, rcx, rdx;
};
static_assert(sizeof(State) == 216);

// Stub: load xmm0/1, mm0/1, ecx, edx, rax from *rdi; the case; store them back.
static void run_native(const LifterCase& k, State* s) {
    static uint8_t* page = (uint8_t*)mmap(nullptr, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
    uint8_t* p = page;
    auto emit = [&](std::initializer_list<int> b) { for (int v : b) *p++ = uint8_t(v); };
    emit({0x0F, 0x10, 0x07, 0x0F, 0x10, 0x4F, 0x10});              // movups xmm0,[rdi]; xmm1,[rdi+16]
    emit({0x0F, 0x6F, 0x87, 0x80, 0, 0, 0});                       // movq mm0,[rdi+128]
    emit({0x0F, 0x6F, 0x8F, 0x88, 0, 0, 0});                       // movq mm1,[rdi+136]
    emit({0x48, 0x8B, 0x87, 0xC0, 0, 0, 0});                       // mov rax,[rdi+192]
    emit({0x48, 0x8B, 0x8F, 0xC8, 0, 0, 0});                       // mov rcx,[rdi+200]
    emit({0x48, 0x8B, 0x97, 0xD0, 0, 0, 0});                       // mov rdx,[rdi+208]
    memcpy(p, k.code, k.len);
    p += k.len;
    emit({0x0F, 0x11, 0x07, 0x0F, 0x11, 0x4F, 0x10});              // movups [rdi],xmm0; [rdi+16],xmm1
    emit({0x0F, 0x7F, 0x87, 0x80, 0, 0, 0});
    emit({0x0F, 0x7F, 0x8F, 0x88, 0, 0, 0});
    emit({0x48, 0x89, 0x8F, 0xC8, 0, 0, 0});                       // mov [rdi+200],rcx
    emit({0x48, 0x89, 0x97, 0xD0, 0, 0, 0});                       // mov [rdi+208],rdx
    emit({0x0F, 0x77, 0xC3});                                      // emms; ret
    ((void (*)(State*))page)(s);
}

static uint64_t g_seed = 1;
static uint64_t rnd() {
    uint64_t z = (g_seed += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
static void fill(uint8_t* p, int bytes, int kind) {  // 0 bytes, 1 floats, 2 doubles
    for (int i = 0; i < bytes;) {
        if (kind == 0) { static const uint8_t e[] = {0, 1, 0x7F, 0x80, 0xFF}; p[i++] = rnd() & 1 ? uint8_t(rnd()) : e[rnd() % 5]; }
        else if (kind == 1) { const float v = rnd() % 8 ? float(int64_t(rnd() % 2000001) - 1000000) / 128 : float(int(rnd() % 3) - 1); memcpy(p + i, &v, 4); i += 4; }
        else { const double v = rnd() % 8 ? double(int64_t(rnd() % 2000001) - 1000000) / 128 : double(int(rnd() % 3) - 1); memcpy(p + i, &v, 8); i += 8; }
    }
}

int main() {
    alignas(16) static uint8_t mem[64], nmem[64];
    int failed = 0;
    for (uint32_t i = 0; i < lifter_case_count; ++i) {
        const LifterCase& k = lifter_cases[i];
        const bool pd = strstr(k.name, "sd") || strstr(k.name, "pd");
        const bool ps = strstr(k.name, "ps") != nullptr || strstr(k.name, "ss_");
        for (int it = 0; it < 4000; ++it) {
            const int kind = it & 1 ? (pd ? 2 : ps ? 1 : 0) : 0;
            State n{};
            fill(&n.xmm[0][0], 32, kind);
            fill((uint8_t*)n.mm, 16, 0);
            fill(mem, sizeof mem, kind);
            memcpy(nmem, mem, sizeof mem);
            n.rcx = uint32_t(rnd());
            n.rdx = uint32_t(rnd());
            static X86 c;
            memset(&c, 0, sizeof c);
            memcpy(c.xmm, n.xmm, 32);
            memcpy(c.mm, n.mm, 16);
            c.ecx = uint32_t(n.rcx);
            c.edx = uint32_t(n.rdx);
            c.mxcsr = 0x1F80;
            n.rax = (uint64_t)nmem;
            recomp_mem = mem - 0x1000;
            c.eax = 0x1000;
            static uint32_t stack[16];
            c.esp = uint32_t(0x1000 + 48);
            g_bad = false;
            k.live(&c);
            run_native(k, &n);
            const bool ok = !g_bad && !memcmp(c.xmm, n.xmm, 32) && !memcmp(c.mm, n.mm, 16) && c.ecx == uint32_t(n.rcx) &&
                            c.edx == uint32_t(n.rdx) && !memcmp(mem, nmem, 40);
            if (!ok) {
                ++failed;
                printf("FAIL %s: %s%s\n", k.name, k.asm_text, g_bad ? " (not translated)" : "");
                break;
            }
        }
    }
    printf("%u cases, %d failed\n", lifter_case_count, failed);
    return failed != 0;
}
