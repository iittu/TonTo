"""Exercise the resident K10 status, GPS/BLE menu and held-key first frame."""
import sys
from pathlib import Path

from k10_panel_elf import Radio, REGS


def run(path):
    r = Radio(path)
    frames = []
    r.hook("BACKLIGHT_TurnOn", lambda *_: None)
    r.hook("ST7565_BlitStatusLine", lambda *_: None)
    r.hook("ST7565_BlitFullScreen", lambda *_: frames.append("LCD"))
    def setbyte(sym, val):
        r.cpu.mem_write(r.sym[sym], bytes([val]))
    def bar():
        r.call("UI_DisplayStatus.part.0")
        return bytes(r.cpu.mem_read(r.sym["gStatusLine"], 128))
    setbyte("gSetting_k10_ble", 0)
    plain = bar()
    setbyte("gSetting_k10_ble", 1)
    bt = bar()
    assert plain[47:59] == bytes(r.cpu.mem_read(r.sym["gFontPttClassic"], 12))
    assert plain[:60] == bt[:60] and plain[67:] == bt[67:] and plain != bt

    setbyte("gMenuCategory", 0)
    setbyte("gMenuLevel", 1)
    r.call("UI_MENU_BuildView")
    for focus in (1,2,3):  # GPSpos, APRS, BLE
        setbyte("gMenuCursor", focus)
        r.call("MENU_ShowCurrentSetting")
        r.call("UI_DisplayMenu")
        fb = bytes(r.cpu.mem_read(r.sym["gFrameBuffer"], 896))
        for row in (1,2,3,4):
            assert fb[row*128:row*128+2] == b"\0\0"

    frames.clear()
    r.hook("APP_SlotInfo", lambda *_: r.cpu.reg_write(REGS[0], 1))
    r.hook("APP_WaitKeyRelease", lambda *_: frames.append("release"))
    r.hook("app_get_key.lto_priv.1", lambda *_: r.cpu.reg_write(REGS[0], 13))
    r.call("MAIN_ProcessKeys", 6, 1, 0)
    assert not frames
    r.call("MAIN_ProcessKeys", 6, 1, 1)
    assert frames == ["LCD", "release"]
    r.call("MAIN_ProcessKeys", 6, 0, 1)
    assert frames == ["LCD", "release"]
    print("CL and BLE pixels, GPS/BLE menu bounds, Apps first frame before release passed")


if __name__ == "__main__":
    run(Path(sys.argv[1]))
