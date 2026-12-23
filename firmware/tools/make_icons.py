# Draws the icons (status and music) and generates src/ui/fonts/font_icons_20.c and font_media_36.c (4 bpp). Needs Pillow.
# Usage, from firmware/:  python tools/make_icons.py
import math
import sys

from PIL import Image, ImageDraw

W, H, K = 16, 20, 8  # glyph size and smoothing factor
PEN = 2.0


def line(d, pts, w=PEN, fill=255):
    r = w * K / 2
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        d.line([x0 * K, y0 * K, x1 * K, y1 * K], fill=fill, width=int(w * K))
    for x, y in pts:
        d.ellipse([x * K - r, y * K - r, x * K + r, y * K + r], fill=fill)


def bluetooth(d):
    line(d, [(3, 5.5), (12, 14), (7.5, 18.5), (7.5, 1.5), (12, 6), (3, 14.5)])


def usb(d):
    line(d, [(8, 4), (8, 16)])
    d.polygon([(8 * K, 0), (11 * K, 5 * K), (5 * K, 5 * K)], fill=255)
    d.ellipse([5.5 * K, 14.5 * K, 10.5 * K, 19.5 * K], fill=255)
    line(d, [(8, 13.5), (3, 10.5), (3, 8)], 1.6)
    d.ellipse([1 * K, 5.5 * K, 5 * K, 9.5 * K], fill=255)
    line(d, [(8, 11.5), (13, 9), (13, 7)], 1.6)
    d.rectangle([11 * K, 4 * K, 15 * K, 8 * K], fill=255)


def strike(d):
    line(d, [(1.2, 16.6), (14.8, 3.4)], 3.8, 0)  # gap so the strike-through line stands out
    line(d, [(1.2, 16.6), (14.8, 3.4)], 1.5)


def bars(level):
    def draw(d):
        for i in range(4):
            x = 0.6 + i * 3.8
            d.rectangle([x * K, (15.5 - 3.6 * i) * K, (x + 2.6) * K, 19 * K], fill=255 if i < level else 70)
    return draw


def media(kind):
    def draw(d):
        def tri(x0, x1):  # points towards x1
            d.polygon([(x0 * K, 5 * K), (x0 * K, 31 * K), (x1 * K, 18 * K)], fill=255)
        if kind == "play":
            tri(9, 31)
        elif kind == "pause":
            d.rectangle([8 * K, 5 * K, 15 * K, 31 * K], fill=255)
            d.rectangle([21 * K, 5 * K, 28 * K, 31 * K], fill=255)
        elif kind == "next":
            tri(6, 25)
            d.rectangle([25 * K, 5 * K, 30 * K, 31 * K], fill=255)
        else:
            tri(30, 11)
            d.rectangle([6 * K, 5 * K, 11 * K, 31 * K], fill=255)
    return draw


def render(draw, off, w, h):
    im = Image.new("L", (w * K, h * K), 0)
    d = ImageDraw.Draw(im)
    draw(d)
    if off:
        strike(d)
    return im.resize((w, h), Image.BOX)


def write_font(name, first, glyphs, w, h, line_height, base_line, ofs_y):
    size = math.ceil(w * h / 2)
    out = ["// Generado por tools/make_icons.py: no editar a mano.", '#include "lvgl.h"', "",
           "static const uint8_t glyph_bitmap[] = {"]
    for g in glyphs:
        px = [p >> 4 for p in g.tobytes()]
        data = [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
        out += ["    " + " ".join("0x%02x," % b for b in data[i:i + 16]) for i in range(0, len(data), 16)]
    out += ["};", "", "static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {",
            "    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},"]
    out += ["    {.bitmap_index = %d, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = 0, .ofs_y = %d},"
            % (i * size, w * 16, w, h, ofs_y) for i in range(len(glyphs))]
    out += ["};", "", "static const lv_font_fmt_txt_cmap_t cmaps[] = {",
            "    {.range_start = 0x%X, .range_length = %d, .glyph_id_start = 1, .unicode_list = NULL," % (first, len(glyphs)),
            "     .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}};", "",
            "static const lv_font_fmt_txt_dsc_t font_dsc = {", "    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc,",
            "    .cmaps = cmaps, .cmap_num = 1, .bpp = 4};", "", "const lv_font_t %s = {" % name,
            "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,",
            "    .line_height = %d, .base_line = %d, .dsc = &font_dsc};" % (line_height, base_line), ""]
    open("src/ui/fonts/%s.c" % name, "w", encoding="utf8", newline="\n").write("\n".join(out))


# The order is that of the ICON_* in lib/core/status_line.h.
status = [render(d, off, W, H) for d, off in ((bluetooth, 0), (bluetooth, 1), (usb, 0), (usb, 1), (bars(1), 0),
                                              (bars(2), 0), (bars(3), 0), (bars(4), 0), (bars(4), 1))]
buttons = [render(media(k), 0, 36, 36) for k in ("prev", "play", "pause", "next")]
write_font("font_icons_20", 0xE000, status, W, H, 24, 5, -3)
write_font("font_media_36", 0xE010, buttons, 36, 36, 36, 0, 0)

if len(sys.argv) > 1:  # preview
    sheet = Image.new("L", (400, 40), 0)
    x = 0
    for g in status + buttons:
        sheet.paste(g, (x, 0))
        x += g.width + 6
    sheet.resize((1600, 160), Image.NEAREST).save(sys.argv[1])
