#!/usr/bin/env python3
"""Pack the Poster wallpapers (wallpaper/sliced/*.png, tall 480x800 and wide 800x480) into heysticky/src/poster_art.h.

Run from the repo root:  /usr/bin/python3 tools/make_posters.py
Each wallpaper becomes 1-bit, PackBits-compressed (poster.h unpacks it): tall, wide and a quarter-size one
for the 11b Library. The note box is the largest empty rectangle inside the art
(NOTE_BOX overrides it). Contact sheets with the boxes drawn go to wallpaper/previews/ for checking.
wallpaper/ is not in git: the generated header is.
"""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "wallpaper" / "sliced"
PREV = ROOT / "wallpaper" / "previews"
OUT = ROOT / "heysticky" / "src" / "poster_art.h"

INK = 128        # full size: darker than this is ink (drops the faint grey noise in the art)
INK_SMALL = 200  # quarter size: thin lines fade when shrunk, so lighter grey still counts
MARGIN = 28      # calibration knob: px between the art and the note text, on each side
GRID = 4         # the box search runs on a 4x4-pixel grid (any ink in a cell blocks it)
SPECK = 12       # calibration knob: ink blobs smaller than this many cells across (snowflakes, petals, dots) don't block it

GROUPS = [("everyday", "Everyday", "Hằng ngày"), ("xmas", "Christmas", "Giáng sinh"),
          ("lny", "Lunar New Year", "Tết"), ("print3d", "3D Printing", "In 3D")]
# file stem after "<group>_v_" -> name, Vietnamese name
NAMES = {
    "01_held_down_by_cat": ("Held down by cat", "Mèo giữ giấy"),
    "02_fresh_thought": ("Fresh thought", "Ý tưởng mới"),
    "03_urgent_ish_snail": ("Urgent-ish", "Hơi gấp"),
    "04_brain_ram": ("Brain RAM", "RAM não"),
    "05_fueled_by_coffee": ("Fueled by coffee", "Chạy bằng cà phê"),
    "06_water_this_idea": ("Water this idea", "Tưới ý tưởng"),
    "07_dear_future_me": ("Dear future me", "Gửi tôi tương lai"),
    "08_late_night_genius": ("Late-night genius", "Thiên tài đêm khuya"),
    "01_santa_list": ("Santa's list", "Danh sách ông già Noel"),
    "02_cat_vs_tree": ("Cat vs. tree", "Mèo và cây thông"),
    "03_gingerbread_cocoa": ("Gingerbread", "Bánh gừng"),
    "04_fairy_lights": ("Fairy lights", "Đèn nháy"),
    "05_hot_cocoa": ("Hot cocoa", "Ca cao nóng"),
    "06_gift_wrapped": ("Gift wrapped", "Hộp quà"),
    "07_reindeer_express": ("Reindeer express", "Tuần lộc giao quà"),
    "08_chill_snowman": ("Chill snowman", "Người tuyết"),
    "01_lucky_envelope": ("Lucky envelope", "Bao lì xì"),
    "02_lion_dance_cat": ("Lion-dance cat", "Mèo múa lân"),
    "03_banh_chung_tea": ("Bánh chưng & tea", "Bánh chưng & trà"),
    "04_lantern_garland": ("Lanterns", "Đèn lồng"),
    "05_lucky_cat": ("Lucky cat", "Mèo thần tài"),
    "06_spring_blossom": ("Spring blossom", "Hoa xuân"),
    "07_kumquat_pot": ("Kumquat pot", "Chậu quất"),
    "08_firecracker_burst": ("Firecrackers", "Pháo hoa giấy"),
    "01_bambu_p2s": ("P2S Printer", "Máy in P2S"),
    "02_filament_stack": ("Filament stack", "Chồng cuộn nhựa"),
}
NOTE_BOX = {}  # "everyday_v_01_held_down_by_cat": (x, y, w, h) where the box search picks badly


def ink_bits(im, size, threshold):
    """Grey image -> rows of 0/1 (1 = ink) at size."""
    g = im.convert("L")
    if g.size != size:
        g = g.resize(size, getattr(Image, "Resampling", Image).LANCZOS)
    w, h = size
    px = g.load()
    return [[1 if px[x, y] < threshold else 0 for x in range(w)] for y in range(h)]


def pack_rows(rows):
    """0/1 rows -> MSB-first bytes, rows padded to whole bytes (as drawBitmap reads them)."""
    out = bytearray()
    for r in rows:
        for x in range(0, len(r), 8):
            b = 0
            for k in range(8):
                b = (b << 1) | (r[x + k] if x + k < len(r) else 0)
            out.append(b)
    return bytes(out)


def packbits(b):
    """PackBits: n 0..127 = n+1 literal bytes follow; n 129..255 = the next byte 257-n times."""
    out, i, n = bytearray(), 0, len(b)
    while i < n:
        run = 1
        while i + run < n and run < 128 and b[i + run] == b[i]:
            run += 1
        if run > 1:
            out += bytes([257 - run, b[i]])
            i += run
            continue
        j = i + 1
        while j < n and j - i < 128 and not (j + 1 < n and b[j] == b[j + 1]):
            j += 1
        out += bytes([j - i - 1]) + b[i:j]
        i = j
    return bytes(out)


def unpackbits(b, size):  # the same loop as poster.h, so the round trip is checked here too
    out, i = bytearray(), 0
    while len(out) < size:
        n = b[i]
        if n < 128:
            out += b[i + 1:i + 2 + n]
            i += 2 + n
        else:
            out += bytes([b[i + 1]]) * (257 - n)
            i += 2
    return bytes(out)


def largest_empty(rows):
    """Largest all-zero rectangle on a GRID-coarse copy of rows -> (x, y, w, h) in pixels."""
    h, w = len(rows), len(rows[0])
    gw, gh = w // GRID, h // GRID
    cell = [[any(rows[y][x] for y in range(gy * GRID, gy * GRID + GRID) for x in range(gx * GRID, gx * GRID + GRID))
             for gx in range(gw)] for gy in range(gh)]
    seen = [[False] * gw for _ in range(gh)]
    for sy in range(gh):  # drop specks: blobs whose bounding box is under SPECK cells both ways
        for sx in range(gw):
            if not cell[sy][sx] or seen[sy][sx]:
                continue
            blob, todo = [], [(sx, sy)]
            seen[sy][sx] = True
            while todo:
                x, y = todo.pop()
                blob.append((x, y))
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if 0 <= nx < gw and 0 <= ny < gh and cell[ny][nx] and not seen[ny][nx]:
                        seen[ny][nx] = True
                        todo.append((nx, ny))
            xs, ys = [b[0] for b in blob], [b[1] for b in blob]
            if max(xs) - min(xs) < SPECK and max(ys) - min(ys) < SPECK:
                for x, y in blob:
                    cell[y][x] = False
    best, hist = (0, 0, 0, 0, 0), [0] * gw
    for gy in range(gh):
        hist = [0 if cell[gy][x] else hist[x] + 1 for x in range(gw)]
        stack = []
        for x in range(gw + 1):
            cur = hist[x] if x < gw else 0
            start = x
            while stack and stack[-1][1] >= cur:
                start, hh = stack.pop()
                area = hh * (x - start)
                if area > best[0]:
                    best = (area, start, gy - hh + 1, x - start, hh)
            stack.append((start, cur))
    _, x, y, bw, bh = best
    return x * GRID, y * GRID, bw * GRID, bh * GRID


def note_box(stem, rows):
    if stem in NOTE_BOX:
        return NOTE_BOX[stem]
    x, y, w, h = largest_empty(rows)
    return x + MARGIN, y + MARGIN, w - 2 * MARGIN, h - 2 * MARGIN


def c_array(name, data):
    return f"const uint8_t {name}[] PROGMEM = {{{', '.join(f'0x{b:02x}' for b in data)}}};"


def sheet(items, cell, cols, path):
    """items: (rows, box, label) -> one contact sheet, boxes in red."""
    cw, ch = cell
    out = Image.new("RGB", (cols * (cw + 20) + 20, ((len(items) + cols - 1) // cols) * (ch + 50) + 20), "white")
    d = ImageDraw.Draw(out)
    for i, (rows, box, label) in enumerate(items):
        ox, oy = 20 + (i % cols) * (cw + 20), 20 + (i // cols) * (ch + 50)
        im = Image.new("1", (len(rows[0]), len(rows)), 1)
        im.putdata([1 - v for r in rows for v in r])
        out.paste(im.convert("RGB"), (ox, oy))
        x, y, w, h = box
        d.rectangle((ox + x, oy + y, ox + x + w - 1, oy + y + h - 1), outline="red", width=3)
        d.text((ox, oy + ch + 8), label, fill="black")
    out.save(path)


def main():
    PREV.mkdir(exist_ok=True)
    lines = ["// Generated by tools/make_posters.py from wallpaper/sliced - do not edit.", "#pragma once",
             "#include \"../poster.h\""]
    table, total, tall, wide = [], 0, [], []
    for gi, (group, _, _) in enumerate(GROUPS):
        for f in sorted(SRC.glob(f"{group}_v_*.png")):
            key = f.stem[len(group) + 3:]
            name, vi = NAMES[key]
            im_v, im_h = Image.open(f), Image.open(SRC / f"{group}_h_{key}.png")
            v = ink_bits(im_v, (480, 800), INK)
            h = ink_bits(im_h, (800, 480), INK)
            quarter = ink_bits(im_v, (120, 200), INK_SMALL)
            bv, bh = note_box(f"{group}_v_{key}", v), note_box(f"{group}_h_{key}", h)
            sym = f"WP_{group.upper()}_{key[:2]}"
            for suffix, rows in (("V", v), ("H", h), ("QTR", quarter)):
                raw = pack_rows(rows)
                packed = packbits(raw)
                assert unpackbits(packed, len(raw)) == raw, f"{sym}_{suffix} round trip"
                lines.append(c_array(f"{sym}_{suffix}", packed))
                total += len(packed)
            table.append(f"  {{\"{group}-{key[:2]}\", \"{name}\", \"{vi}\", {gi}, {sym}_V, {sym}_H, {sym}_QTR, "
                         f"{{{', '.join(map(str, bv))}}}, {{{', '.join(map(str, bh))}}}}},")
            tall.append((v, bv, f"{group} {key}"))
            wide.append((h, bh, f"{group} {key}"))
            print(f"{sym}  tall box {bv}  wide box {bh}")
    lines += ["inline const Wallpaper WALLPAPERS[] = {", *table, "};",
              "constexpr int WP_GROUPS = %d;" % len(GROUPS),
              "inline const char *const WP_GROUP[][2] = {%s};" % ", ".join(f'{{"{e}", "{v}"}}' for _, e, v in GROUPS)]
    OUT.write_text("\n".join(lines) + "\n")
    print(f"Wrote {OUT} ({total} bytes of art)")
    sheet(tall, (480, 800), 8, PREV / "tall.png")
    sheet(wide, (800, 480), 6, PREV / "wide.png")
    print(f"Previews in {PREV}")


if __name__ == "__main__":
    main()
