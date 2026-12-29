#!/usr/bin/env python3
"""Loudness (RMS) per second of a NIGHTS_AUDIO_DUMP file (float stereo, 48 kHz)."""
import array, math, sys
a = array.array('f')
with open(sys.argv[1], 'rb') as f:
    a.frombytes(f.read())
print(len(a) // 96000, 's:', ' '.join(f'{math.sqrt(sum(x * x for x in a[s:s + 96000]) / 96000):.3f}'
                                      for s in range(0, len(a) - 95999, 96000)))
