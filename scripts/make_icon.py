#!/usr/bin/env python3
"""Generates client/win32/app.ico (256x256 PNG-in-ICO): gradient rounded square with a white V.

No third-party libraries are needed (zlib + struct only).
Usage: scripts/make_icon.py client/win32/app.ico
"""
import struct
import sys
import zlib

SIZE = 256
SS = 4  # supersampling factor


def inside_rounded_rect(x, y, left, top, right, bottom, radius):
    if x < left or x > right or y < top or y > bottom:
        return False
    for cx, cy in ((left + radius, top + radius), (right - radius, top + radius),
                   (left + radius, bottom - radius), (right - radius, bottom - radius)):
        if (x < left + radius and cx == left + radius or x > right - radius and cx == right - radius) and \
           (y < top + radius and cy == top + radius or y > bottom - radius and cy == bottom - radius):
            return (x - cx) ** 2 + (y - cy) ** 2 <= radius ** 2
    return True


V_POLYGON = [(58, 70), (102, 70), (128, 150), (154, 70), (198, 70), (148, 194), (108, 194)]


def inside_polygon(px, py, polygon):
    inside = False
    n = len(polygon)
    for i in range(n):
        x1, y1 = polygon[i]
        x2, y2 = polygon[(i + 1) % n]
        if (y1 > py) != (y2 > py):
            x_int = (x2 - x1) * (py - y1) / (y2 - y1) + x1
            if px < x_int:
                inside = not inside
    return inside


def lerp(a, b, t):
    return a + (b - a) * t


def render():
    big = SIZE * SS
    # Accumulate premultiplied RGBA at supersampled resolution.
    rows = []
    for by in range(SIZE):
        row = []
        for bx in range(SIZE):
            acc_r = acc_g = acc_b = acc_a = 0.0
            for sy in range(SS):
                for sx in range(SS):
                    x = (bx * SS + sx + 0.5) / SS
                    y = (by * SS + sy + 0.5) / SS
                    if not inside_rounded_rect(x, y, 6, 6, SIZE - 6, SIZE - 6, 54):
                        continue
                    t = (x + y) / (2.0 * SIZE)
                    r = lerp(124, 56, t)
                    g = lerp(92, 189, t)
                    b = lerp(255, 248, t)
                    if inside_polygon(x, y, V_POLYGON):
                        r = g = b = 255.0
                    acc_r += r
                    acc_g += g
                    acc_b += b
                    acc_a += 255.0
            samples = SS * SS
            alpha = acc_a / samples
            if alpha > 0:
                row.append((round(acc_r / samples / (alpha / 255.0)),
                            round(acc_g / samples / (alpha / 255.0)),
                            round(acc_b / samples / (alpha / 255.0)),
                            round(alpha)))
            else:
                row.append((0, 0, 0, 0))
        rows.append(row)
    return rows


def png_bytes(rows):
    width = len(rows[0])
    raw = bytearray()
    for row in rows:
        raw.append(0)
        for r, g, b, a in row:
            raw += bytes((max(0, min(255, r)), max(0, min(255, g)), max(0, min(255, b)), max(0, min(255, a))))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, len(rows), 8, 6, 0, 0, 0)  # 8-bit RGBA
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) +
            chunk(b"IEND", b""))


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    png = png_bytes(render())
    icon_header = struct.pack("<HHH", 0, 1, 1)
    entry = struct.pack("<BBBBHHII", 0, 0, 0, 0, 1, 32, len(png), 6 + 16)
    with open(sys.argv[1], "wb") as handle:
        handle.write(icon_header + entry + png)
    print(f"wrote {sys.argv[1]} ({len(png) + 22} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
