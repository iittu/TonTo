#!/usr/bin/env python3
# CSS Finder read-only assets: the key map panel (key F).
#
# Each row is a key, drawn in a framed cell (x 0-39, normal font, centred),
# and what it does (normal font from x = 44: 11 characters of 7 px, then the
# page arrows). The strides are fixed: a text that does not fit stops the
# build, instead of losing its NUL. Five rows per page (the page number is in
# the status bar).
#
#   ./gen_assets.py cssfinder_assets.bin cssfinder_assets.h
import os, sys
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from app_assets import Assets

KEY_CHARS  = 5      # cell 40 px: 5 characters of 7 px
TEXT_CHARS = 11     # x 44-120: the page arrows use x 122-126

HELP = [
    ("UP/DN", "select tone"),
    ("MENU",  "write RX+TX"),
    ("*",     "write TX"),
    ("1",     "speaker"),
    ("2",     "clear list"),
    ("F",     "keys / page"),
    ("EXIT",  "quit"),
]

a = Assets("CSSFINDER")
a.table("HELP_KEY", [k for k, _ in HELP], stride=KEY_CHARS + 1)
a.table("HELP_TXT", [t for _, t in HELP], stride=TEXT_CHARS + 1)
a.const("HELP_COUNT", len(HELP))
if __name__ == "__main__":
    a.main()
