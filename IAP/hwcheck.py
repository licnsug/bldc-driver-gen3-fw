#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import argparse
import struct
import sys

import iap

try:
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdin.reconfigure(encoding="utf-8")
except Exception:
    pass


def main():
    parser = argparse.ArgumentParser(description="AT32M412KBT7 串口 IAP 硬件连接检查")
    parser.add_argument("--port", help="串口名，不填则自动识别")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=8.0)
    args = parser.parse_args()

    if iap.serial is None:
        print("FAIL: 缺少 pyserial，请执行 安装串口依赖.cmd")
        return 2

    port = args.port or iap.choose_port()
    if not port:
        print("FAIL: 没有找到可用串口")
        return 2

    device = None
    try:
        device = iap.Device(port, args.baud)
        print("串口: %s" % port)
        if not device.enter(args.timeout):
            print("FAIL: 未收到 Bootloader 的 ENTER 应答")
            return 1

        info = device.info
        checks = [
            ("Boot 版本", info["boot_version"] >= 1),
            ("App 基址", info["app_base"] == 0x08004000),
            ("App 容量", info["max_size"] == 112 * 1024),
            ("Flash 扇区", info["page_size"] == 1024),
        ]
        failed = False
        for name, passed in checks:
            print("%s: %s" % ("PASS" if passed else "FAIL", name))
            failed = failed or not passed

        device.send(iap.CMD_CANCEL, wait=1.5)
        if failed:
            print("硬件检查失败：Boot 分区参数与当前工程不一致")
            return 1

        print("PASS: 串口、Bootloader 和 Flash 分区检查完成")
        return 0
    except Exception as error:
        print("FAIL: %s" % error)
        return 1
    finally:
        if device is not None:
            device.close()


if __name__ == "__main__":
    sys.exit(main())
