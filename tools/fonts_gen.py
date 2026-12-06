# Renders clock digits from TrueType fonts into anti-aliased alpha bitmaps -> fonts.h
import os
from PIL import Image, ImageDraw, ImageFont
FONTS = [("Bold", "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"),
         ("Regular", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"),
         ("Mono", "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf")]
HEIGHTS = [48]  # one master size; the firmware scales it down to any height
CHARS = "0123456789:APM"

def render(path, target):
    # find the point size whose '0' is `target` px tall
    lo, hi = 4, 200
    while lo < hi:
        mid = (lo + hi + 1) // 2
        f = ImageFont.truetype(path, mid)
        b = f.getbbox("0")
        if b[3] - b[1] <= target: lo = mid
        else: hi = mid - 1
    f = ImageFont.truetype(path, lo)
    top = f.getbbox("0")[1]
    glyphs = {}
    for ch in CHARS:
        img = Image.new("L", (target * 3, target * 3), 0)
        ImageDraw.Draw(img).text((target, target - top), ch, font=f, fill=255)
        bb = img.getbbox()
        glyphs[ch] = (img, bb)
    # digit cells share one width (no sideways shuffle as the time changes)
    dw = max(glyphs[c][1][2] - glyphs[c][1][0] for c in "0123456789")
    out = {}
    for ch in CHARS:
        img, (x0, y0, x1, y1) = glyphs[ch]
        w = dw if ch in "0123456789" else (x1 - x0)
        cx = (x0 + x1) // 2
        left = cx - w // 2
        crop = img.crop((left, target, left + w, target + target))
        out[ch] = (w, list(crop.getdata()))
    return out

lines = ["// fonts.h - anti-aliased clock digits, generated from TrueType fonts by fontgen/gen.py.",
         "// Noto Sans Bold / Regular (SIL Open Font License), DejaVu Sans Mono Bold (Bitstream Vera licence).",
         "// Each glyph: alpha 0..255, row-major, `h` rows (48 px masters). Digits share one width; ':' has its own.",
         "#pragma once", "#include <stdint.h>", "", "namespace fx {", "",
         "struct AAGlyphs { uint8_t h, dw, cw; const uint8_t* digit[10]; const uint8_t* colon; uint8_t lw[3]; const uint8_t* letter[3]; };  // letters: A, P, M", ""]
names = []
for fname, path in FONTS:
    for hgt in HEIGHTS:
        g = render(path, hgt)
        base = f"F_{fname}_{hgt}"
        for ch in CHARS:
            w, data = g[ch]
            ident = f"{base}_{'c' if ch == ':' else ch}"
            body = ",".join(str(v) for v in data)
            lines.append(f"static const uint8_t {ident}[{len(data)}] = {{{body}}};")
        dw = g["0"][0]; cw = g[":"][0]
        lw = ", ".join(str(g[c][0]) for c in "APM")
        lines.append(f"static const AAGlyphs {base} = {{{hgt}, {dw}, {cw}, {{" + ",".join(f"{base}_{d}" for d in "0123456789") + f"}}, {base}_c, {{{lw}}}, {{{base}_A, {base}_P, {base}_M}}}};")
        lines.append("")
        names.append(base)
lines.append("// masters, scaled at draw time: 0 Bold, 1 Regular, 2 Mono")
lines.append("static const AAGlyphs* const AA_FONTS[3] = {" + ", ".join(f"&F_{fname}_48" for fname, _ in FONTS) + "};")
lines += ["", "}  // namespace fx", ""]
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../Ambi/fonts.h"), "w").write("\n".join(lines))
# preview sheet
sheet = Image.new("L", (400, 260), 0); y = 0
for fname, path in FONTS:
    for hgt in HEIGHTS:
        g = render(path, hgt); x = 0
        for ch in "12:34":
            w, data = g[ch]; im = Image.new("L", (w, hgt)); im.putdata(data); sheet.paste(im, (x, y)); x += w + 2
        y += hgt + 3
sheet.resize((800, 520), Image.NEAREST).save("preview.png")
print("ok")
