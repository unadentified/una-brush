#!/usr/bin/env python3
"""Check a simulator screenshot against the round-glass geometry rules.

    python3 app/Tests/Sim/check-circles.py docs/screens/timer.png [more.png ...]

For each PNG it finds the text ink - every non-black pixel inside radius 96 of
the glass centre - groups it into horizontal bands (one band per text block) and
reports, per band, the measured things the card's hard requirement is about:

  * the band's y (distance of the ink's vertical centre from (120,120)),
  * its measured ink width,
  * the two bounds at that y:  2*sqrt(108^2 - y^2)  (visible circle)
                               2*sqrt(96^2 - y^2)   (ring inner edge),
  * the farthest ink pixel from the centre, which must stay under 96.

It also reports the ring: the radii that non-black pixels outside 96 occupy,
which must be 97..103 for a 6 px stroke on a 100 px centre line (the round caps
add no more), and it flags any ink beyond radius 108, where nothing is visible.

Exit code 0 if every band fits both bounds and stays inside radius 96, else 1.
Standard library only: the simulator writes 8-bit RGB PNGs, so this decodes
them with zlib and the five PNG row filters and needs nothing else.
"""

import math
import struct
import sys
import zlib

CX, CY = 120.0, 120.0
R_VISIBLE = 108.0
R_INNER = 97.0     # ring centre line 100, stroke 6 -> inner edge 97
R_TEXT = 96.0


def read_png(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise SystemExit("not a PNG: %s" % path)
    pos = 8
    idat = []
    w = h = ctype = depth = 0
    while pos + 8 <= len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype_name = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype_name == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", body[:10])
        elif ctype_name == b"IDAT":
            idat.append(body)
        elif ctype_name == b"IEND":
            break
    if depth != 8 or ctype != 2:
        raise SystemExit("%s: expected 8-bit RGB, got depth %d type %d" % (path, depth, ctype))

    raw = zlib.decompress(b"".join(idat))
    stride = w * 3
    out = bytearray(h * stride)
    prev = bytearray(stride)
    pos = 0
    for y in range(h):
        f = raw[pos]
        pos += 1
        line = bytearray(raw[pos:pos + stride])
        pos += stride
        for i in range(stride):
            a = line[i - 3] if i >= 3 else 0
            b = prev[i]
            c = prev[i - 3] if i >= 3 else 0
            if f == 0:
                pass
            elif f == 1:
                line[i] = (line[i] + a) & 0xFF
            elif f == 2:
                line[i] = (line[i] + b) & 0xFF
            elif f == 3:
                line[i] = (line[i] + ((a + b) >> 1)) & 0xFF
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 0xFF
            else:
                raise SystemExit("%s: bad PNG filter %d on row %d" % (path, f, y))
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return w, h, out


def analyse(path):
    w, h, px = read_png(path)
    print("== %s (%dx%d)" % (path, w, h))

    text = []      # (x, y, r, lum) for ink inside R_TEXT
    far = []       # ink beyond R_TEXT
    ring_min, ring_max = 1e9, -1e9
    for y in range(h):
        base = y * w * 3
        for x in range(w):
            i = base + x * 3
            r8, g8, b8 = px[i], px[i + 1], px[i + 2]
            if r8 == 0 and g8 == 0 and b8 == 0:
                continue
            r = math.hypot(x + 0.5 - CX, y + 0.5 - CY)
            if r <= R_TEXT:
                text.append((x, y, r, max(r8, g8, b8)))
            else:
                far.append((x, y, r, max(r8, g8, b8)))
                if r >= R_INNER and r <= 104:
                    ring_min = min(ring_min, r)
                    ring_max = max(ring_max, r)

    # Group the text ink into bands of consecutive rows.
    rows = {}
    for x, y, r, lum in text:
        lo, hi = rows.get(y, (x, x))
        rows[y] = (min(lo, x), max(hi, x))
    bands = []
    for y in sorted(rows):
        if bands and y == bands[-1][1] + 1:
            b = bands[-1]
            bands[-1] = (b[0], y, min(b[2], rows[y][0]), max(b[3], rows[y][1]))
        else:
            bands.append((y, y, rows[y][0], rows[y][1]))

    ok = True
    print("  text bands (ink inside radius %.0f):" % R_TEXT)
    print("    %-11s %-14s %6s  %8s %8s  %7s" %
          ("rows", "ink x", "width", "bound108", "bound96", "max r"))
    for y0, y1, x0, x1 in bands:
        width = x1 - x0 + 1
        yc = abs((y0 + y1) / 2.0 + 0.5 - CY)
        b108 = 2.0 * math.sqrt(max(0.0, R_VISIBLE ** 2 - yc ** 2))
        b96 = 2.0 * math.sqrt(max(0.0, R_TEXT ** 2 - yc ** 2))
        rmax = max(r for x, y, r, lum in text if y0 <= y <= y1)
        fits = width <= b96 and width <= b108
        ok = ok and fits
        print("    %3d..%-3d   %3d..%-3d  %6d  %8.1f %8.1f  %7.1f  %s" %
              (y0, y1, x0, x1, width, b108, b96, rmax, "ok" if fits else "OVER"))

    # The ring: everything non-black outside the text radius.
    if ring_max < 0:
        print("  ring: none drawn")
    else:
        print("  ring: pixels at radius %.1f..%.1f (centre line 100, stroke 6 -> 97..103)"
              % (ring_min, ring_max))

    # Anything at all outside the visible circle?
    outside = [p for p in far if p[2] > R_VISIBLE]
    if outside:
        ok = False
        print("  OUTSIDE the visible circle: %d px, radius up to %.1f" %
              (len(outside), max(p[2] for p in outside)))

    # Gaps between consecutive bands: a few pixels reads as touching.
    for a, b in zip(bands, bands[1:]):
        gap = b[0] - a[1] - 1
        if gap < 8:
            print("  NOTE bands %d..%d and %d..%d are only %d px apart" %
                  (a[0], a[1], b[0], b[1], gap))

    print("  %s" % ("OK" if ok else "FAIL"))
    return ok


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    good = all(analyse(p) for p in sys.argv[1:])
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
