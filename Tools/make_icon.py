# Draws the Prism Keep application icon (a faceted prism gem on a night-blue tile with a gold rim)
# and writes it as a multi-size Windows .ico with PNG entries. Pure Python, no extra packages.
# usage: python make_icon.py <out.ico> [preview.png]
import struct, sys, zlib, math

SIZES = [256, 128, 64, 48, 32, 24, 16]
SS = 4  # supersamples per axis

# gem facets in unit coordinates, painted in order: (points, rgb)
FACETS = [
    # crown
    ([(0.17, 0.42), (0.36, 0.27), (0.34, 0.42)], (150, 235, 255)),
    ([(0.36, 0.27), (0.50, 0.42), (0.34, 0.42)], (235, 252, 255)),
    ([(0.36, 0.27), (0.64, 0.27), (0.50, 0.42)], (190, 245, 255)),
    ([(0.64, 0.27), (0.66, 0.42), (0.50, 0.42)], (215, 190, 255)),
    ([(0.64, 0.27), (0.83, 0.42), (0.66, 0.42)], (170, 130, 250)),
    # pavilion
    ([(0.17, 0.42), (0.34, 0.42), (0.50, 0.87)], (40, 175, 215)),
    ([(0.34, 0.42), (0.50, 0.42), (0.50, 0.87)], (95, 225, 250)),
    ([(0.50, 0.42), (0.66, 0.42), (0.50, 0.87)], (120, 120, 245)),
    ([(0.66, 0.42), (0.83, 0.42), (0.50, 0.87)], (85, 60, 200)),
]
GOLD_HI, GOLD_LO = (255, 222, 130), (200, 140, 40)


def in_round_rect(x, y, m, r):
    lo, hi = m, 1.0 - m
    if x < lo or x > hi or y < lo or y > hi:
        return False
    cx = min(max(x, lo + r), hi - r)
    cy = min(max(y, lo + r), hi - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def in_tri(x, y, t):
    (ax, ay), (bx, by), (cx, cy) = t
    d1 = (x - bx) * (ay - by) - (ax - bx) * (y - by)
    d2 = (x - cx) * (by - cy) - (bx - cx) * (y - cy)
    d3 = (x - ax) * (cy - ay) - (cx - ax) * (y - ay)
    neg = d1 < 0 or d2 < 0 or d3 < 0
    pos = d1 > 0 or d2 > 0 or d3 > 0
    return not (neg and pos)


def in_sparkle(x, y, cx, cy, r):
    dx, dy = abs(x - cx), abs(y - cy)
    # four-point star: |dx|^0.5 + |dy|^0.5 <= r^0.5
    return math.sqrt(dx) + math.sqrt(dy) <= math.sqrt(r)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def sample(x, y, small):
    """RGBA (0..255 floats) at unit point (x, y)."""
    if not in_round_rect(x, y, 0.03, 0.2):
        return (0.0, 0.0, 0.0, 0.0)
    rim = 0.045 if small else 0.03
    if not in_round_rect(x, y, 0.03 + rim, 0.2 - rim):
        return mix(GOLD_HI, GOLD_LO, y) + (255.0,)
    for pts, col in FACETS:
        if in_tri(x, y, pts):
            # a little shading towards the bottom of each facet
            return mix(col, (col[0] * 0.8, col[1] * 0.8, col[2] * 0.85), max(0.0, y - 0.4)) + (255.0,)
    if not small and in_sparkle(x, y, 0.79, 0.21, 0.07):
        return (255.0, 250.0, 230.0, 255.0)
    # background: night blue with a violet glow behind the gem
    d = math.hypot(x - 0.5, y - 0.55)
    glow = max(0.0, 1.0 - d / 0.55)
    base = mix((14, 22, 52), (30, 18, 70), y)
    return mix(base, (70, 60, 150), glow * glow) + (255.0,)


def render(n):
    small = n <= 32
    rows = []
    for py in range(n):
        row = bytearray()
        for px in range(n):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(SS):
                for sx in range(SS):
                    r, g, b, a = sample((px + (sx + 0.5) / SS) / n, (py + (sy + 0.5) / SS) / n, small)
                    acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a
            k = SS * SS
            a = acc[3] / k
            if a > 0:
                row += bytes((int(acc[0] / acc[3] + 0.5), int(acc[1] / acc[3] + 0.5), int(acc[2] / acc[3] + 0.5), int(a + 0.5)))
            else:
                row += b"\0\0\0\0"
        rows.append(bytes(row))
    return rows


def png(n, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = b"".join(b"\0" + r for r in rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    out = sys.argv[1]
    images = [(n, png(n, render(n))) for n in SIZES]
    head = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    dirs, blobs = b"", b""
    for n, data in images:
        dirs += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), offset + len(blobs))
        blobs += data
    with open(out, "wb") as f:
        f.write(head + dirs + blobs)
    if len(sys.argv) > 2:
        with open(sys.argv[2], "wb") as f:
            f.write(images[0][1])
    print(out, ", ".join(str(n) for n, _ in images))


if __name__ == "__main__":
    main()
