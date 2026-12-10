#!/usr/bin/env python3
# KRelay read-only assets: texts, the callsign keys, the BK4819 FSK register sequences (as
# KChat's) and the screens' code blob. ./gen_assets.py krelay_assets.bin krelay_assets.h
import os, sys
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "sdk") if os.path.isdir(os.path.join(HERE, "sdk")) else os.path.join(HERE, ".."))
from app_assets import Assets

a = Assets("KRELAY")
def packed(name, items):                                  # one offset byte per string, then the strings
    offs, body = [], b""
    for it in items:
        offs.append(len(items) + len(body)); body += it.encode() + b"\0"
    a.raw(name, bytes(offs) + body)
a.text("T_KEY_F", "F")
a.text("T_KEY_M", "M")
a.text("T_KEY_STAR", "*")
a.text("T_KEY_MENU", "MENU")
a.text("T_KEY_EXIT", "EXIT")
a.text("T_OK", "OK")
a.text("T_BACK", "BACK")
a.text("T_SELECT", "SELECT")
a.text("T_STATIONS", "STATIONS")
a.text("T_SETTINGS", "SETTINGS")
a.text("T_RELAYED", "RELAYED ")
a.text("T_DROPPED", "DROPPED ")
a.text("T_TX", "TX ")
a.text("T_DBM", "-DBM")
a.text("T_ALL", "ALL")
a.text("T_NOTHING", "NOTHING RELAYED YET")
a.text("T_NOBODY", "NOBODY HEARD YET")
a.text("T_APPLY", "APPLY CALLSIGN")
a.text("T_CALL_1", "ENTER YOUR CALLSIGN")
a.text("T_CALL_2", "IT GOES WITH EVERY FRAME")
a.text("T_DELETE", "DELETE")
a.table("T_MODE", ["ABC", "123"])
packed("T_WHY", ["RELAY", "OFF", "LOW BAT", "TX LIMIT"])
packed("T_TYPE", ["MSG", "ACK", "?", "PING", "PONG"])   # (3: not sent by any K3 app)
packed("T_SET_ITEM", ["CALLSIGN", "RELAY", "MIN BATTERY", "TX LIMIT", "LED", "SCREEN"])
packed("T_RELAY_VAL", ["SLOT 1", "SLOT 2", "OFF"])
packed("T_PCT_VAL", ["OFF", "20%", "30%", "40%", "60%"])
packed("T_ONOFF", ["ON", "OFF"])
packed("T_SCREEN_VAL", ["ON RELAY", "KEYS ONLY"])   # lit at every relayed frame / only by a key (1.4: ON, AUTO OFF)
packed("T_STAT", ["GOOD FRAMES", "CRC ERRORS", "NEVER ENDED"])
a.table("KEYMAP", ["@#~0", ".,?!/-1", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9"])   # a callsign: capitals, digits and KChat's signs (no space)

# BK4819 FSK; 72-byte frames (36 words)
SEQ_DELAY = 0xFF
a.const("SEQ_DELAY", SEQ_DELAY)
def seq(name, pairs):
    a.u16(name, [w for pair in pairs for w in pair])
RESET = [(0x3F, 0x0000), (0x59, 0x0068), (SEQ_DELAY, 30), (0x30, 0x0000)]   # BK4819_ResetFSK
seq("SEQ_RESET", RESET)
# The modem as SMS for fun drives it (it works on these radios): the VFO's own filter (REG_43
# untouched, so the frame goes out and comes in with the same one), 72-byte frames (the only
# length the BK4829's CRC check is right for), a 7-byte preamble, FIFO-almost-full and
# RX-finished interrupts only, and a full re-arm after every frame.
MODEM = [
    (0x70, 0x00C3),             # Tone2 on (the BK4829 value of the UV-K1)
    (0x72, 0x3065),             # Tone2 1200 baud
    (0x58, 0x00C1),             # FSK 1.2K TX/RX
    (0x5C, 0x5665),             # hardware CRC on
    (0x5D, 0x4700),             # 72 data bytes
    (0x5E, 0x3204),             # FIFO thresholds (4 words)
]
seq("SEQ_SETUP", MODEM + RESET)                      # before tx_set_params
seq("SEQ_RX", [                                     # after SEQ_SETUP: BK4819_PrepareFSKReceive
    (0x02, 0x0000), (0x3F, 0x0000),
    (0x37, 0x9F1F), (0x30, 0x0000), (0x30, 0xBFF1),   # BK4819_RX_TurnOn
    (0x3F, 0x3000),             # RX finished | FIFO almost full
    (0x59, 0x4068), (0x59, 0x3068),                   # clear RX FIFO, RX on
])
seq("SEQ_TX_LOAD", [(SEQ_DELAY, 30), (0x3F, 0x8000), (0x59, 0x8068), (0x59, 0x0068)])
seq("SEQ_TX_GO", [(SEQ_DELAY, 20), (0x59, 0x2868)])
seq("SEQ_TX_END", [(0x02, 0x0000), (SEQ_DELAY, 30)] + RESET + [(0x36, 0x0088)])
# code blobs, last: the helper library, then the two screen parts, each with the list of its absolute addresses
lib = os.path.join(HERE, "blob_lib.bin")
if os.path.exists(lib):
    a.raw("BLOB_LIB", open(lib, "rb").read())
    sizes = []
    for name, sym in (("scr_a.bin", "BLOB_A"), ("scr_b.bin", "BLOB_B")):
        data = open(os.path.join(HERE, name), "rb").read(); sizes.append(len(data))
        a.raw(sym, data)
    a.const("BLOB_MAX", (os.path.getsize(lib) + max(sizes) + 3) & ~3)   # the library + the larger part: what the stack holds
else:
    for sym in ("BLOB_LIB", "BLOB_A", "BLOB_B"): a.raw(sym, b"\0\0")
    a.const("BLOB_MAX", 4)
a.main()
