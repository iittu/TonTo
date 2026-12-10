#!/usr/bin/env python3
# Copyright 2026 Georgi Dobrishinov. Licensed under the Apache License, Version 2.0 (see LICENSE).
# Thermo read-only assets: the texts, served from external flash by asset_read.
#   ./gen_assets.py thermo_assets.bin thermo_assets.h
import os, sys
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
# the SDK: sdk/ in this repository, or App/apps/ when the folder sits in the firmware tree
sys.path.insert(0, os.path.join(HERE, "sdk") if os.path.isdir(os.path.join(HERE, "sdk")) else os.path.join(HERE, ".."))
from app_assets import Assets

a = Assets("THERMO")
a.table("T_TITLE", ["TEMP", "GRAPH", "SETUP", "SELECT RADIO"])   # the page's name (its number: 1/3 2/3 3/3 beside it)
a.table("T_KEY",   ["CHIP/HEAT", "ACTUAL TEMP", "OFFSET", "MODEL", "UPTIME"])
a.table("T_MODEL", ["UV-K1", "UV-K5 V3"])
a.table("T_START", ["WARM START ", "COLD START "])
a.table("T_LBL",   ["MIN", "MAX", "NOW"])
a.table("T_HINT",  ["UP/DN OFFSET", "0 MODEL", "1 C>F", "1 F>C"])
a.text("T_SETTLING", "SETTLING ")
a.text("T_OF10",     "/10 MIN")
a.text("T_STABLE",   "= STABLE")
a.text("T_PERHOUR",  "/H")
a.text("T_MINUTES",  " MIN")
a.text("T_SEL1",     "1  UV-K1")
a.text("T_SEL2",     "2  UV-K5 V3")

# Bitmaps, LCD column bytes (bit 0 = top pixel), drawn straight into the frame buffer.
def bitmap(rows):
    """'#' = pixel on; rows top to bottom, up to 8 rows per page; returns pages."""
    out = []
    for page in range(0, len(rows), 8):
        part = rows[page:page + 8]
        for x in range(len(rows[0])):
            out.append(sum(1 << y for y, r in enumerate(part) if r[x] == "#"))
    return out

UP = ["...#....",                                          # 8 wide like the thermometer:
      "..###...",                                          # every icon is 8 column bytes
      ".#####..",
      "#######.",
      "..###...",
      "..###...",
      "..###..."]
a.u8("B_ARROW", bitmap(UP) + bitmap(UP[::-1]))          # up, then down (8 bytes each)
a.u8("B_THERMO", bitmap(["..####..",                     # 8 x 16: top page, bottom page;
                         ".#....#.",                     # a 2-pixel column in the tube
                         ".#....#.",
                         ".#.##.#.",
                         ".#.##.#.",
                         ".#.##.#.",
                         ".#.##.#.",
                         ".#.##.#.",
                         ".#.##.#.",
                         ".#.##.#.",
                         "#.####.#",
                         "#.####.#",
                         "#.####.#",
                         "#.####.#",
                         ".#....#.",
                         "..####..",]))
a.main()
