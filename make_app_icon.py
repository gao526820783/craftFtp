"""Generate the craftFtp application icon: the stylized letters "ftp".

The icon is a rounded teal badge (the app's connected-state accent #037376)
with white "ftp" letterforms that are sheared and overlapped into one ligature,
so it reads as a wordmark rather than three separate glyphs.

Every size is drawn at its own resolution (no downscale from a master) so the
16/24/32px entries stay crisp in the title bar and taskbar; small sizes drop the
drop shadow and use a bolder, slightly wider wordmark. craftFtp.rc embeds the
result as resource 3000 (title bar / taskbar / Alt-Tab).
"""
import io
import struct
from PIL import Image, ImageDraw, ImageFont, ImageFilter

FONT = "C:/Windows/Fonts/arialbd.ttf"
SHEAR = 0.16                 # horizontal shear -> the slanted "变形" look
TOP = (30, 170, 162)         # gradient top
BOTTOM = (3, 115, 118)       # gradient bottom (#037376)
WHITE = (255, 255, 255, 255)
SIZES = [16, 24, 32, 48, 64, 128, 256]


def background(s):
    grad = Image.new("RGBA", (s, s))
    gd = ImageDraw.Draw(grad)
    for y in range(s):
        t = y / max(1, s - 1)
        gd.line([(0, y), (s, y)],
                fill=tuple(int(TOP[i] + (BOTTOM[i] - TOP[i]) * t) for i in range(3)) + (255,))
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, s - 1, s - 1], radius=max(2, int(s * 0.22)), fill=255)
    badge = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    badge.paste(grad, (0, 0), mask)
    if s >= 48:   # soft gloss; skipped on small sizes where it only adds noise
        hl = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        ImageDraw.Draw(hl).rounded_rectangle([4, 4, s - 5, int(s * 0.52)], radius=int(s * 0.20),
                                             fill=(255, 255, 255, 24))
        badge.alpha_composite(hl.filter(ImageFilter.GaussianBlur(max(1, s // 64))))
    return badge


def letters(s, scale=1.0, tracking=0.0):
    """White "ftp" wordmark, sheared and tightly tracked, drawn for size `s`."""
    big = s * 2
    layer = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    font = ImageFont.truetype(FONT, max(6, int(s * 0.92 * scale)))
    text = "ftp"
    widths = [d.textlength(ch, font=font) for ch in text]
    total = sum(widths) + tracking * s * (len(text) - 1)
    x = (big - total) / 2
    asc, desc = font.getmetrics()
    y = (big - (asc + desc)) / 2 - s * 0.02
    for ch, w in zip(text, widths):
        d.text((x, y), ch, font=font, fill=WHITE)
        x += w + tracking * s
    # Shear around the vertical centre (x' = x - SHEAR * (y - cy)).
    cy = big / 2
    layer = layer.transform((big, big), Image.AFFINE, (1, SHEAR, -SHEAR * cy, 0, 1, 0),
                            resample=Image.BICUBIC)
    return layer.resize((s, s), Image.LANCZOS)


def icon_at(s):
    badge = background(s)
    if s >= 48:
        glyphs = letters(s, 1.0, -0.045)
        shadow = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        shadow.paste((0, 40, 44, 150), (0, 0), glyphs.split()[3])
        badge.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(max(1, s // 85))), (0, max(1, s // 64)))
    else:
        # Small sizes: bolder, wider, no shadow -> the three letters stay distinct.
        glyphs = letters(s, 1.06, -0.02)
    badge.alpha_composite(glyphs)
    return badge


def write_ico(path, images):
    """Multi-size .ico with one PNG entry per image (Vista+ reads PNG entries)."""
    blobs = []
    for im in images:
        buf = io.BytesIO()
        im.save(buf, format="PNG")
        blobs.append(buf.getvalue())
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = len(header) + 16 * len(images)
    directory = b""
    for im, png in zip(images, blobs):
        directory += struct.pack("<BBBBHHII", im.width % 256, im.height % 256, 0, 0,
                                 1, 32, len(png), offset)
        offset += len(png)
    with open(path, "wb") as f:
        f.write(header + directory + b"".join(blobs))


if __name__ == "__main__":
    icons = [icon_at(s) for s in SIZES]
    write_ico("app.ico", icons)
    print("wrote app.ico:", ", ".join("%dx%d" % (s, s) for s in SIZES))
