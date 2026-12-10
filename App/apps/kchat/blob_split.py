#!/usr/bin/env python3
# A screen linked behind the helper library at 0x0 and at 0x1000: the words that differ by
# exactly 0x1000 are absolute addresses. Writes the library (the first lib_len bytes, checked to
# be the same as an earlier screen's) and the screen part: its bytes padded to 4, then the
# addresses' offsets in the whole image (u16 each) and their count (u16).
#   blob_split.py a_0x0.bin a_0x1000.bin lib_len lib.bin part.bin
import os, struct, sys
a = open(sys.argv[1], 'rb').read(); b = open(sys.argv[2], 'rb').read(); L = int(sys.argv[3], 0)
assert len(a) == len(b) and L % 4 == 0
a += b'\0' * (-len(a) % 4); b += b'\0' * (-len(b) % 4)
rel = []
for o in range(0, len(a), 4):
    x, y = struct.unpack_from('<I', a, o)[0], struct.unpack_from('<I', b, o)[0]
    if x == y: continue
    if (y - x) & 0xFFFFFFFF != 0x1000: sys.exit(f'{sys.argv[1]}: word at {o:#x} differs by {(y - x) & 0xFFFFFFFF:#x}')
    rel.append(o)
lib, part = a[:L], a[L:]
if os.path.exists(sys.argv[4]):
    if open(sys.argv[4], 'rb').read() != lib: sys.exit('the library differs between the screens')
else:
    open(sys.argv[4], 'wb').write(lib)
open(sys.argv[5], 'wb').write(part + b''.join(struct.pack('<H', o) for o in rel) + struct.pack('<H', len(rel)))
print(f'{sys.argv[5]}: {len(part)} B, {len(rel)} addresses')
