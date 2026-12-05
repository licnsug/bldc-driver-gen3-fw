#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import importlib.util
import os
import re
import struct
import subprocess
import sys
import tempfile
import time
import zlib

sys.stdout.reconfigure(encoding="utf-8")

HERE = os.path.dirname(os.path.abspath(__file__))
IAP_DIR = os.path.dirname(HERE)
EXE = os.path.join(HERE, "test_iap.exe" if os.name == "nt" else "test_iap")

spec = importlib.util.spec_from_file_location("iap", os.path.join(IAP_DIR, "iap.py"))
iap = importlib.util.module_from_spec(spec)
spec.loader.exec_module(iap)

failures = []
total = 0


def check(name, condition, detail=""):
    global total
    total += 1
    if condition:
        print("  PASS  " + name)
    else:
        print("  FAIL  " + name + " " + detail)
        failures.append(name)


def build():
    sources = [
        os.path.join(IAP_DIR, "iap_crc32.c"),
        os.path.join(IAP_DIR, "iap_record.c"),
        os.path.join(IAP_DIR, "iap_proto.c"),
        os.path.join(HERE, "test_iap.c"),
    ]
    subprocess.run(
        ["gcc", "-std=c11", "-Wall", "-Wextra", "-I", IAP_DIR, "-o", EXE] + sources,
        check=True,
    )


def run(*args):
    result = subprocess.run([EXE] + list(args), capture_output=True, text=True, check=True)
    return result.stdout


class FakePort:
    def __init__(self, device):
        self.device = device
        self.output = bytearray()
        self.timeout = 0.05

    def write(self, data):
        self.device.feed(bytes(data), self)

    def read(self, count=1):
        if self.output:
            data = bytes(self.output[:count])
            del self.output[:count]
            return data
        time.sleep(0.001)
        return b""

    def reset_input_buffer(self):
        pass

    def close(self):
        pass


class FakeBoot:
    def __init__(self, corrupt_offset=None):
        self.parser = iap.FrameParser()
        self.flash = bytearray(112 * 1024)
        self.corrupt_offset = corrupt_offset
        self.go = False

    def reply(self, port, command, sequence, payload=b""):
        port.output += iap.build_frame(command, sequence, payload)

    def feed(self, data, port):
        for byte in data:
            kind, command, sequence, payload = self.parser.feed(byte)
            if kind != 1:
                continue
            if command == iap.CMD_ENTER:
                self.reply(
                    port,
                    iap.CMD_ACK,
                    sequence,
                    struct.pack("<IIII", 0x08004000, 112 * 1024, 1024, 1),
                )
            elif command == iap.CMD_DATA:
                offset = struct.unpack("<I", payload[:4])[0]
                body = bytearray(payload[4:])
                if self.corrupt_offset is not None and offset <= self.corrupt_offset < offset + len(body):
                    body[self.corrupt_offset - offset] ^= 0x01
                self.flash[offset : offset + len(body)] = body
                self.reply(port, iap.CMD_ACK, sequence, struct.pack("<I", offset + len(body)))
            elif command == iap.CMD_VERIFY:
                size, crc = struct.unpack("<II", payload[:8])
                actual = zlib.crc32(self.flash[:size]) & 0xFFFFFFFF
                if actual == crc:
                    self.reply(port, iap.CMD_ACK, sequence, struct.pack("<I", actual))
                else:
                    self.reply(port, iap.CMD_NAK, sequence, bytes([iap.ERR_VERIFY]))
            elif command == iap.CMD_GO:
                size, crc, unused_version = struct.unpack("<III", payload[:12])
                actual = zlib.crc32(self.flash[:size]) & 0xFFFFFFFF
                if actual == crc:
                    self.go = True
                    self.reply(port, iap.CMD_ACK, sequence)
                else:
                    self.reply(port, iap.CMD_NAK, sequence, bytes([iap.ERR_VERIFY]))


def flash_against(fake, firmware, timeout=3.0):
    port = FakePort(fake)

    class FakeSerialModule:
        @staticmethod
        def Serial(device, baud, timeout=0.05):
            return port

    old_serial = iap.serial
    iap.serial = FakeSerialModule
    try:
        args = type(
            "Args",
            (),
            {
                "file": firmware,
                "version": 7,
                "chunk": 1016,
                "dry_run": False,
                "port": "FAKE",
                "baud": 115200,
                "timeout": timeout,
                "ack_timeout": 1.0,
            },
        )()
        return iap.cmd_flash(args)
    finally:
        iap.serial = old_serial


def main():
    build()

    print("== CRC32 ==")
    patterns = [b"", b"a", b"abc", b"123456789", b"The quick brown fox jumps over the lazy dog"]
    output = run("vectors")
    values = [int(value, 16) for value in re.findall(r"^CRC ([0-9A-F]{8})", output, re.M)]
    for index, pattern in enumerate(patterns):
        check("CRC %r" % pattern[:12], values[index] == (zlib.crc32(pattern) & 0xFFFFFFFF))

    print("== record ==")
    output = run("record")
    check("record CRC valid", "VALID_DL 1" in output and "VALID_APP 1" in output)
    check("record scan", "SCAN 8 2 20132 DEADBEEF 3" in output)

    print("== frame ==")
    frames = dict(re.findall(r"^(F\d) ([0-9A-F]+)$", run("frames"), re.M))
    for key, command, sequence, payload in (
        ("F0", iap.CMD_ENTER, 0x1234, b""),
        ("F1", iap.CMD_DATA, 1, bytes(range(1, 6))),
        ("F2", iap.CMD_ACK, 0xFFFF, b""),
    ):
        expected = iap.build_frame(command, sequence, payload).hex().upper()
        check("frame %s matches Python" % key, frames.get(key) == expected)

    parser_stream = iap.build_frame(iap.CMD_ENTER, 1) + b"noise" + iap.build_frame(
        iap.CMD_VERIFY, 2, b"12345678"
    )
    parsed = run("parse", parser_stream.hex())
    check("frame stream parser", "SUMMARY 2 0" in parsed)
    damaged = bytearray(iap.build_frame(iap.CMD_DATA, 5, b"hello"))
    damaged[-1] ^= 0xFF
    check("damaged CRC dropped", "SUMMARY 0 1" in run("parse", damaged.hex()))

    print("== simulated end-to-end ==")
    firmware = bytes((index * 7 + 3) & 0xFF for index in range(5000))
    with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as stream:
        stream.write(firmware)
        firmware_path = stream.name
    try:
        fake = FakeBoot()
        check("flash succeeds", flash_against(fake, firmware_path) == 0)
        check("GO received", fake.go)
        check("firmware matches", bytes(fake.flash[: len(firmware)]) == firmware)

        corrupt = FakeBoot(corrupt_offset=1234)
        check("corruption rejected", flash_against(corrupt, firmware_path) != 0)
        check("no GO after corruption", not corrupt.go)
    finally:
        os.unlink(firmware_path)

    print("\n%d tests, %d failures" % (total, len(failures)))
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    main()
