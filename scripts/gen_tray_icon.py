#!/usr/bin/env python3
# ============================================================
# gen_tray_icon.py — 生成托盘与扇区图标（docs/14 P1 / P5 / Q2 / Q8）
# 纯 Python 标准库（struct + zlib）写 PNG，无第三方依赖。
# 托盘：四分饼形（两深两浅）+ 中心死区圆点，呼应环形菜单视觉。
# 扇区：4 个 24x24 白色几何符号（switch/launch/shortcut/media）。
# 正式图标可直接替换 res/ 下同名 PNG，无需改代码。
# ============================================================
import math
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


def write_png(out_path, width, height, pixel_fn):
    rows = bytearray()
    for y in range(height):
        rows.append(0)               # PNG filter type 0 (None)
        for x in range(width):
            rows.extend(pixel_fn(x, y))

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(
            ">I", zlib.crc32(body) & 0xFFFFFFFF
        )

    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(rows), 9))
        + chunk(b"IEND", b"")
    )
    Path(out_path).write_bytes(png)
    print(f"written: {out_path} ({len(png)} bytes)")


def tray_pixel(x, y):
    dx = x - CX
    dy = y - CY
    d = (dx * dx + dy * dy) ** 0.5
    if d > R:
        return (0, 0, 0, 0)          # 透明背景
    if d < HUB:
        return HUB_C                  # 内半径死区
    ang = math.degrees(math.atan2(-dy, dx)) % 360
    return SHADE_A if (ang % 180) < 90 else SHADE_B


# ---- P5 扇区图标（24x24，白符号 + 透明底） --------------------
ICON_S = 24
WHITE = (245, 248, 252, 255)
TRANS = (0, 0, 0, 0)


def glyph_fill(mask_fn):
    def px(x, y):
        return WHITE if mask_fn(x - 11.5, y - 11.5) else TRANS
    return px


def mask_switch(x, y):
    # 双向箭头：上箭头 ▲ (y<0) + 下箭头 ▼ (y>0)，顶点相背
    return (y < 0 and abs(x) <= (4 + y) * 0.9) or \
           (y > 0 and abs(x) <= (4 - y) * 0.9)


def mask_launch(x, y):
    # 圆环 + 右下角缺口箭头感：外圆环
    r = math.hypot(x, y)
    return 6 <= r <= 9 or (0 <= x <= 8 and -1 <= y <= 1) \
        or (-1 <= x <= 1 and -8 <= y <= 0)


def mask_shortcut(x, y):
    # 键帽：圆角矩形 + 中心小方块
    return (abs(x) <= 9 and abs(y) <= 6) and not (abs(x) <= 7 and abs(y) <= 4) \
        or (abs(x) <= 3 and abs(y) <= 2)


def mask_media(x, y):
    # 播放三角
    return -5 <= x <= 5 and abs(y) <= (5 - x) * 0.85 and x >= -5


def main(out_path):
    if out_path.endswith("tray.png"):
        write_png(out_path, W, H, tray_pixel)
        return
    masks = {
        "switch.png": mask_switch,
        "launch.png": mask_launch,
        "shortcut.png": mask_shortcut,
        "media.png": mask_media,
    }
    name = Path(out_path).name
    write_png(out_path, ICON_S, ICON_S, glyph_fill(masks[name]))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "res/tray.png")
