"""Package the Dondji glyph rows as a K10 data resource in overlay slot 45."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
FIRST_GLYPHS = 210

def parts():
    table = (ROOT / "App/ui/k10_zh_font.inc").read_text().split("zh_rows[][18] = {")[1]
    rows = bytes(int(v, 16) for v in re.findall(r"0x([0-9a-f]{2})\b", table))
    assert len(rows) % 18 == 0 and FIRST_GLYPHS * 18 < len(rows)
    return b"\x70\x47" + rows[18*FIRST_GLYPHS:], rows[:18*FIRST_GLYPHS]

def pack(path):
    code, assets = parts()
    with tempfile.TemporaryDirectory() as d:
        stub, data = Path(d)/"font.bin", Path(d)/"assets"
        stub.write_bytes(code)
        data.write_bytes(assets)
        subprocess.run([sys.executable, ROOT/"App/apps/pack_app.py", stub, path,
                        "--assets", data, "--name", "K10Font", "--ver", "1.0",
                        "--api-min", "2", "--vma", "0x20000280"], check=True)

if __name__ == "__main__":
    if sys.argv[1] == "--header":
        code, assets = parts()
        Path(sys.argv[2]).write_text(f"#define ZH_FONT_FIRST {FIRST_GLYPHS}u\n"
             f"#define ZH_FONT_CODE_CRC 0x{zlib.crc32(code):08x}u\n"
             f"#define ZH_FONT_ASSET_CRC 0x{zlib.crc32(assets)&65535:04x}u\n")
    else:
        pack(Path(sys.argv[1]))
