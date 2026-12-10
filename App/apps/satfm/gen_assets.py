#!/usr/bin/env python3
# Sat FM read-only assets: screen strings, the pass cosine and the CTCSS list.
#
#   ./gen_assets.py satfm_assets.bin satfm_assets.h
#
# COS_Q15 is one quadrant of the pass cosine, Q15, 65 entries:
# cos(i * pi / 2 / 64) for i = 0..64, with +1 stored as 32767 and the last
# entry forced to 0 so mid-pass is an exact null. satfm_doppler.h consumes it.
# Rounding is half away from zero, matching lround() of a positive value, so
# the host test builds the same table.
#
# CTCSS is CTCSS_Options from App/dcs.c, hertz times 10, in the same order
# (67.0 Hz first, 254.1 Hz last). Index 0 in the app is OFF and is not stored.
import math, os, sys
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from app_assets import Assets

def q15_half_up(x):
    return int(math.floor(x + 0.5))

def cosine_quadrant():
    quad = []
    for i in range(65):
        if i == 64:
            quad.append(0)
        else:
            quad.append(q15_half_up(math.cos(i * math.pi / 128.0) * 32767.0))
    return quad

# App/dcs.c CTCSS_Options, Hz * 10. Do not reorder: the channel's tx_code is an index here.
CTCSS_HZ10 = [
     670,  693,  719,  744,  770,  797,  825,  854,  885,  915,
     948,  974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273,
    1318, 1365, 1413, 1462, 1514, 1567, 1598, 1622, 1655, 1679,
    1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995,
    2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541,
]

quad = cosine_quadrant()
if quad[0] != 32767 or quad[64] != 0 or quad[32] != 23170:
    sys.exit(f"cosine quadrant endpoints changed: {quad[0]}, {quad[32]}, {quad[64]}")

a = Assets("SATFM")
a.text("T_SAT", "Sat FM")
a.text("T_RX", "RX ")
a.text("T_TX", "TX ")
a.text("T_CT", "CT ")
a.text("T_OFF", "OFF")
a.text("T_DUR", "DUR ")
a.text("T_SQL", "SQL ")
a.text("T_AOS", "AOS ")
a.text("T_EOS", "EOS ")
a.text("T_SET", "SET")
a.text("T_RUN", "RUN")
a.text("T_END", "END")
a.text("T_DENY", "DENY")
a.text("T_HZ", " Hz")
a.text("T_MIN", " min")
a.text("T_NEXT", "* NEXT")
a.text("T_GO", "M GO")
a.i16("COS_Q15", quad)
a.u16("CTCSS", CTCSS_HZ10)
a.main()
