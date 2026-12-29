#!/usr/bin/env python3
"""Writes cases.txt: every SSE/MMX instruction Nights.exe uses, register and [eax] memory forms.
eax = scratch pointer, ecx = integer source, edx = integer result."""
import os
two_x = ('movq movsd movss movapd movaps movups movdqa movlpd paddw paddd paddsw paddusb paddusw psubb psubd psubsw pand por pxor '
         'packuswb packssdw pavgb pavgw pmaddwd pmullw pmulhw pmaxsw punpcklbw punpckhbw unpcklpd unpckhpd mulsd addsd subsd divsd sqrtsd '
         'mulpd addpd subpd mulps addps subps andpd andnpd orpd orps xorpd xorps pcmpeqd pcmpgtb paddq psubq cvtdq2pd cvtsi2sd').split()
shifts = dict(psllq=(1, 13, 52, 64), psrlq=(1, 12, 52, 64), psraw=(1, 4, 15, 16), psrad=(1, 7, 31, 32), psrlw=(1, 8, 15, 16))
mmx_ok = ('movq paddw paddd paddsw paddusb paddusw psubb psubd psubsw pand por pxor packuswb packssdw pavgb pavgw pmaddwd pmullw pmulhw '
          'pmaxsw punpcklbw punpckhbw pcmpeqd pcmpgtb paddq psubq').split()
out = []
def case(name, asm): out.append(f'{name} | {asm}')
for m in two_x:
    if m == 'cvtsi2sd':
        case(m + '_r', 'cvtsi2sd xmm0, ecx'); case(m + '_m', 'cvtsi2sd xmm0, dword ptr [eax]'); continue
    size = dict(movsd='qword', movss='dword', movlpd='qword', mulsd='qword', addsd='qword', subsd='qword', divsd='qword',
                sqrtsd='qword', cvtdq2pd='qword').get(m, 'xmmword')
    if m != 'movlpd': case(m + '_xx', f'{m} xmm0, xmm1')
    if m == 'movq': size = 'qword'
    case(m + '_xm', f'{m} xmm0, {size} ptr [eax]')
    if m in ('movq', 'movsd', 'movss', 'movapd', 'movaps', 'movups', 'movdqa', 'movlpd'):
        case(m + '_mx', f'{m} {size} ptr [eax], xmm1')
for m in mmx_ok:
    case(m + '_mm', f'{m} mm0, mm1'); case(m + '_mmm', f'{m} mm0, {"dword" if m == "punpcklbw" else "qword"} ptr [eax]')
for m, ks in shifts.items():
    for k in ks:
        case(f'{m}_x{k}', f'{m} xmm0, {k}'); case(f'{m}_mm{k}', f'{m} mm0, {k}')
    case(m + '_xx', f'{m} xmm0, xmm1'); case(m + '_mm', f'{m} mm0, mm1')
for k in (0x00, 0x1B, 0x4E, 0xB1, 0xE4, 0x55, 0xEE, 0x44):
    for m in ('pshufd', 'pshuflw', 'pshufhw', 'shufps'):
        case(f'{m}_{k}', f'{m} xmm0, xmm1, {k}')
    case(f'pshufw_{k}', f'pshufw mm0, mm1, {k}')
for k in (0, 1, 2, 3):
    case(f'shufpd_{k}', f'shufpd xmm0, xmm1, {k}')
for k in range(8):
    case(f'cmpsd_{k}', f'cmpsd xmm0, xmm1, {k}'); case(f'cmppd_{k}', f'cmppd xmm0, xmm1, {k}')
case('cmpsd_m', 'cmpsd xmm0, qword ptr [eax], 1')
for m in ('comisd', 'ucomisd'):
    case(m, f'{m} xmm0, xmm1; sete dl; setb dh; setp cl')
for k in range(8):
    case(f'pextrw_x{k}', f'pextrw edx, xmm1, {k}'); case(f'pinsrw_x{k}', f'pinsrw xmm0, ecx, {k}')
    case(f'pextrw_mm{k}', f'pextrw edx, mm1, {k}'); case(f'pinsrw_mm{k}', f'pinsrw mm0, ecx, {k}')
for name, asm in (('movd_xr', 'movd xmm0, ecx'), ('movd_rx', 'movd edx, xmm1'), ('movd_xm', 'movd xmm0, dword ptr [eax]'),
                  ('movd_mx', 'movd dword ptr [eax], xmm1'), ('movd_mr', 'movd mm0, ecx'), ('movd_rm', 'movd edx, mm1'),
                  ('movd_mmm', 'movd mm0, dword ptr [eax]'), ('movd_mm_store', 'movd dword ptr [eax], mm1'),
                  ('movq_store_mm', 'movq qword ptr [eax], mm1'), ('pmovmskb_x', 'pmovmskb edx, xmm1'),
                  ('pmovmskb_mm', 'pmovmskb edx, mm1'), ('cvtsd2si', 'cvtsd2si edx, xmm1'), ('cvttsd2si', 'cvttsd2si edx, xmm1'),
                  ('cvtps2pi', 'cvtps2pi mm0, xmm1'), ('cvtps2pi_m', 'cvtps2pi mm0, qword ptr [eax]')):
    case(name, asm)
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cases.txt'), 'w').write('\n'.join(out) + '\n')
print(len(out), 'cases')
