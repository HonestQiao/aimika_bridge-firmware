#!/usr/bin/env python3
"""通过 Type-C 串口烧录 CN2710 应用固件（配合引导块 bootloader）。

前置条件：引导块已用 SNAP 烧入（WRTB=ON），
应用 hex 使用 -mcodeoffset=0x800 编译；SW2 拨上位 UART，Type-C 供电。

用法：
    python3 flash_app.py --hex PATH [--port COMx|/dev/cu.usbmodem14201] [--baud 115200] [--reset]
默认等待用户按 AN1 复位键进入引导块（应用无需实现 RESET 命令）；
若应用已明确实现 RESET 命令，可加 --reset 改为发送 ASCII RESET 触发复位。
无参数运行时显示帮助。默认 hex 按脚本所在仓库自动选择：
  - bootloader 仓库：examples/hello_oled/hello_oled_app.hex
  - firmware 仓库：firmware/ 下最新的 aimika_bridge_v*_app.hex（按版本号排序）
依赖：pyserial（pip install pyserial）
"""
import argparse
import glob
import os
import re
import sys
import time

import serial

HERE = os.path.dirname(os.path.abspath(__file__))


def _version_key(path: str):
    """按版本号数值排序 aimika_bridge_vX.Y.Z_app.hex。"""
    m = re.search(r"_v(\d+(?:\.\d+)*)_app\.hex$", os.path.basename(path))
    return tuple(int(x) for x in m.group(1).split(".")) if m else ()


def _find_default_hex() -> str:
    # bootloader 仓库：优先示例
    example = os.path.join(HERE, "examples", "hello_oled", "hello_oled_app.hex")
    if os.path.isfile(example):
        return example
    # firmware 仓库：取 firmware/ 下最新的串口版主固件，不写死版本号
    candidates = glob.glob(os.path.join(HERE, "firmware", "aimika_bridge_v*_app.hex"))
    if candidates:
        return sorted(candidates, key=_version_key)[-1]
    return os.path.join(HERE, "firmware", "aimika_bridge_v<版本>_app.hex")


DEFAULT_HEX = _find_default_hex()
DEFAULT_PORT = "/dev/cu.usbmodem14201"

APP_START = 0x0800
APP_END = 0x01FFFF
SECTOR = 256
RESERVED_SECTORS = set(range(0x1000, 0x1600, 256))   # 保留区 0x1000-0x15FF，所有应用统一跳过
SYNC = bytes([0x55, 0xAA, 0x42, 0x4C, 0x44, 0x52, 0x21, 0x9A])
STX, ACK, NAK = 0x01, 0x06, 0x15
CMD_PROG, CMD_JUMP = 0x01, 0x03


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def load_intel_hex(path: str) -> dict:
    """返回 {字节地址: 字节值}，支持 type 00/02/04 记录。"""
    mem = {}
    base = 0
    with open(path, "r", encoding="ascii") as f:
        for lineno, raw in enumerate(f, 1):
            line = raw.strip()
            if not line.startswith(":"):
                continue
            n = int(line[1:3], 16)
            addr = int(line[3:7], 16)
            rtype = int(line[7:9], 16)
            data = bytes.fromhex(line[9:9 + 2 * n])
            if len(data) != n:
                raise ValueError(f"第 {lineno} 行长度不足")
            if rtype == 0x00:
                for i, b in enumerate(data):
                    mem[base + addr + i] = b
            elif rtype == 0x02:
                base = int.from_bytes(data, "big") << 4
            elif rtype == 0x04:
                base = int.from_bytes(data, "big") << 16
            elif rtype == 0x01:
                break
    return mem


def build_sectors(mem: dict):
    """列出应用区所有非空扇区，返回 [(addr, bytes(256)), ...]。"""
    sectors = {}
    for addr, val in mem.items():
        if addr < APP_START or addr > APP_END:
            continue
        s = addr & ~0xFF
        if s in RESERVED_SECTORS:
            continue
        sectors.setdefault(s, bytearray([0xFF] * SECTOR))[addr - s] = val
    return [(a, bytes(b)) for a, b in sorted(sectors.items())]


def frame(cmd: int, addr: int, data: bytes = b"") -> bytes:
    body = bytes([cmd]) + addr.to_bytes(4, "big") + len(data).to_bytes(2, "big") + data
    return bytes([STX]) + body + crc16(body).to_bytes(2, "big")


def read_exact(ser, n: int, timeout: float = 2.0) -> bytes:
    """读满 n 字节；若已收到部分响应且线路静默 50ms，则提前返回。"""
    out = bytearray()
    end = time.monotonic() + timeout
    last = None
    while len(out) < n:
        left = end - time.monotonic()
        if left <= 0:
            break
        chunk = ser.read(min(n - len(out), 4096))
        if chunk:
            out.extend(chunk)
            last = time.monotonic()
        elif out and last is not None and time.monotonic() - last >= 0.05:
            break
    return bytes(out)


def drain(ser, timeout: float = 0.02) -> None:
    """非破坏性读空接收缓冲（macOS 上 reset_input_buffer 会破坏 MCP2221 通信）。"""
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if not ser.read(256):
            break


def enter_bootloader_an1(ser, timeout: float = 60.0) -> bool:
    """循环发送同步序列，等待用户按 AN1 复位键在 250ms 窗口内进入引导块。"""
    print("请按一下板子上的 AN1 复位键进入烧录模式（等待中…）", flush=True)
    drain(ser)
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        ser.write(SYNC)
        ser.flush()
        time.sleep(0.02)
        rep = ser.read(256)
        if rep and bytes([ACK]) in rep:
            return True
    return False


def enter_bootloader(ser) -> bool:
    """通过应用 RESET 命令重启，并在 250ms 同步窗口内握手。"""
    drain(ser)
    ser.write(b"RESET\r\n")
    ser.flush()
    time.sleep(0.04)
    drain(ser)
    for _ in range(12):
        ser.write(SYNC)
        ser.flush()
        b = read_exact(ser, 1, timeout=0.022)
        if b == bytes([ACK]):
            return True
    return False


def exchange(ser, cmd: int, addr: int, data: bytes = b"") -> bytes:
    drain(ser)
    ser.write(frame(cmd, addr, data))
    ser.flush()
    rep = read_exact(ser, 2, timeout=3.0)
    time.sleep(0.03)
    return rep


def build_parser() -> argparse.ArgumentParser:
    epilog = (
        "示例:\n"
        "  python3 flash_app.py --hex examples/hello_oled/hello_oled_app.hex\n"
        "  python3 flash_app.py --port COM3 --hex custom_app.hex\n"
        "  python3 flash_app.py --reset --hex custom_app.hex   # 应用已实现 RESET 命令时\n"
        f"默认 hex: {DEFAULT_HEX}\n"
        f"默认串口: {DEFAULT_PORT}\n"
    )
    ap = argparse.ArgumentParser(
        description="通过 Type-C 串口烧录 CN2710 应用固件（配合引导块 bootloader）",
        epilog=epilog,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    ap.add_argument("--port", default=DEFAULT_PORT, help="串口设备，如 /dev/cu.usbmodem14201 或 COM3")
    ap.add_argument("--hex", default=DEFAULT_HEX, help="应用 hex 路径；省略时用默认 hex")
    ap.add_argument("--baud", type=int, default=115200, help="波特率（默认 115200）")
    ap.add_argument("--reset", action="store_true",
                    help="应用已实现 RESET 命令时使用：发送 ASCII RESET 触发复位；默认为等待按 AN1 复位键")
    ap.add_argument("--an1-timeout", type=float, default=60.0,
                    help="等待按 AN1 复位键的秒数（默认 60）")
    return ap


def main() -> int:
    ap = build_parser()
    if len(sys.argv) == 1:
        ap.print_help()
        return 1
    args = ap.parse_args()

    if not os.path.isfile(args.hex):
        print(f"找不到 hex: {args.hex}", file=sys.stderr)
        return 2
    sectors = build_sectors(load_intel_hex(args.hex))
    if not sectors:
        print("hex 中没有应用区(0x0800-0x01FFFF)数据", file=sys.stderr)
        return 2
    print(f"HEX: {args.hex}")
    print(f"保留扇区: {', '.join('0x%04X' % s for s in sorted(RESERVED_SECTORS))}（自动跳过）")
    print(f"应用扇区: {len(sectors)} 个，地址 0x{sectors[0][0]:04X}..0x{sectors[-1][0]:04X}")
    print(f"串口: {args.port} @ {args.baud}")

    with serial.Serial(args.port, args.baud, timeout=0.02) as ser:
        if args.reset:
            print("发送 RESET 并握手引导块...", flush=True)
            if not enter_bootloader(ser):
                print("进入 bootloader 失败：检查板子是否连接、bootloader 是否已烧入、"
                      "SW2 是否拨上位 UART，或确认应用确实实现 RESET 命令",
                      file=sys.stderr)
                return 1
            print("已进入 bootloader", flush=True)
        else:
            if not enter_bootloader_an1(ser, args.an1_timeout):
                print(f"等待 AN1 复位超时（{args.an1_timeout:.0f} 秒）：检查板子是否连接、"
                      "bootloader 是否已烧入、SW2 是否拨上位 UART；"
                      "若应用已实现 RESET 命令可改用 --reset",
                      file=sys.stderr)
                return 1
            print("已检测到 AN1 复位，进入 bootloader", flush=True)

        total = len(sectors)
        for idx, (addr, data) in enumerate(sectors, 1):
            ok = False
            for attempt in range(1, 4):
                rep = exchange(ser, CMD_PROG, addr, data)
                if rep == bytes([ACK]):
                    ok = True
                    break
                print(f"  扇区 0x{addr:04X} 第 {attempt} 次失败: {rep.hex()}", flush=True)
                time.sleep(0.05)
            if not ok:
                print(f"烧录失败于扇区 0x{addr:04X}", file=sys.stderr)
                return 1
            if idx % 32 == 0 or idx == total:
                print(f"  进度 {idx}/{total} (0x{addr:04X})", flush=True)

        rep = exchange(ser, CMD_JUMP, 0)
        print(f"跳转应用: {rep.hex()}", flush=True)
    print("Type-C 烧录完成", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
