#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
AT32M412KBT7 serial IAP host.

The protocol is compatible with the A5 5A frame implementation under IAP/.
USART2 is provided by the board USB serial bridge (PA2=TX, PA3=RX).
"""

import argparse
import os
import struct
import sys
import time
import zlib

try:
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdin.reconfigure(encoding="utf-8")
except Exception:
    pass

try:
    import serial
except ImportError:
    serial = None


SOF0 = 0xA5
SOF1 = 0x5A
HDR_LEN = 7
CRC_LEN = 2
MAX_PAYLOAD = 1024

CMD_ENTER = 0x01
CMD_ERASE = 0x02
CMD_DATA = 0x03
CMD_VERIFY = 0x04
CMD_GO = 0x05
CMD_CANCEL = 0x06
CMD_ACK = 0x81
CMD_NAK = 0x7F

ERR_CMD = 0x01
ERR_CRC = 0x02
ERR_RANGE = 0x03
ERR_FLASH = 0x04
ERR_VERIFY = 0x05
ERR_STATE = 0x06

ERR_TEXT = {
    ERR_CMD: "未知命令",
    ERR_CRC: "CRC 错误",
    ERR_RANGE: "参数或固件大小越界",
    ERR_FLASH: "AT32 Flash 操作失败",
    ERR_VERIFY: "整包校验失败",
    ERR_STATE: "状态错误",
}


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def build_frame(command, sequence, payload=b""):
    if len(payload) > MAX_PAYLOAD:
        raise ValueError("payload is too large")
    body = struct.pack("<BHH", command, sequence & 0xFFFF, len(payload)) + payload
    return bytes((SOF0, SOF1)) + body + struct.pack("<H", crc16(body))


class FrameParser:
    def __init__(self):
        self.reset()

    def reset(self):
        self.state = 0
        self.header = bytearray()
        self.payload = bytearray()
        self.crc = bytearray()
        self.payload_length = 0

    def feed(self, byte):
        if self.state == 0:
            if byte == SOF0:
                self.state = 1
        elif self.state == 1:
            if byte == SOF1:
                self.header = bytearray()
                self.state = 2
            elif byte != SOF0:
                self.state = 0
        elif self.state == 2:
            self.header.append(byte)
            if len(self.header) >= 5:
                self.payload_length = struct.unpack_from("<H", self.header, 3)[0]
                if self.payload_length > MAX_PAYLOAD:
                    self.reset()
                    return (-1, 0, 0, b"")
                self.payload = bytearray()
                self.crc = bytearray()
                self.state = 3 if self.payload_length else 4
        elif self.state == 3:
            self.payload.append(byte)
            if len(self.payload) >= self.payload_length:
                self.state = 4
        elif self.state == 4:
            self.crc.append(byte)
            if len(self.crc) >= CRC_LEN:
                wanted = struct.unpack("<H", bytes(self.crc))[0]
                actual = crc16(bytes(self.header) + bytes(self.payload))
                command = self.header[0]
                sequence = struct.unpack_from("<H", self.header, 1)[0]
                payload = bytes(self.payload)
                self.reset()
                if wanted == actual:
                    return (1, command, sequence, payload)
                return (-1, command, sequence, b"")
        return (0, 0, 0, b"")


class Device:
    def __init__(self, port, baud, verbose=True):
        if serial is None:
            raise RuntimeError("缺少 pyserial，请执行: python -m pip install pyserial")
        self.port = serial.Serial(port, baud, timeout=0.05)
        self.parser = FrameParser()
        self.verbose = verbose
        self.text = ""
        self.sequence = 0
        self.info = None

    def close(self):
        try:
            self.port.close()
        except Exception:
            pass

    def _pump(self, seconds, wait_sequence=None):
        deadline = time.time() + seconds
        last_reply = None

        while time.time() < deadline:
            data = self.port.read(4096)
            if not data:
                time.sleep(0.002)
                continue

            for byte in data:
                outside_frame = self.parser.state == 0
                kind, command, sequence, payload = self.parser.feed(byte)

                if kind == 1 and command in (CMD_ACK, CMD_NAK):
                    last_reply = (command, sequence, payload)
                    if wait_sequence is not None and sequence == wait_sequence:
                        return last_reply
                elif kind == -1 and self.verbose:
                    sys.stdout.write("!丢弃一帧\n")

                if outside_frame and byte != SOF0 and (
                    32 <= byte < 127 or byte in (10, 13)
                ):
                    self.text += chr(byte)

        return last_reply

    def _flush_text(self):
        if self.verbose and self.text:
            for line in self.text.replace("\r", "").split("\n"):
                if line.strip():
                    print("  设备: " + line.strip())
        self.text = ""

    def send(self, command, payload=b"", wait=1.5, retries=3):
        sequence = self.sequence
        self.sequence = (self.sequence + 1) & 0xFFFF
        frame = build_frame(command, sequence, payload)

        for attempt in range(retries):
            self.port.reset_input_buffer()
            self.port.write(frame)
            reply = self._pump(wait, sequence)
            if reply is not None and reply[1] == sequence:
                return reply
            if attempt + 1 < retries and self.verbose:
                print("  重试 (%d/%d)" % (attempt + 2, retries))
        return None

    def enter(self, timeout=8.0):
        deadline = time.time() + timeout
        last_text_time = 0.0

        while time.time() < deadline:
            if time.time() - last_text_time > 1.0:
                self.port.write(b"@iap\n")
                last_text_time = time.time()

            sequence = self.sequence
            self.sequence = (self.sequence + 1) & 0xFFFF
            self.port.write(build_frame(CMD_ENTER, sequence))
            reply = self._pump(0.25, sequence)

            if (
                reply is not None
                and reply[0] == CMD_ACK
                and reply[1] == sequence
                and len(reply[2]) >= 16
            ):
                app_base, max_size, page_size, boot_version = struct.unpack(
                    "<IIII", reply[2][:16]
                )
                self.info = {
                    "app_base": app_base,
                    "max_size": max_size,
                    "page_size": page_size,
                    "boot_version": boot_version,
                }
                print(
                    "已进入 Bootloader: v%d, App=0x%08X, 上限=%d 字节 (%d KB), 扇区=%d 字节"
                    % (
                        boot_version,
                        app_base,
                        max_size,
                        max_size // 1024,
                        page_size,
                    )
                )
                return True

        return False


def cmd_info(args):
    dev = Device(args.port, args.baud)
    try:
        if not dev.enter(args.timeout):
            print("握手失败：请确认串口未被占用，并复位板子后重试。")
            return 1
        dev._flush_text()
        reply = dev.send(CMD_CANCEL, wait=args.ack_timeout)
        if reply is not None and reply[0] == CMD_ACK:
            print("信息读取完成，已请求设备退出下载模式。")
        else:
            print("信息读取完成，但设备未接受退出下载模式命令。")
        return 0
    finally:
        dev.close()


def cmd_flash(args):
    if not os.path.exists(args.file):
        print("找不到固件: " + args.file)
        return 1

    with open(args.file, "rb") as stream:
        firmware = stream.read()
    if not firmware:
        print("固件为空")
        return 1

    crc = zlib.crc32(firmware) & 0xFFFFFFFF
    print(
        "固件: %s, %d 字节, %.2f KB, CRC32=0x%08X"
        % (args.file, len(firmware), len(firmware) / 1024.0, crc)
    )

    if args.dry_run:
        print("本地检查通过，未连接设备。")
        return 0

    dev = Device(args.port, args.baud)
    try:
        if not dev.enter(args.timeout):
            print("握手失败：没有进入 Bootloader。")
            return 1
        dev._flush_text()

        if len(firmware) > dev.info["max_size"]:
            print(
                "固件过大: %d > %d 字节"
                % (len(firmware), dev.info["max_size"])
            )
            return 1

        chunk = max(8, min(args.chunk, MAX_PAYLOAD - 4))
        chunk &= ~7
        if chunk != args.chunk:
            print("提示: 每帧数据调整为 %d 字节" % chunk)

        offset = 0
        started = time.time()
        while offset < len(firmware):
            piece = firmware[offset : offset + chunk]
            reply = dev.send(
                CMD_DATA,
                struct.pack("<I", offset) + piece,
                wait=args.ack_timeout,
            )
            if reply is None or reply[0] != CMD_ACK:
                error = (
                    ERR_TEXT.get(reply[2][0], "未知错误")
                    if reply and reply[2]
                    else "无应答"
                )
                print("\n写入失败 @%d: %s" % (offset, error))
                if reply and len(reply[2]) >= 10 and reply[2][0] == ERR_FLASH:
                    stage = {1: "擦除", 2: "编程"}.get(reply[2][1], "未知")
                    sts, ctrl = struct.unpack_from("<II", reply[2], 2)
                    print(
                        "  设备诊断: 阶段=%s, FLASH_STS=0x%08X, FLASH_CTRL=0x%08X"
                        % (stage, sts, ctrl)
                    )
                return 1

            offset += len(piece)
            elapsed = max(0.001, time.time() - started)
            sys.stdout.write(
                "\r  写入 %6.2f%% (%d/%d 字节) %.1f KB/s"
                % (offset * 100.0 / len(firmware), offset, len(firmware), offset / 1024.0 / elapsed)
            )
            sys.stdout.flush()
        print()

        reply = dev.send(
            CMD_VERIFY,
            struct.pack("<II", len(firmware), crc),
            wait=args.ack_timeout,
        )
        if reply is None or reply[0] != CMD_ACK:
            print("整包校验失败")
            return 1
        device_crc = struct.unpack("<I", reply[2][:4])[0]
        print("  设备 CRC32=0x%08X <== 一致" % device_crc)

        reply = dev.send(
            CMD_GO,
            struct.pack("<III", len(firmware), crc, args.version),
            wait=args.ack_timeout,
        )
        if reply is None or reply[0] != CMD_ACK:
            print("GO 失败")
            return 1

        print("  升级请求已接受，设备正在复位...")
        time.sleep(0.5)
        dev._pump(2.0)
        dev._flush_text()
        print("串口升级完成。")
        return 0
    finally:
        dev.close()


def cmd_verify(args):
    if not os.path.exists(args.file):
        print("找不到固件: " + args.file)
        return 1
    with open(args.file, "rb") as stream:
        firmware = stream.read()
    crc = zlib.crc32(firmware) & 0xFFFFFFFF

    dev = Device(args.port, args.baud)
    try:
        if not dev.enter(args.timeout):
            print("握手失败")
            return 1
        dev._flush_text()
        reply = dev.send(
            CMD_VERIFY,
            struct.pack("<II", len(firmware), crc),
            wait=args.ack_timeout,
        )
        result = 1
        if reply is not None and reply[0] == CMD_ACK:
            print("设备 App 区与本地固件一致。")
            result = 0
        else:
            print("校验失败")
        dev.send(CMD_CANCEL, wait=args.ack_timeout)
        return result
    finally:
        dev.close()


def cmd_cancel(args):
    dev = Device(args.port, args.baud)
    try:
        if not dev.enter(args.timeout):
            print("握手失败")
            return 1
        reply = dev.send(CMD_CANCEL, wait=args.ack_timeout)
        if reply is None or reply[0] != CMD_ACK:
            print("设备未接受取消命令")
            return 1
        print("已取消升级请求。")
        return 0
    finally:
        dev.close()


def choose_port():
    try:
        from serial.tools import list_ports
    except Exception:
        return None

    ports = list(list_ports.comports())
    if not ports:
        return None
    if len(ports) == 1:
        print("自动识别到串口: %s" % ports[0].device)
        return ports[0].device

    preferred = []
    for port in ports:
        text = (port.description or "") + " " + (port.hwid or "")
        if "CH340" in text or "1A86" in text:
            preferred.append(port)

    candidates = preferred if preferred else ports
    if len(candidates) == 1:
        print("自动识别到串口: %s" % candidates[0].device)
        return candidates[0].device

    print("检测到多个串口，请选择:")
    for index, port in enumerate(candidates, 1):
        print("  %d. %s  %s" % (index, port.device, port.description))
    try:
        selected = int(input("输入序号: ").strip())
        if 1 <= selected <= len(candidates):
            return candidates[selected - 1].device
    except (ValueError, EOFError):
        pass
    return None


def main():
    parser = argparse.ArgumentParser(description="AT32M412KBT7 串口 IAP 工具")
    parser.add_argument("--port", help="串口名，例如 COM7；不填则自动识别")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=8.0)
    parser.add_argument("--ack-timeout", type=float, default=1.5)

    subparsers = parser.add_subparsers(dest="command", required=True)
    subparsers.add_parser("info").set_defaults(func=cmd_info)
    subparsers.add_parser("cancel").set_defaults(func=cmd_cancel)

    flash_parser = subparsers.add_parser("flash")
    flash_parser.add_argument("file")
    flash_parser.add_argument("--version", type=int, default=0)
    flash_parser.add_argument("--chunk", type=int, default=1016)
    flash_parser.add_argument("--dry-run", action="store_true")
    flash_parser.set_defaults(func=cmd_flash)

    verify_parser = subparsers.add_parser("verify")
    verify_parser.add_argument("file")
    verify_parser.set_defaults(func=cmd_verify)

    args = parser.parse_args()
    if args.command == "flash" and args.dry_run and not args.port:
        return args.func(args)

    if not args.port:
        if serial is None:
            print("缺少 pyserial，请执行: python -m pip install pyserial")
            return 2
        args.port = choose_port()
        if not args.port:
            print("没有可用串口。请连接板载 USB 串口或使用 --port COMx。")
            return 2

    try:
        return args.func(args)
    except RuntimeError as error:
        print(str(error))
        return 2
    except serial.SerialException as error:
        print("串口错误: %s" % error)
        return 2


if __name__ == "__main__":
    sys.exit(main())
