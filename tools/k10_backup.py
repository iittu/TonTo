#!/usr/bin/env python3
"""Back up the normal-mode K10 Pro stock CPS window over native USB CDC."""
import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import struct
import sys
import time

SECTOR = 4096
COUNT = 511
BLOCK = 128
LIMIT = SECTOR * COUNT
CAL = 0x020000
USB_ID = (0x36B7, 0x0001)
REGIONS = (
    ("pass1", 0, LIMIT),
    ("pass2", 0, LIMIT),
    ("calibration", CAL, CAL + SECTOR),
)
EXCLUDED = [
    ["external NOR", "0x1FF000", "0x200000", "outside ordinary CPS read window; includes startup data"],
    ["external NOR, if 4 MiB fitted", "0x200000", "0x400000", "capacity and contents unverified"],
    ["MCU internal flash", "0x08000000", "0x08002000", "resident bootloader including last device-specific page"],
    ["MCU internal flash", "0x08002000", "0x08020000", "installed application; official package is a separate artifact"],
    ["MCU system memory, UID, option bytes", None, None, "separate MCU address spaces"],
    ["BLE coprocessor NVM and chip-specific OTP/security registers", None, None, "outside NOR array read command"],
]


def now():
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def crc_x25(data):
    crc = 0xffff
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ (0x8408 if crc & 1 else 0)
    return crc ^ 0xffff


def request(command, payload):
    if command not in (0x02BC, 0x02C3):
        raise ValueError("unsupported request")
    body = struct.pack("<HH", command, len(payload)) + payload
    return b"\xab\xcd" + struct.pack("<H", len(body)) + body + struct.pack("<H", crc_x25(body)) + b"\xdc\xba"


class BadReply(Exception):
    pass


class Reader:
    def __init__(self, port):
        self.port = port
        self.session = secrets.randbits(32)
        self.retries = 0

    def receive(self, reply_id, length):
        deadline = time.monotonic() + 2.0

        def take(n):
            data = bytearray()
            while len(data) < n:
                if time.monotonic() >= deadline:
                    raise BadReply("response timeout")
                data.extend(self.port.read(n - len(data)))
            return bytes(data)

        while True:
            if take(1) != b"\xab":
                continue
            marker = take(1)
            while marker == b"\xab":
                marker = take(1)
            if marker == b"\xcd":
                break
        size, = struct.unpack("<H", take(2))
        if size != length + 4:
            raise BadReply(f"unexpected frame length {size}")
        body = take(size)
        # Stock USB reply checksum is a fixed placeholder (request CRC is real).
        if take(4) != b"\xff\xff\xdc\xba":
            raise BadReply("invalid stock USB footer")
        if struct.unpack_from("<HH", body) != (reply_id, length):
            raise BadReply("unexpected command or inner length")
        return body[4:]

    def exchange(self, message, reply_id, length, check):
        for attempt in range(3):
            if attempt:
                self.retries += 1
                self.port.reset_input_buffer()
            if self.port.write(message) != len(message):
                raise OSError("short serial write")
            try:
                return check(self.receive(reply_id, length))
            except BadReply:
                if attempt == 2:
                    raise

    def hello(self):
        def version(payload):
            value = payload[:16].split(b"\0", 1)[0]
            if not re.fullmatch(rb"8\.\d{2}\.\d{2}", value):
                raise BadReply(f"unrecognized stock version field {value!r}")
            return value.decode("ascii")

        payload = struct.pack("<III", self.session, int(time.time()), 0)
        return self.exchange(request(0x02BC, payload), 0x02BD, 52, version)

    def read_block(self, address):
        if address % BLOCK or not 0 <= address <= LIMIT - BLOCK:
            raise ValueError("outside aligned stock read window")

        def data(payload):
            if struct.unpack_from("<IHH", payload) != (address, BLOCK, 0):
                raise BadReply("unexpected echoed address, count, or reserved field")
            return payload[8:]

        payload = struct.pack("<IHHI", address, BLOCK, 0, self.session)
        return self.exchange(request(0x02C3, payload), 0x02C4, 8 + BLOCK, data)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sector_image(directory, label):
    final = directory / (label + ".bin")
    partial = directory / (label + ".partial")
    path = final if final.exists() else partial
    return (path, path.read_bytes()) if path.exists() else (None, b"")


def report(directory, record):
    images = {}
    files = {}
    for name, start, end in REGIONS:
        path, data = sector_image(directory, name)
        images[name] = data
        files[name] = dict(file=path.name if path else None, bytes=len(data),
                           sha256=digest(data) if path else None,
                           requested=[hex(start), hex(end)],
                           unread=[hex(start + len(data)), hex(end)] if len(data) < end - start else [])
    diff = []
    equal = 0
    unpaired = 0
    with (directory / "sectors.csv").open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["sector", "start", "end_exclusive", "pass1_sha256", "pass2_sha256", "comparison", "differing_bytes"])
        for index in range(COUNT):
            a = index * SECTOR
            left, right = (images[name][a:a + SECTOR] for name in ("pass1", "pass2"))
            changes = ""
            if len(left) != SECTOR or len(right) != SECTOR:
                state = "unpaired"
                unpaired += 1
            elif left == right:
                state, changes = "equal", 0
                equal += 1
            else:
                state = "different"
                changes = sum(x != y for x, y in zip(left, right))
                diff.append(hex(a))
            writer.writerow([index, hex(a), hex(a + SECTOR), digest(left) if len(left) == SECTOR else "",
                             digest(right) if len(right) == SECTOR else "", state, changes])
    cal = images["calibration"]
    matches = {name: len(cal) == SECTOR and cal == images[name][CAL:CAL + SECTOR]
               for name in ("pass1", "pass2")}
    suspect = len(cal) == SECTOR and cal in (bytes(SECTOR), b"\xff" * SECTOR)
    complete = all(not entry["unread"] for entry in files.values())
    status = "incomplete" if not complete or record.get("error") else (
        "review" if diff or suspect or not all(matches.values()) else "verified")
    record.update(status=status, files=files, equal_sectors=equal, unpaired_sectors=unpaired,
                  differing_sector_starts=diff, calibration_matches=matches, calibration_uniform=suspect,
                  ranges_are_half_open=True, regions_not_read=EXCLUDED, finished_utc=now())
    tmp = directory / "manifest.tmp"
    tmp.write_text(json.dumps(record, indent=2) + "\n")
    tmp.replace(directory / "manifest.json")
    return status


def acquire(reader, directory, device, progress=print):
    # A new directory for every run prevents mixing reads from different devices.
    directory.mkdir(parents=True, mode=0o700, exist_ok=False)
    record = dict(device=device, started_utc=now(), transport="stock USB CDC, plain, FFFF reply checksum placeholder")
    try:
        record["stock_version"] = reader.hello()
        for name, start, end in REGIONS:
            partial = directory / (name + ".partial")
            with partial.open("xb") as output:
                for base in range(start, end, SECTOR):
                    record["active_read"] = dict(file=name, sector=hex(base))
                    sector = bytearray()
                    for address in range(base, base + SECTOR, BLOCK):
                        record["active_read"]["block"] = hex(address)
                        sector.extend(reader.read_block(address))
                    output.write(sector)
                    output.flush()
                    done = (base + SECTOR - start) // SECTOR
                    if done % 32 == 0 or base + SECTOR == end:
                        progress(f"{name}: {done}/{(end-start)//SECTOR}")
                os.fsync(output.fileno())
            partial.rename(directory / (name + ".bin"))
        del record["active_read"]
    except (Exception, KeyboardInterrupt) as exc:
        record["error"] = f"{type(exc).__name__}: {exc}"
        raise
    finally:
        record["retry_count"] = reader.retries
        status = report(directory, record)
    return status


def main():
    import serial
    from serial.tools import list_ports
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true", help="enumerate matching USB ports without opening them")
    parser.add_argument("--port", help="explicit native K10 USB CDC port")
    parser.add_argument("--out", type=Path, help="new directory; defaults to local/backups/<time>-<random>")
    args = parser.parse_args()
    ports = [p for p in list_ports.comports() if (p.vid, p.pid) == USB_ID]
    if args.list:
        print("\n".join(p.device for p in ports) or "No matching USB CDC device (36B7:0001).")
        return 0
    selected = next((p for p in ports if p.device == args.port), None)
    if selected is None:
        parser.error("supply --port from --list after confirming the connected radio is the stock UV-K10 Pro")
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    directory = args.out or Path(__file__).resolve().parents[1] / "local" / "backups" / (stamp + "-" + secrets.token_hex(3))
    os.umask(0o077)
    port = serial.Serial(port=None, baudrate=38400, timeout=0.15, write_timeout=2, exclusive=True)
    port.dtr = port.rts = False
    port.port = selected.device
    print(f"Backup directory: {directory}", flush=True)
    with port:
        port.reset_input_buffer()
        status = acquire(Reader(port), directory, {"port": port.port, "usb_id": "36B7:0001"},
                         lambda msg: print(msg, flush=True))
    print(f"{status}: {directory / 'manifest.json'}")
    return 0 if status == "verified" else 2


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, BadReply, KeyboardInterrupt) as error:
        sys.exit(f"Backup interrupted: {error}")
