"""Generate Xftp-style 16px toolbar icons (gray line art, blue/green accents).

Outputs individual .ico files (16+24 px) consumed by the .rc toolbar section.
Deliberately NOT pixel-identical to Xftp (documented trade-off in macdonald.md),
only visually consistent: thin strokes, neutral gray, one accent per action.
"""
from PIL import Image, ImageDraw

GRAY = (96, 104, 116, 255)
DARK = (64, 72, 84, 255)
BLUE = (32, 108, 196, 255)
GREEN = (34, 140, 72, 255)
RED = (196, 48, 48, 255)
AMBER = (206, 140, 32, 255)


def new():
    return Image.new("RGBA", (48, 48), (0, 0, 0, 0))


def scaled(fn):
    """Draw at 48px then downsample to 16/24 for crisp small icons."""
    img = new()
    d = ImageDraw.Draw(img)
    fn(d)
    return img


def ico(img, name):
    img.save(name, format="ICO", sizes=[(16, 16), (24, 24), (32, 32)])
    print("wrote", name)


# ---- individual glyphs (coordinates are in 48px space) ----
def g_new(d):
    d.rectangle([10, 6, 30, 38], outline=GRAY, width=5)
    d.line([15, 13, 25, 13], fill=GRAY, width=4)
    d.line([15, 20, 25, 20], fill=GRAY, width=4)
    d.line([32, 26, 42, 26], fill=BLUE, width=4)
    d.line([37, 21, 37, 31], fill=BLUE, width=4)


def g_connect(d):
    d.ellipse([6, 10, 20, 24], outline=BLUE, width=5)
    d.ellipse([28, 24, 42, 38], outline=BLUE, width=5)
    d.line([18, 22, 30, 30], fill=BLUE, width=5)


def g_disconnect(d):
    # Two link halves on one horizontal axis plus a red slash. The previous
    # diagonal pair rendered as "%" at 16px.
    d.arc([3, 15, 21, 33], 90, 270, fill=GRAY, width=5)
    d.arc([27, 15, 45, 33], 270, 90, fill=GRAY, width=5)
    d.line([6, 24, 42, 24], fill=RED, width=3)


def g_up(d):
    d.line([24, 6, 24, 40], fill=GRAY, width=4)
    d.polygon([(24, 4), (14, 18), (34, 18)], fill=GREEN)


def g_down(d):
    d.line([24, 8, 24, 40], fill=GRAY, width=4)
    d.polygon([(24, 44), (14, 30), (34, 30)], fill=BLUE)


def g_refresh(d):
    d.arc([9, 9, 39, 39], 40, 320, fill=BLUE, width=4)
    d.polygon([(36, 6), (43, 17), (30, 16)], fill=BLUE)


def g_delete(d):
    d.rectangle([14, 16, 34, 42], outline=GRAY, width=5)
    d.line([10, 12, 38, 12], fill=GRAY, width=4)
    d.line([19, 7, 29, 7], fill=GRAY, width=5)
    d.line([20, 22, 20, 36], fill=RED, width=4)
    d.line([28, 22, 28, 36], fill=RED, width=4)


def g_rename(d):
    d.line([9, 38, 12, 28], fill=GRAY, width=5)
    d.polygon([(12, 28), (26, 14), (34, 22), (20, 36)], fill=AMBER)
    d.rectangle([10, 38, 38, 41], fill=GRAY)


def g_mkdir(d):
    d.polygon([(6, 16), (20, 16), (24, 21), (42, 21), (42, 38), (6, 38)], outline=GRAY, width=5)
    d.line([34, 26, 42, 26], fill=BLUE, width=5)
    d.line([38, 22, 38, 30], fill=BLUE, width=5)


def g_copy(d):
    d.rectangle([8, 10, 28, 34], outline=GRAY, width=5)
    d.rectangle([18, 18, 40, 42], outline=BLUE, width=5)


def g_paste(d):
    d.rectangle([12, 8, 36, 42], outline=GRAY, width=5)
    d.rectangle([19, 5, 29, 12], fill=(255, 255, 255, 255), outline=GRAY, width=4)
    d.line([18, 24, 30, 24], fill=BLUE, width=5)
    d.line([18, 32, 30, 32], fill=BLUE, width=5)


def g_chmod(d):
    # padlock: body + shackle + keyhole
    d.rectangle([12, 22, 36, 42], outline=GRAY, width=5)
    d.arc([15, 6, 33, 30], 180, 360, fill=GRAY, width=5)
    d.line([15, 18, 15, 23], fill=GRAY, width=5)
    d.line([33, 18, 33, 23], fill=GRAY, width=5)
    d.ellipse([21, 28, 27, 34], fill=AMBER)


def g_edit(d):
    d.line([10, 40, 34, 16], fill=AMBER, width=4)
    d.polygon([(34, 16), (40, 10), (44, 14), (38, 20)], fill=GRAY)
    d.line([8, 43, 22, 43], fill=GRAY, width=5)


def g_sync(d):
    d.arc([8, 12, 32, 36], 90, 270, fill=BLUE, width=4)
    d.arc([16, 12, 40, 36], 270, 90, fill=GREEN, width=4)
    d.polygon([(32, 8), (38, 15), (26, 15)], fill=BLUE)
    d.polygon([(16, 40), (10, 33), (22, 33)], fill=GREEN)


def g_filter(d):
    d.polygon([(8, 8), (40, 8), (28, 24), (28, 40), (20, 44), (20, 24)], fill=(184, 192, 204, 255), outline=GRAY)


def g_exec(d):
    d.rectangle([6, 10, 42, 38], outline=GRAY, width=5)
    d.line([13, 20, 20, 26], fill=BLUE, width=5)
    d.line([20, 26, 13, 32], fill=BLUE, width=5)
    d.line([24, 32, 34, 32], fill=BLUE, width=5)


def g_settings(d):
    import math as _m
    # Gear: teeth kept short and flush with a heavy ring. Long thin teeth read
    # as sun rays at 16px.
    cx = cy = 24
    for k in range(8):
        a = k * 45
        x0 = cx + 15 * _m.cos(_m.radians(a)); y0 = cy + 15 * _m.sin(_m.radians(a))
        x1 = cx + 20 * _m.cos(_m.radians(a)); y1 = cy + 20 * _m.sin(_m.radians(a))
        d.line([x0, y0, x1, y1], fill=GRAY, width=7)
    d.ellipse([11, 11, 37, 37], outline=GRAY, width=5)
    d.ellipse([19, 19, 29, 29], fill=(255, 255, 255, 255), outline=BLUE, width=3)


def g_about(d):
    d.ellipse([8, 8, 40, 40], outline=BLUE, width=5)
    d.ellipse([22, 14, 26, 18], fill=BLUE)
    d.line([24, 22, 24, 34], fill=BLUE, width=5)


def g_parent(d):
    # folder with an up arrow: reads as "go to parent directory"
    d.polygon([(8, 18), (20, 18), (24, 23), (40, 23), (40, 40), (8, 40)], outline=GRAY, width=5)
    d.line([24, 37, 24, 27], fill=BLUE, width=4)
    d.polygon([(24, 23), (18, 31), (30, 31)], fill=BLUE)


def g_search(d):
    d.ellipse([10, 8, 32, 30], outline=GRAY, width=5)
    d.line([30, 28, 40, 40], fill=GRAY, width=4)


def g_hist(d):
    d.arc([10, 12, 38, 40], 140, 40, fill=GRAY, width=5)
    d.polygon([(30, 6), (40, 14), (30, 20)], fill=GRAY)
    d.line([24, 20, 24, 26], fill=BLUE, width=5)


GLYPHS = {
    "tb_new": g_new, "tb_connect": g_connect, "tb_disconnect": g_disconnect,
    "tb_upload": g_up, "tb_down": g_down, "tb_refresh": g_refresh,
    "tb_delete": g_delete, "tb_rename": g_rename, "tb_mkdir": g_mkdir,
    "tb_copy": g_copy, "tb_paste": g_paste, "tb_chmod": g_chmod,
    "tb_edit": g_edit, "tb_sync": g_sync, "tb_filter": g_filter,
    "tb_exec": g_exec, "tb_settings": g_settings, "tb_about": g_about,
    "tb_parent": g_parent, "tb_search": g_search, "tb_hist": g_hist,
}

if __name__ == "__main__":
    for name, fn in GLYPHS.items():
        ico(scaled(fn), name + ".ico")
