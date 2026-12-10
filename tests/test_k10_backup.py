"""A stock-like USB peer. All storage in this test is synthetic."""
import csv
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import k10_backup as backup


# Independent byte lookup implementation for checking every request CRC.
def table_entry(value):
    for _ in range(8):
        value = (value >> 1) ^ (0x8408 if value & 1 else 0)
    return value


TABLE = [table_entry(n) for n in range(256)]


def checksum(data):
    value = 65535
    for byte in data:
        value = (value >> 8) ^ TABLE[(value ^ byte) & 255]
    return value ^ 65535


class Peer:
    def __init__(self, fault=None):
        # Use distinct block content even for offsets differing by 64 KiB.
        self.snapshot = b"".join(struct.pack("<I", i) * 32 for i in range(511 * 32))
        self.received = []
        self.reply = io.BytesIO()
        self.fault = fault
        self.session = None

    def write(self, wire):
        assert wire[:2] == b"\xab\xcd" and wire[-2:] == b"\xdc\xba"
        size, cmd, declared = struct.unpack_from("<HHH", wire, 2)
        assert size == len(wire) - 8 and declared == size - 4
        assert checksum(wire[4:-4]) == int.from_bytes(wire[-4:-2], "little")
        if cmd == 0x02bc:
            self.session, utc, flags = struct.unpack_from("<III", wire, 8)
            assert flags == 0 and utc > 0
            code, data = 0x02bd, b"8.02.16".ljust(52, b"\0")
        elif cmd == 0x02c3:
            addr, count, reserved, session = struct.unpack_from("<IHHI", wire, 8)
            assert session == self.session and reserved == 0 and count == 128
            assert addr % 128 == 0 and 0 <= addr <= 0x1ff000 - 128
            self.received.append(addr)
            chunk = self.snapshot[addr:addr + count]
            if self.fault:
                addr, chunk = self.fault(self.received, addr, chunk)
            code, data = 0x02c4, struct.pack("<IHH", addr, count, 0) + chunk
        else:
            raise AssertionError(f"unexpected output command {cmd:04x}")
        body = struct.pack("<HH", code, len(data)) + data
        self.reply = io.BytesIO(b"\xab\xcd" + struct.pack("<H", len(body)) + body + b"\xff\xff\xdc\xba")
        return len(wire)

    def read(self, n):
        return self.reply.read(min(n, 21))

    def reset_input_buffer(self):
        self.reply = io.BytesIO()


class BackupTest(unittest.TestCase):
    def collect(self, peer, directory):
        return backup.acquire(backup.Reader(peer), directory, "synthetic", progress=lambda msg: None)

    def test_full_capture(self):
        peer = Peer()
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "capture"
            self.assertEqual(self.collect(peer, path), "verified")
            wanted = list(range(0, 0x1ff000, 128))
            self.assertEqual(peer.received, wanted * 2 + list(range(0x20000, 0x21000, 128)))
            for name in ("pass1.bin", "pass2.bin"):
                self.assertEqual((path / name).read_bytes(), peer.snapshot)
            self.assertEqual((path / "calibration.bin").read_bytes(), peer.snapshot[0x20000:0x21000])
            manifest = json.loads((path / "manifest.json").read_text())
            self.assertEqual(manifest["equal_sectors"], 511)
            with (path / "sectors.csv").open() as f:
                self.assertEqual(len(list(csv.DictReader(f))), 511)
            with self.assertRaises(FileExistsError):
                self.collect(peer, path)

    def test_retry_and_differences(self):
        def fault(seen, addr, chunk):
            if len(seen) == 1:
                return addr + 128, chunk
            if len(seen) > 16353 and addr in (4096, 0x20000):
                if addr == 4096 or len(seen) > 32705:
                    chunk = bytes([chunk[0] ^ 1]) + chunk[1:]
            return addr, chunk

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "capture"
            self.assertEqual(self.collect(Peer(fault), path), "review")
            m = json.loads((path / "manifest.json").read_text())
            self.assertEqual(m["differing_sector_starts"], ["0x1000"])
            self.assertFalse(any(m["calibration_matches"].values()))
            self.assertEqual(m["retry_count"], 1)

    def test_interrupted_sector(self):
        def fault(seen, addr, chunk):
            if addr == 4224:
                raise OSError("cable removed")
            return addr, chunk

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "capture"
            with self.assertRaises(OSError):
                self.collect(Peer(fault), path)
            m = json.loads((path / "manifest.json").read_text())
            self.assertEqual(m["files"]["pass1"]["unread"], ["0x1000", "0x1ff000"])
            self.assertEqual(m["status"], "incomplete")
            self.assertEqual(m["unpaired_sectors"], 511)
            self.assertEqual((path / "pass1.partial").stat().st_size, 4096)
            self.assertFalse((path / "pass1.bin").exists())

    def test_bad_frames_and_bounds(self):
        peer = Peer()
        reader = backup.Reader(peer)
        reader.hello()
        for frame in (b"\xab\xcd\x00\x00", b"\xab\xcd\x04\x00\xc4\x02\x00\x00\x00\x00\xdc\xba"):
            peer.reply = io.BytesIO(frame)
            with self.assertRaises(backup.BadReply):
                reader.receive(0x02c4, 0)
        for addr in (-128, 1, 0x1ff000):
            with self.assertRaises(ValueError):
                reader.read_block(addr)
        with self.assertRaises(ValueError):
            backup.request(0x02c5, b"")
        self.assertEqual(backup.crc_x25(b"123456789"), 0x906e)

    def test_uniform_calibration(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            for label, start, end in backup.REGIONS:
                (path / (label + ".bin")).write_bytes(bytes(end - start))
            self.assertEqual(backup.report(path, {}), "review")


if __name__ == "__main__":
    unittest.main()
