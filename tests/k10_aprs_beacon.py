"""Exercise the linked K10 editor, v1 migration and beacon scheduler without transmitting."""
import struct
import sys
from pathlib import Path
from k10_panel_elf import REGS, SCRATCH, layout
from k10_zh_ui import Display


def run(build):
    class APRSRadio(Display):
        def write(self, addr, src, size, append):
            assert (addr, size, append) == (0xa180, 36, 0)
            self.nor[addr:addr+size] = self.cpu.mem_read(src, size)
    r = APRSRadio(build, b"")
    def symbol(name):
        return next(k for k in r.sym if k == name or k.startswith(name + "."))
    def put(name, value, fmt="<I"):
        r.cpu.mem_write(r.sym[symbol(name)], struct.pack(fmt, value))
    def profile():
        return bytes(r.cpu.mem_read(r.sym[symbol("profile")],36))
    r.cpu.mem_write(r.sym["gK10English"], b"\x01")
    tick = lambda v: put("gGlobalSysTickCounter", v)
    tick(100)
    r.nor[0xa180:0xa19c] = b"\x01\x00TEST01\x00" + bytes(19)
    r.call(symbol("beacon_due"), 0)
    assert profile()[:9] == b"\x02\x00TEST01\x00" and profile()[28] == 0
    r.hook("KEYBOARD_GetKey",lambda *_:r.cpu.reg_write(REGS[0],next(keys)))
    keys = iter([19, 13])
    r.call(symbol("edit_position"))
    assert profile()[9:28] == bytes(19) and r.nor[0xa180] == 1
    keys = iter([19, 10])
    r.call(symbol("edit_position"))
    assert profile()[1:2] == b"\x01" and profile()[9:28] == b"3113.82N\x0012128.42E\x00"
    keys = iter([19, 9, 19, 9, 10, 13])  # 99 degrees, then cancel
    r.call(symbol("edit_position"))
    assert profile()[9:16] == b"3113.82"
    keys = iter([19, 15] + [19, 11]*6 + [15, 10])
    r.call(symbol("edit_position"))
    assert profile()[16] == ord("S") and profile()[26] == ord("W")
    assert r.nor[0xa180:0xa1a4] == profile()
    put("profile",0,"<B")
    r.call(symbol("beacon_due"),0)
    assert profile()[16] == ord("S") and profile()[26] == ord("W")

    vfo = SCRATCH+256
    tx = SCRATCH+512
    (offset,) = layout(build, ["offsetof(VFO_Info_t, pTX)"])
    frequency = 14439000
    for name in ("gCurrentVfo","gTxVfo","gRxVfo"):
        put(name,vfo)
    r.cpu.mem_write(vfo+offset,struct.pack("<I",tx))
    r.cpu.mem_write(tx,struct.pack("<I",frequency))
    r.cpu.mem_write(r.sym[symbol("profile")]+28,struct.pack("<B3xI",1,frequency))
    r.hook("SCANNER_IsScanning",lambda *_:r.cpu.reg_write(REGS[0],0))
    busy = 0
    r.hook("BK4819_ReadRegister",lambda *_:r.cpu.reg_write(REGS[0],busy))
    attempts = []
    r.hook(symbol("send_position"),lambda *_:(attempts.append(True),r.cpu.reg_write(REGS[0],0)))
    r.hook("RADIO_SetupRegisters",lambda *_:None)
    keys = iter([19]*30)
    def service(t,modal=0):
        tick(t)
        r.call(symbol("beacon_due"),modal)
    service(6099)
    assert not attempts
    busy=2
    service(6100)
    assert not attempts
    busy=0
    put("gPttIsPressed",1,"<B")
    service(6101)
    assert not attempts
    put("gPttIsPressed",0,"<B")
    r.cpu.mem_write(tx,struct.pack("<I",frequency+500))
    service(6102)
    assert not attempts
    r.cpu.mem_write(tx,struct.pack("<I",frequency))
    service(6103)
    assert len(attempts)==1
    service(6104,1)
    assert len(attempts)==1
    service(12103,1)
    assert len(attempts)==2
    put("last_beacon",0xffffff00)
    service((0xffffff00 + 6000) & 0xffffffff)
    assert len(attempts)==3
    print("APRS editor default, manual hemispheres, validation, cancellation, legacy profile, "
          "persistence, interval, foreground/background hand-off, busy/PTT/frequency guards and tick wrap passed")


if __name__=="__main__":
    run(Path(sys.argv[1]))
