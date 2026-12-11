"""Exercise the resident K10 status, GPS/BLE menu and held-key first frame."""
import sys
from pathlib import Path

from k10_panel_elf import Radio, REGS


def run(path):
    r = Radio(path)
    r.nor.extend(b"\xff" * (0x200000-len(r.nor)))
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
    assert plain[:59] == bt[:59] and plain[66:] == bt[66:] and plain != bt

    # Replay valid/void RMC via the real USART1 DMA consumer and draw the LCD.
    r.cpu.mem_map(0x40020000, 4096)
    r.cpu.mem_write(0x40020020, (256).to_bytes(4,"little"))
    setbyte("gApplied", 1)
    setbyte("gSetting_k10_gps", 1)
    off = 0
    def sentence(payload):
        nonlocal off
        checksum = 0
        for byte in payload.encode(): checksum ^= byte
        for byte in f"${payload}*{checksum:02X}\r\n".encode():
            r.cpu.mem_write(r.sym["UART_DMA_Buffer"]+off, bytes([byte]))
            off = (off+1) % 256
        r.cpu.mem_write(0x40020020,(256-off).to_bytes(4,"little"))
        r.call("K10_GPS_Service10ms")
        assert r.byte("gUpdateStatus")
        return bar()[66:73]
    starting = bar()[66:73]
    searching = sentence("GNRMC,120000,V,,,,,,,111226,,,N")
    locked = sentence("GNRMC,120001,A,3112.1234,N,12128.1234,E,0,0,111226,,,A")
    assert len({bytes(7), starting, searching, locked}) == 4
    assert searching == bytes([0x0e, 0x11, 0x11, 0x11, 0x1e, 0x20, 0x40])
    assert sentence("GNGGA,120002,,,,,0,00,,,,,,,") == searching
    assert sentence("GNGGA,120003,3112.1234,N,12128.1234,E,1,07,1.0,2.0,M,0,M,,") == locked
    for english in (0,1):
        setbyte("gK10English", english)
        setbyte("gK10DialArmed", 0)
        before = bar()
        setbyte("gK10DialArmed", 1)
        after = bar()
        assert after[66:73] == locked
        x = 111 - 4*(7 if english else 6) - 5
        assert after[x:x+5] == bytes([127,65,65,34,28])
        assert before[:x] == after[:x] and before[x+5:] == after[x+5:]
    r.cpu.mem_write(r.sym["gGlobalSysTickCounter.lto_priv.0"], (1500).to_bytes(4,"little"))
    r.call("K10_GPS_Service10ms")
    assert r.byte("gUpdateStatus") and bar()[66:73] == searching
    setbyte("gK10DialArmed", 0)
    setbyte("gK10English", 1)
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
    print("GPS startup/search/fix/expiry, bilingual dial indicator, BLE, menu bounds and Apps first frame passed")


if __name__ == "__main__":
    run(Path(sys.argv[1]))
