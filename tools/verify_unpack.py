#!/usr/bin/env python3
"""Compare the Steam exe with its unwrapped copy, section by section."""
import struct, sys, math, hashlib, collections

def load(path):
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    opt = struct.unpack_from('<H', d, pe + 20)[0]
    entry = struct.unpack_from('<I', d, pe + 40)[0]
    secs = {}
    for i in range(n):
        o = pe + 24 + opt + 40 * i
        vs, va, rs, ro = struct.unpack_from('<IIII', d, o + 8)
        secs[d[o:o + 8].split(b'\0')[0].split(b'\xaa')[0].decode()] = (va, d[ro:ro + rs])
    return d, entry, secs

def entropy(b):
    c = collections.Counter(b)
    return -sum(v / len(b) * math.log2(v / len(b)) for v in c.values())

a, ea, sa = load(sys.argv[1])
b, eb, sb = load(sys.argv[2])
print('entry', hex(ea), '->', hex(eb))
print('sha256', hashlib.sha256(b).hexdigest())
for name, (va, data) in sb.items():
    old = sa[name][1]
    print(f'{name:8} va={va:#x} size={len(data):#x} same={data == old} entropy {entropy(old):.2f} -> {entropy(data):.2f}')
va, text = sb['.text']
base = 0x400000
o = eb - va
print('entry bytes', text[o:o + 16].hex(' ') if 0 <= o < len(text) else 'outside .text')
print('function prologues (55 8B EC):', text.count(b'\x55\x8b\xec'))
