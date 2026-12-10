"""Generate Xftp 8-style toolbar icons: thin gray line art, semantic shapes.

Xftp 8 toolbar (verified against a 1:1, non-scaled 1100x800 window capture):
almost all icons are 1px neutral-gray outline glyphs; only two carry color
(red OpenSSH spiral, green padlock). Shapes are conventional so the meaning
is obvious at a glance. Drawn on a 64px canvas with 3-4px strokes, then
downsampled to 16/24/32px so the small sizes stay crisp thin lines.

Outputs individual .ico files consumed by the .rc toolbar section (5101-5122).
"""
from PIL import Image, ImageDraw

# Neutral grays. DARK for the few icons Xftp renders darker (new/session).
GRAY = (110, 116, 126, 255)
DARK = (70, 76, 86, 255)
RED = (214, 70, 54, 255)      # OpenSSH spiral only
GREEN = (76, 160, 62, 255)    # padlock only
LIGHT = (200, 205, 212, 255)  # inactive / secondary stroke

S = 64  # canvas size; strokes below are in this space


def new():
    return Image.new("RGBA", (S, S), (0, 0, 0, 0))


def scaled(fn):
    img = new()
    d = ImageDraw.Draw(img)
    fn(d)
    return img


def ico(img, name):
    img.save(name, format="ICO", sizes=[(16, 16), (24, 24), (32, 32)])
    print("wrote", name)


# ---- glyphs (64px space; stroke ~3px => ~1px at 16px) ----
def g_new(d):
    # New session: square with a small + at lower-right (Xftp "new session").
    d.rounded_rectangle([8, 8, 40, 40], radius=3, outline=DARK, width=4)
    d.line([24, 18, 24, 30], fill=DARK, width=4)
    d.line([18, 24, 30, 24], fill=DARK, width=4)
    d.line([44, 40, 58, 40], fill=DARK, width=4)
    d.line([51, 33, 51, 47], fill=DARK, width=4)


def g_connect(d):
    # Two chain links joined = connect.
    d.rounded_rectangle([6, 21, 30, 43], radius=10, outline=GRAY, width=4)
    d.rounded_rectangle([30, 21, 56, 43], radius=10, outline=GRAY, width=4)
    d.line([26, 32, 36, 32], fill=GRAY, width=4)


def g_disconnect(d):
    # Broken chain link = disconnect (Xftp shows a link with a slash).
    d.rounded_rectangle([6, 21, 30, 43], radius=10, outline=GRAY, width=4)
    d.rounded_rectangle([34, 21, 58, 43], radius=10, outline=GRAY, width=4)
    d.line([10, 52, 54, 12], fill=RED, width=5)


def g_up(d):
    # Upload: outlined up arrow above a short baseline.
    d.line([32, 8, 32, 44], fill=GRAY, width=4)
    d.line([32, 8, 20, 22], fill=GRAY, width=4)
    d.line([32, 8, 44, 22], fill=GRAY, width=4)
    d.line([14, 52, 50, 52], fill=GRAY, width=4)


def g_down(d):
    # Download: outlined down arrow into a tray.
    d.line([32, 8, 32, 40], fill=GRAY, width=4)
    d.line([32, 40, 20, 26], fill=GRAY, width=4)
    d.line([32, 40, 44, 26], fill=GRAY, width=4)
    d.line([14, 50, 50, 50], fill=GRAY, width=4)


def g_refresh(d):
    # Circular arrow.
    d.arc([10, 10, 54, 54], 40, 320, fill=GRAY, width=4)
    d.line([46, 12, 46, 26], fill=GRAY, width=4)
    d.line([46, 12, 33, 16], fill=GRAY, width=4)


def g_delete(d):
    # Trash can with lid and two lines.
    d.line([10, 18, 54, 18], fill=GRAY, width=4)
    d.line([24, 12, 40, 12], fill=GRAY, width=4)
    d.line([16, 18, 20, 52], fill=GRAY, width=4)
    d.line([48, 18, 44, 52], fill=GRAY, width=4)
    d.line([20, 52, 44, 52], fill=GRAY, width=4)
    d.line([28, 26, 28, 44], fill=GRAY, width=3)
    d.line([36, 26, 36, 44], fill=GRAY, width=3)


def g_rename(d):
    # Pencil over a line = rename.
    d.line([12, 50, 24, 38], fill=GRAY, width=4)
    d.polygon([(24, 38), (44, 14), (52, 22), (30, 44)], outline=GRAY, width=4)
    d.line([12, 54, 34, 54], fill=GRAY, width=4)


def g_mkdir(d):
    # Folder with a small + = new folder.
    d.line([8, 18, 26, 18], fill=GRAY, width=4)
    d.line([26, 18, 31, 24], fill=GRAY, width=4)
    d.line([31, 24, 56, 24], fill=GRAY, width=4)
    d.line([8, 18, 8, 48], fill=GRAY, width=4)
    d.line([56, 24, 56, 48], fill=GRAY, width=4)
    d.line([8, 48, 56, 48], fill=GRAY, width=4)
    d.line([38, 36, 50, 36], fill=GRAY, width=3)
    d.line([44, 30, 44, 42], fill=GRAY, width=3)


def g_copy(d):
    # Two overlapping sheets.
    d.rounded_rectangle([8, 8, 40, 42], radius=2, outline=GRAY, width=4)
    d.rounded_rectangle([22, 20, 56, 54], radius=2, outline=GRAY, width=4)
    d.line([16, 18, 32, 18], fill=GRAY, width=3)
    d.line([16, 26, 30, 26], fill=GRAY, width=3)


def g_paste(d):
    # Clipboard with a sheet.
    d.rounded_rectangle([14, 14, 50, 54], radius=3, outline=GRAY, width=4)
    d.rounded_rectangle([24, 8, 40, 18], radius=2, outline=GRAY, width=4)
    d.line([22, 30, 42, 30], fill=GRAY, width=3)
    d.line([22, 40, 42, 40], fill=GRAY, width=3)


def g_chmod(d):
    # Green padlock = permissions (the one colored icon Xftp has).
    d.arc([18, 8, 46, 36], 180, 360, fill=GREEN, width=5)
    d.rounded_rectangle([12, 28, 52, 56], radius=3, outline=GREEN, width=5)
    d.ellipse([29, 38, 36, 45], fill=GREEN)


def g_edit(d):
    # Pencil writing on a line = direct edit.
    d.polygon([(30, 12), (48, 30), (24, 54), (8, 56), (10, 40)], outline=GRAY, width=4)
    d.line([8, 56, 20, 44], fill=GRAY, width=4)


def g_sync(d):
    # Two curved arrows in a loop.
    d.arc([8, 12, 48, 52], 300, 120, fill=GRAY, width=4)
    d.arc([16, 12, 56, 52], 120, 300, fill=GRAY, width=4)
    d.line([48, 16, 48, 28], fill=GRAY, width=4)
    d.line([48, 16, 36, 18], fill=GRAY, width=4)
    d.line([16, 48, 16, 36], fill=GRAY, width=4)
    d.line([16, 48, 28, 46], fill=GRAY, width=4)


def g_filter(d):
    # Funnel = filter.
    d.line([8, 12, 56, 12], fill=GRAY, width=4)
    d.line([14, 20, 50, 20], fill=GRAY, width=4)
    d.line([20, 26, 20, 38], fill=GRAY, width=4)
    d.line([44, 26, 44, 38], fill=GRAY, width=4)
    d.line([20, 38, 32, 50], fill=GRAY, width=4)
    d.line([44, 38, 32, 50], fill=GRAY, width=4)


def g_exec(d):
    # Terminal window with >_ prompt.
    d.rounded_rectangle([6, 10, 58, 54], radius=3, outline=GRAY, width=4)
    d.line([16, 26, 26, 34], fill=GRAY, width=4)
    d.line([26, 34, 16, 42], fill=GRAY, width=4)
    d.line([32, 44, 46, 44], fill=GRAY, width=4)


def g_settings(d):
    # Gear: short teeth + ring + center.
    import math as _m
    cx = cy = 32
    for k in range(8):
        a = k * 45
        x0 = cx + 17 * _m.cos(_m.radians(a)); y0 = cy + 17 * _m.sin(_m.radians(a))
        x1 = cx + 25 * _m.cos(_m.radians(a)); y1 = cy + 25 * _m.sin(_m.radians(a))
        d.line([x0, y0, x1, y1], fill=DARK, width=5)
    d.ellipse([16, 16, 48, 48], outline=DARK, width=5)
    d.ellipse([26, 26, 38, 38], outline=DARK, width=4)


def g_about(d):
    # Question mark in a circle.
    d.ellipse([8, 8, 56, 56], outline=DARK, width=4)
    d.arc([22, 16, 44, 38], 180, 60, fill=DARK, width=4)
    d.line([33, 32, 33, 34], fill=DARK, width=4)
    d.ellipse([30, 42, 36, 48], fill=DARK)


def g_parent(d):
    # Folder with an up arrow = parent directory.
    d.line([8, 20, 26, 20], fill=GRAY, width=4)
    d.line([26, 20, 31, 26], fill=GRAY, width=4)
    d.line([31, 26, 56, 26], fill=GRAY, width=4)
    d.line([8, 20, 8, 50], fill=GRAY, width=4)
    d.line([56, 26, 56, 50], fill=GRAY, width=4)
    d.line([8, 50, 56, 50], fill=GRAY, width=4)
    d.line([32, 44, 32, 32], fill=GRAY, width=4)
    d.line([32, 32, 26, 38], fill=GRAY, width=4)
    d.line([32, 32, 38, 38], fill=GRAY, width=4)


def g_search(d):
    # Magnifier.
    d.ellipse([10, 10, 40, 40], outline=GRAY, width=4)
    d.line([38, 38, 54, 54], fill=GRAY, width=5)


def g_hist(d):
    # Clockwise arrow with a clock hand = history.
    d.arc([10, 10, 54, 54], 300, 120, fill=GRAY, width=4)
    d.line([48, 14, 48, 28], fill=GRAY, width=4)
    d.line([48, 14, 36, 18], fill=GRAY, width=4)
    d.line([32, 32, 32, 44], fill=GRAY, width=4)
    d.line([32, 32, 42, 38], fill=GRAY, width=4)


def g_compare(d):
    # Two panes with a divider = compare directories.
    d.rounded_rectangle([6, 12, 28, 52], radius=2, outline=GRAY, width=4)
    d.rounded_rectangle([36, 12, 58, 52], radius=2, outline=GRAY, width=4)
    d.line([32, 10, 32, 54], fill=DARK, width=3)


GLYPHS = {
    "tb_new": g_new, "tb_connect": g_connect, "tb_disconnect": g_disconnect,
    "tb_up": g_up, "tb_down": g_down, "tb_refresh": g_refresh,
    "tb_delete": g_delete, "tb_rename": g_rename, "tb_mkdir": g_mkdir,
    "tb_copy": g_copy, "tb_paste": g_paste, "tb_chmod": g_chmod,
    "tb_edit": g_edit, "tb_sync": g_sync, "tb_filter": g_filter,
    "tb_exec": g_exec, "tb_settings": g_settings, "tb_about": g_about,
    "tb_parent": g_parent, "tb_search": g_search, "tb_hist": g_hist,
    "tb_compare": g_compare,
}

if __name__ == "__main__":
    for name, fn in GLYPHS.items():
        ico(scaled(fn), name + ".ico")
