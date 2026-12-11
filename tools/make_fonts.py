"""Generate Ghostlight's anti-aliased UI fonts (src/ui_fonts.cpp).

TFT_eSPI draws "smooth" fonts from VLW data: a 24-byte header, 28 bytes of
metrics per glyph and an 8-bit coverage bitmap per glyph. This renders each
glyph from a TrueType font with FreeType (via Pillow) and writes the VLW data
as C arrays, so the fonts live in flash and need no file system.

The fonts are made from Chakra Petch (Copyright 2018 The Chakra Petch Project
Authors, SIL Open Font License 1.1). The TrueType files and the license are in
tools/fonts/ (from github.com/google/fonts); the license is also copied to
src/fonts_OFL.txt.

It also writes src/web_fonts.cpp: the same two weights as small WOFF files
(Latin only) for the settings web page, so the page needs nothing from the
internet. That part needs fontTools.

usage: python tools/make_fonts.py [--preview out.png]
"""
import argparse
import io
import math
import os
import struct

from PIL import Image, ImageDraw, ImageFont

FONT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fonts')
MEDIUM = 'ChakraPetch-Medium.ttf'
SEMIBOLD = 'ChakraPetch-SemiBold.ttf'

ASCII = ''.join(chr(c) for c in range(0x21, 0x7F))
EXTRA = '\u00b0\u00b7\u2026'  # degree sign, middle dot, ellipsis

# name, file, pixel size, characters, gamma (<1 makes small text a little heavier)
FONTS = [
    ('FONT_CAPTION', SEMIBOLD, 12, ASCII + EXTRA, 0.85),
    ('FONT_BODY', MEDIUM, 15, ASCII + EXTRA, 0.9),
    ('FONT_VALUE', SEMIBOLD, 24, ASCII + EXTRA, 1.0),
    ('FONT_DISPLAY', SEMIBOLD, 46, '0123456789.-p:', 1.0),
]
SPACE_EM = 0.26  # space width; TFT_eSPI derives it from the header's ascent + descent


def glyph(font, ch, ascent, gamma):
    """Returns (bitmap bytes, width, height, xAdvance, dY, dX) for one character."""
    mask, (ox, oy) = font.getmask2(ch, mode='L')
    w, h = mask.size
    data = bytes(mask)
    if gamma != 1.0 and data:
        lut = bytes(min(255, round(255 * (v / 255) ** gamma)) for v in range(256))
        data = data.translate(lut)
    adv = round(font.getlength(ch))
    return data, w, h, adv, ascent - oy, ox


def build(path, size, chars, gamma):
    font = ImageFont.truetype(path, size)
    ascent, descent = font.getmetrics()
    glyphs = []
    for ch in sorted(set(chars), key=ord):
        data, w, h, adv, dy, dx = glyph(font, ch, ascent, gamma)
        glyphs.append((ord(ch), data, w, h, adv, dy, dx))
    # Header ascent + descent only set the space width (line metrics come from the glyphs).
    space = max(3, round(size * SPACE_EM))
    hdr_sum = math.ceil(space * 7 / 2)  # TFT_eSPI: spaceWidth = (ascent + descent) * 2 / 7, rounded down
    hdr_asc = min(ascent, hdr_sum - 1)
    hdr_desc = hdr_sum - hdr_asc
    out = struct.pack('>6i', len(glyphs), 11, size, 0, hdr_asc, hdr_desc)
    for code, data, w, h, adv, dy, dx in glyphs:
        out += struct.pack('>7i', code, h, w, adv, dy, dx, 0)
    for g in glyphs:
        out += g[1]
    return out, glyphs, space


# Characters the web page uses: printable ASCII, Latin-1, and a few symbols.
WEB_UNICODES = list(range(0x20, 0x7F)) + list(range(0xA0, 0x100)) + [
    0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x25BE, 0x25CF]


def web_font(path):
    """The font cut down to WEB_UNICODES, as WOFF bytes."""
    from fontTools import subset
    opts = subset.Options()
    opts.flavor = 'woff'
    opts.layout_features = ['kern']
    opts.hinting = False
    opts.desubroutinize = True
    font = subset.load_font(path, opts)
    sub = subset.Subsetter(opts)
    sub.populate(unicodes=WEB_UNICODES)
    sub.subset(font)
    buf = io.BytesIO()
    subset.save_font(font, buf, opts)
    return buf.getvalue()


def c_array(name, data, comment):
    lines = [f'// {comment}', f'const uint8_t {name}[] PROGMEM = {{']
    for i in range(0, len(data), 24):
        lines.append('  ' + ', '.join(f'0x{b:02x}' for b in data[i:i + 24]) + ',')
    lines.append('};')
    return '\n'.join(lines)


def preview(fonts, out):
    """Draws sample text the way TFT_eSPI would, on the default theme's colours."""
    bg, panel, text, dim, accent = (8, 20, 24), (16, 32, 48), (255, 255, 255), (156, 170, 230), (0, 255, 0)
    img = Image.new('RGB', (240, 200), bg)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((8, 8, 115, 77), 10, fill=panel, outline=(49, 61, 99))
    d.rounded_rectangle((124, 8, 231, 77), 10, fill=panel, outline=(49, 61, 99))

    def draw(name, s, x, y, color, surface):
        _, glyphs, space = fonts[name]
        table = {g[0]: g for g in glyphs}
        max_asc = max(g[5] for g in glyphs)
        for ch in s:
            if ch == ' ':
                x += space
                continue
            code, data, w, h, adv, dy, dx = table[ord(ch)]
            top = y + max_asc - dy
            for j in range(h):
                for i in range(w):
                    a = data[j * w + i] / 255
                    if a:
                        img.putpixel((x + dx + i, top + j),
                                     tuple(round(c * a + b * (1 - a)) for c, b in zip(color, surface)))
            x += adv

    draw('FONT_BODY', 'Outdoor', 18, 14, dim, panel)
    draw('FONT_VALUE', '14.7\u00b0C', 18, 32, text, panel)
    draw('FONT_BODY', 'H 15\u00b0  L 12\u00b0', 18, 56, accent, panel)
    draw('FONT_BODY', 'Downloads', 134, 14, dim, panel)
    draw('FONT_VALUE', '107', 134, 32, text, panel)
    draw('FONT_CAPTION', '1h 17m  487 GB', 134, 59, accent, panel)
    draw('FONT_DISPLAY', '33.7p', 10, 90, (255, 165, 0), bg)
    draw('FONT_CAPTION', 'Now, until 8:30 PM  \u00b7  Next 32.9p', 10, 150, dim, bg)
    draw('FONT_BODY', 'Home    Notes    Status    Energy', 12, 172, dim, bg)
    img.resize((720, 600), Image.NEAREST).save(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--preview')
    args = ap.parse_args()
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    fonts, parts = {}, []
    for name, file, size, chars, gamma in FONTS:
        data, glyphs, space = build(os.path.join(FONT_DIR, file), size, chars, gamma)
        fonts[name] = (data, glyphs, space)
        weight = 'SemiBold' if file == SEMIBOLD else 'Medium'
        parts.append(c_array(name, data, f'{size} px {weight}, {len(glyphs)} glyphs, {len(data)} bytes'))
        print(f'{name}: {size}px {weight}, {len(glyphs)} glyphs, {len(data)} bytes')
    header = ('// Generated by tools/make_fonts.py - do not edit.\n'
              '// Anti-aliased UI fonts made from Chakra Petch, Copyright 2018 The Chakra Petch\n'
              '// Project Authors. Licensed under the SIL Open Font License 1.1 (see fonts_OFL.txt).\n'
              '#include <Arduino.h>\n#include "ui_fonts.h"\n\n')
    with open(os.path.join(root, 'src', 'ui_fonts.cpp'), 'w', newline='\n') as f:
        f.write(header + '\n\n'.join(parts) + '\n')

    web_parts = []
    for name, file in (('WEB_FONT_MEDIUM', MEDIUM), ('WEB_FONT_SEMIBOLD', SEMIBOLD)):
        data = web_font(os.path.join(FONT_DIR, file))
        web_parts.append(c_array(name, data, f'{file} as WOFF, {len(data)} bytes'))
        web_parts.append(f'const size_t {name}_LEN = sizeof({name});')
        print(f'{name}: {len(data)} bytes')
    web_header = ('// Generated by tools/make_fonts.py - do not edit.\n'
                  '// Chakra Petch for the web page, Copyright 2018 The Chakra Petch Project Authors.\n'
                  '// Licensed under the SIL Open Font License 1.1 (see fonts_OFL.txt).\n'
                  '#include <Arduino.h>\n#include "web_style.h"\n\n')
    with open(os.path.join(root, 'src', 'web_fonts.cpp'), 'w', newline='\n') as f:
        f.write(web_header + '\n'.join(web_parts) + '\n')
    if args.preview:
        preview(fonts, args.preview)


if __name__ == '__main__':
    main()
