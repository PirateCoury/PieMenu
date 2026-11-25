#!/usr/bin/env python3
# ============================================================
# gen_tray_icon.py — 生成托盘占位图标（docs/14 P1 / Q2）
# 纯 Python 标准库（struct + zlib）写 PNG，无第三方依赖。
# 图案：四分饼形（两深两浅）+ 中心死区圆点，呼应环形菜单视觉。
# 正式图标可直接替换 res/tray.png（64x64 RGBA），无需改代码。
# ============================================================
import struct
import sys
import zlib
from pathlib import Path

W = H = 64
CX = CY = 31.5
R = 30.0
HUB = 7.0

# 两组蓝灰交替 + 中心亮色（扁平风格，托盘缩到 16-20px 仍可辨）
SHADE_A = (96, 125, 139, 255)   # blue grey 500-ish
SHADE_B = (69, 90, 100, 255)    # blue grey 600-ish
HUB_C = (236, 239, 241, 255)    # blue grey 50


def pixel(x, y):
    dx = x - CX
    dy = y - CY
    d = (dx * dx + dy * dy) ** 0.5
    if d > R:
        return (0, 0, 0, 0)          # 透明背景
    if d < HUB:
        return HUB_C                  # 内半径死区
    ang = __import__("math").degrees(__import__("math").atan2(-dy, dx)) % 360
    return SHADE_A if (ang % 180) < 90 else SHADE_B


def main(out_path):
    rows = bytearray()
    for y in range(H):
        rows.append(0)               # PNG filter type 0 (None)
        for x in range(W):
            rows.extend(pixel(x, y))

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(
            ">I", zlib.crc32(body) & 0xFFFFFFFF
        )

    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(rows), 9))
        + chunk(b"IEND", b"")
    )
    Path(out_path).write_bytes(png)
    print(f"written: {out_path} ({len(png)} bytes)")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "res/tray.png")
