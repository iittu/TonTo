#!/usr/bin/env python3
import math
import os
import struct
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from app_assets import Assets

TITLE = "Sonde DFM17"
UI = [
    ("T_TITLE", TITLE),
    ("T_NOPOS", "no position"),
    ("T_ALT", "ALT "),
    ("T_M", "m"),
    ("T_TEMP", "T "),
    ("T_C", "C "),
    ("T_BAT", "BAT "),
    ("T_V", "V"),
    ("T_FRAME", "FRAME "),
    ("T_VS", " VS"),
    ("T_HS", "HS "),
    ("T_HDG", "m/s HDG "),
    ("T_DBM", "dBm"),
    ("T_KHZ", "kHz"),
]
a = Assets("SONDE_DFM17")
ui_size = 0
for name, value in UI:
    pad = -(len(value) + 1) % 4
    a.text(name, value + "\0" * pad)
    ui_size += len(value) + 1 + pad
a.const("UI_SIZE", ui_size)
a.const("T_TITLE_CHARS", len(TITLE))
a.u8("BMP_SIGNAL", [0x08, 0x1C, 0x1C, 0x08, 0x00, 0x22, 0x1C, 0x41, 0x22, 0x1C])
a.u8("BMP_SPK", [0x1C, 0x1C, 0x3E, 0x7F, 0x00, 0x22, 0x1C, 0x41, 0x22, 0x1C])
a.u8("BMP_F", [0x3E, 0x7F, 0x41, 0x75, 0x75, 0x75, 0x7D, 0x7F, 0x3E, 0x00])
a.const("ICON_W", 10)
a.u16("ATT_REG13", [0x03DF, 0x03DD, 0x03DB, 0x03D9, 0x0379, 0x0139])
a.const("ATT_COUNT", 6)
ATT_REC = 16
ATT_LBL = ["ATT 0dB", "ATT 6dB", "ATT 15dB", "ATT 27dB", "ATT BYP", "ATT BYP+"]
a.raw("ATT_LBL", b"".join((bytes([128 - 4 * len(s)]) + s.encode()).ljust(ATT_REC, b"\0")
                          for s in ATT_LBL))
a.const("ATT_REC", ATT_REC)

# EPCOS B57540G0502 NTC resistance (ohms) from -80 C to +50 C in 2.5 C steps.
# Steinhart-Hart polyfit from dfm09mod.c: 1/T = p0 + p1*ln(R) + p2*ln(R)^2 + p3*ln(R)^3.
P0 = 1.09698417e-03
P1 = 2.39564629e-04
P2 = 2.48821437e-06
P3 = 5.84354921e-08


def ntc_r(temp_c):
    target_inv_t = 1.0 / (temp_c + 273.15)
    lo, hi = math.log(100.0), math.log(5000000.0)
    for _ in range(60):
        mid = 0.5 * (lo + hi)
        inv_t = P0 + P1 * mid + P2 * mid * mid + P3 * mid * mid * mid
        if inv_t > target_inv_t:
            hi = mid
        else:
            lo = mid
    return round(math.exp(0.5 * (lo + hi)))


temps_10 = list(range(-800, 501, 50))
a.const("NTC_N", len(temps_10))
a.const("NTC_OFS10", 800)
a.const("NTC_STEP10", 50)
a.raw("NTC_TAB", b"".join(struct.pack("<I", ntc_r(t10 / 10.0)) for t10 in temps_10))
a.main()
