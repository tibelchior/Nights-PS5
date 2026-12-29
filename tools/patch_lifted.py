#!/usr/bin/env python3
"""Two branches that must flip when the game updates once per frame (60 fps).

From Colon-D's nights-60-fps mod (github.com/Colon-D/nights-60-fps): without the
second update, the Soft Museum and the ground of S.S. Dream need the first update to
take the path the second one took, and the title screen cheats likewise.
"""
import glob, re, sys

BRANCHES = ("00569DDC", "00509E67")
done = set()
for path in glob.glob("generated/lift/src/gen_*.c"):
    text = open(path).read()
    for address in BRANCHES:
        pattern = r"(/\* %s: jnz 0x[0-9A-F]+ \*/\n\s*)if \(\(uint8_t\)fa != \(uint8_t\)fb\)" % address
        text, n = re.subn(pattern, r"\1extern int nights_fps60;\n    if (((uint8_t)fa != (uint8_t)fb) != nights_fps60)", text)
        if n:
            open(path, "w").write(text)
            done.add(address)
if done != set(BRANCHES):
    sys.exit("patch_lifted: branches not found: %s" % (set(BRANCHES) - done))

# The C runtime's "is it Inf/NaN?" helpers answer in ZF, and the math routine
# called next reads it. The lifter does not carry flags out through a ret, so
# that routine saw a stale ZF: sqrt(4) could return 4, which dropped the 180
# degree turn in keyframe blends and drew characters upside down.
HELPERS = ("00689645", "00689688")
done = set()
RET = "c->esp += 4; return;"
for path in glob.glob("generated/lift/src/gen_*.c"):
    text = open(path).read()
    for address in HELPERS:
        start = text.find("void f_%s(X86* c) {" % address)
        if start < 0:
            continue
        end = text.index("\n}\n", start)
        parts = text[start:end].split(RET)
        if len(parts) != 3:
            sys.exit("patch_lifted: %s: expected two returns" % address)
        # First ret: an ordinary number (ZF clear). Second: Inf or NaN (ZF set).
        body = parts[0] + "c->eflags &= ~0x40u; " + RET + parts[1] + "c->eflags |= 0x40u; " + RET + parts[2]
        text = text[:start] + body + text[end:]
        open(path, "w").write(text)
        done.add(address)
if done != set(HELPERS):
    sys.exit("patch_lifted: helpers not found: %s" % (set(HELPERS) - done))
