#!/usr/bin/env python3
# KChat read-only assets: texts, the multi-tap keymap, the BK4819 FSK register
# sequences.  ./gen_assets.py kchat_assets.bin kchat_assets.h
import os, sys
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "sdk") if os.path.isdir(os.path.join(HERE, "sdk")) else os.path.join(HERE, ".."))
from app_assets import Assets

a = Assets("KCHAT")
def packed(name, items):          # read with put_Ti(o, NAME, i): no room wasted on the longest string
    head = len(items); body = b""; at = {}
    for s in sorted(set(items), key=lambda x: (-len(x), x)):   # the longest first (then by name: the same file
        # every build); one that is the end of a stored
        z = s.encode("ascii") + b"\0"                     # one (with its NUL) points into it: SENT in NOT SENT
        k = body.find(z)
        if k < 0: k = len(body); body += z
        at[s] = head + k
    offs = [at[s] for s in items]
    assert max(offs) < 256
    a.raw(name, bytes(offs) + body)
    global PACKED_MAX
    PACKED_MAX = max(PACKED_MAX, max(len(s) for s in items) + 1)
PACKED_MAX = 0
a.table("T_MODE", ["ABC", "abc", "123"])
packed("T_STATE", ["RECEIVED", "SENDING ", "DELIVERED", "NOT DELIVERED", "NOT SENT", "SENT", "DIRECT MESSAGE"])
a.text("T_TO", "TO:")
a.text("T_ALL", "ALL")
a.text("T_NEW", "?")
a.text("T_CALL", "CALLSIGN")
a.text("T_SETCALL", "SET CALLSIGN")
a.text("T_FROM", "FROM:")
a.text("T_KEY_MENU", "MENU")
a.text("T_KEY_F", "F")
a.text("T_HINT_OPT", "OPT")
a.text("T_HINT_OK", "APPLY")
a.text("T_WRITE", "WRITE...")
a.text("T_HINT_SEE", "OPEN")
a.text("T_HINT_SEND", "SEND")
a.text("T_WRONG_BW", "WRONG BW")
a.text("T_WAIT", "WAIT ")
a.text("T_REPLY", "REPLY")
a.text("T_RESEND", "RESEND")
a.text("T_KEY_EXIT", "EXIT")
a.text("T_BACK", "BACK")
a.text("T_CHANGE", "SELECT")
a.text("T_VIA", " VIA ")
a.text("T_SETTINGS", "SETTINGS")
a.text("T_NEW_MSG", "MESSAGE")
a.text("T_KEY_M", "M")
a.table("T_MOMENT_KEY", ["M", "*", "F"])
packed("T_MOMENT", ["SENDING...", "DELETE"])   # [M], [F] ([*]: the mode as in its box - ABC abc 123)
packed("T_SET_ITEM", ["CALLSIGN", "GROUP DELIVERY", "REPEATS", "SOUND", "LED", "CLEAR CHAT"])
packed("T_STAT", ["GOOD FRAMES", "CRC ERRORS", "NEVER ENDED"])
packed("T_SET_VAL", ["ONE", "ALL", "OFF", "1", "2", "3", "ON", "OFF", "DISABLED"])

# multi-tap: each key's letters, the digit last (5 bytes a key, NUL padded)
KEYS = [" @#~0", ".,?!/-1", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9"]
a.raw("KEYMAP", b"".join(k.encode("ascii").ljust(8, b"\0") for k in KEYS))
a.const("KEYMAP_STRIDE", 8)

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
seq("SEQ_TX_END", [(0x02, 0x0000), (SEQ_DELAY, 30), (0x36, 0x0088)])   # then SEQ_RESET (the app runs it)
# code blobs: the helper library, then the screens, each with the list of its absolute
# addresses; last so the offsets above stay put
a.const("PACKED_MAX", PACKED_MAX)                # the longest packed string incl. NUL
lib = os.path.join(HERE, "blob_lib.bin")
if os.path.exists(lib):
    a.raw("BLOB_LIB", open(lib, "rb").read())
    sizes = []
    for name, sym in (("chat_blob.bin", "BLOB_CHAT"), ("view_blob.bin", "BLOB_VIEW"), ("set_blob.bin", "BLOB_SET")):
        data = open(os.path.join(HERE, name), "rb").read()
        a.raw(sym, data)
        sizes.append(len(data))
    a.const("BLOB_MAX", (os.path.getsize(lib) + max(sizes) + 3) & ~3)   # the library + the larger screen
a.main()
