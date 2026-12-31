"""Genere include/Fonts.h : police Inter (licence OFL, voir tools/Inter-OFL.txt) en niveaux de gris 4 bits.
Usage : python tools/make_fonts.py chemin/Inter[opsz,wght].ttf   (demande Pillow)"""
import sys
from PIL import Image, ImageDraw, ImageFont

TEXT = [chr(c) for c in range(32, 127)] + [chr(c) for c in range(0xA1, 0x100) if c != 0xAD] + list("ŒœŸ–—‘’“”•…€™")
NUM = list(" -0123456789:°")
FONTS = [("F_S", 11.5, 560, TEXT), ("F_M", 14, 500, TEXT), ("F_B", 14, 680, TEXT),
         ("F_L", 18, 680, TEXT), ("F_H", 24, 680, TEXT), ("F_T", 42, 600, NUM), ("F_C", 54, 650, NUM), ("F_X", 98, 650, list("-0123456789:"))]

out = ["// Fichier genere par tools/make_fonts.py : ne pas modifier a la main.",
       "// Police Inter, Copyright The Inter Project Authors, licence SIL OFL 1.1.", "#pragma once", "#include <stdint.h>", "",
       "struct Glyph { uint16_t cp, off, adv16; uint8_t w, h; int8_t left, top; };",
       "struct Font  { const Glyph* g; const uint8_t* bits; uint16_t n; uint8_t capH, lineH; };", ""]
total = 0
for name, size, wght, chars in FONTS:
    f = ImageFont.truetype(sys.argv[1], size)
    f.set_variation_by_axes([max(14, min(32, size)), wght])
    big = ImageFont.truetype(sys.argv[1], 1000)   # chasse exacte, sans l'arrondi au pixel des petites tailles
    big.set_variation_by_axes([max(14, min(32, size)), wght])
    bits, glyphs = bytearray(), []
    K = 16   # dessin agrandi puis reduit : formes fideles, sans deformation de "hinting" aux petites tailles
    huge = ImageFont.truetype(sys.argv[1], size * K)
    huge.set_variation_by_axes([max(14, min(32, size)), wght])
    for ch in sorted(set(chars), key=ord):
        X0, Y0, X1, Y1 = huge.getbbox(ch, anchor="ls")
        x0, y0, x1, y1 = X0 // K, Y0 // K, -(-X1 // K), -(-Y1 // K)
        w, h, off = x1 - x0, y1 - y0, len(bits)
        if ch == " " or w <= 0 or h <= 0:
            w = h = x0 = y0 = 0
        else:
            im = Image.new("L", (w * K, h * K), 0)
            ImageDraw.Draw(im).text((-x0 * K, -y0 * K), ch, font=huge, fill=255, anchor="ls")
            px = im.resize((w, h), Image.BOX).tobytes()
            nib = [min(15, round(15 * (p / 255) ** 0.8)) for p in px]   # leger renfort : petits traits plus francs
            if len(nib) & 1: nib.append(0)
            bits += bytes(nib[i] << 4 | nib[i + 1] for i in range(0, len(nib), 2))
        assert off < 65536 and w < 256 and h < 256
        glyphs.append((ord(ch), off, round(big.getlength(ch) * size / 1000 * 16 + (3 if size < 13 else 1)), w, h, x0, y0))
    cap = round(-huge.getbbox("0", anchor="ls")[1] / K)
    total += len(bits) + 10 * len(glyphs)
    out.append(f"static const uint8_t {name}_BITS[] = {{")
    out += [",".join(map(str, bits[i:i + 40])) + "," for i in range(0, len(bits), 40)]
    out.append("};")
    out.append(f"static const Glyph {name}_G[] = {{")
    out += ["{%d,%d,%d,%d,%d,%d,%d}," % g for g in glyphs]
    out.append("};")
    out.append(f"static const Font {name} = {{ {name}_G, {name}_BITS, {len(glyphs)}, {cap}, {round(size * 1.3)} }};")
    out.append("")
open("include/Fonts.h", "w", encoding="utf-8", newline="\n").write("\n".join(out))
print("Fonts.h :", total, "octets en flash")
