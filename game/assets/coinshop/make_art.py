"""Draws the Premium Store tabs, hour buttons and buff pack icon from art the client already has.

    python make_art.py            (needs pillow and an installed client in ../../../Client)

Plates and icons come from the existing shop, so the new tabs match the old ones.
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

OUT = Path(__file__).resolve().parent
CLIENT = Path(sys.argv[1]) if len(sys.argv) > 1 else OUT.parents[2] / "Client"
SHOP = CLIENT / "game/images/coinshop"
ITEMS = CLIENT / "image/Sinimage/Items"
TIMERS = CLIENT / "game/images/items/premium"
FONT = "C:/Windows/Fonts/constan.ttf"
DIGITS = "C:/Windows/Fonts/palab.ttf"  # Constantia has old style digits
S = 4  # Supersampling

GOLD, GREY = ((252, 222, 108), (214, 168, 48)), ((200, 196, 190), (150, 146, 142))

TABS = {  # name: (label, icon, plate)
    "powerups": ("POWER UPS", ITEMS / "Premium/itbi113.bmp", "premium"),
    "utility": ("UTILITY", ITEMS / "Premium/itbi108.bmp", "premium"),
    "respecs": ("RESPEC", ITEMS / "Premium/itbi103.bmp", "premium"),
    "costumes": ("COSTUMES", None, "premium"),
    "hair": ("HAIR", ITEMS / "Premium/itbi116.bmp", "premium"),
    "hats": ("HATS", TIMERS / "SoccerHat.png", "premium"),
}
CATEGORIES = {"men": "MEN", "women": "WOMEN", "unisex": "UNISEX"}
PACK = (("EXP", "ThirdEye", "AutoPlay", "TopPvp"), "BUFFS", (176, 124, 60))
HOURS = (12, 24, 48)


def load(path):
    image = Image.open(path)
    if path.suffix.lower() == ".bmp":  # Black is the color key
        image = image.convert("RGB")
        r, g, b = image.split()
        key = Image.eval(Image.merge("RGB", (r, g, b)).convert("L"), lambda v: 255 if v > 6 else 0)
        image.putalpha(key)
    return image.convert("RGBA")


def grey(image):
    out = ImageOps.grayscale(image.convert("RGB")).point(lambda v: int(v * .85)).convert("RGBA")
    out.putalpha(image.getchannel("A"))
    return out


def label(text, size, colors, spacing=0.0, face=FONT):
    """Serif capitals with a vertical gradient and a dark outline, trimmed to the ink plus 2 px."""
    font = ImageFont.truetype(face, size * S)
    width = int(sum(font.getlength(c) + spacing * S for c in text)) + 8 * S
    mask = Image.new("L", (width, size * S * 2), 0)
    draw, x = ImageDraw.Draw(mask), 4 * S
    for c in text:
        draw.text((x, size * S // 2), c, font=font, fill=255, stroke_width=1, stroke_fill=255)
        x += font.getlength(c) + spacing * S
    left, top, right, bottom = mask.getbbox()
    mask = mask.crop((left - 2 * S, top - 2 * S, right + 2 * S, bottom + 2 * S))
    w, h = (mask.width + S - 1) // S, (mask.height + S - 1) // S
    mask = ImageOps.pad(mask, (w * S, h * S), centering=(0, 0)).resize((w, h), Image.LANCZOS)
    ink = Image.new("RGBA", (w, h))
    for y in range(h):
        t = min(max((y - 2) / max(h - 5, 1), 0), 1)
        ImageDraw.Draw(ink).line((0, y, w, y), fill=tuple(round(a + (b - a) * t) for a, b in zip(*colors)) + (255,))
    ink.putalpha(mask)
    shadow = Image.new("RGBA", (w, h), (0, 0, 0, 255))
    shadow.putalpha(mask.filter(ImageFilter.GaussianBlur(1)).point(lambda v: min(255, int(v * 1.6))))
    shadow.alpha_composite(ink)
    return shadow


def plate(name, selected):
    """An existing tab with its icon and text removed: only the end columns differ from the rest."""
    source = Image.open(SHOP / f"tabs/{name}{'_' if selected else ''}.png").convert("RGBA")
    out = source.copy()
    column = source.crop((source.width - 6, 0, source.width - 5, source.height))
    for x in range(4, source.width - 6):
        out.paste(column, (x, 0))
    return out.resize((159, 29)) if out.size != (159, 29) else out


def tab(text, icon, base, selected):
    out = plate(base, selected)
    if icon is None:  # The armor of the old FUN tab
        art = Image.open(SHOP / "tabs/fun_.png").convert("RGBA").crop((10, 2, 36, 27))
        back = plate("fun", True).crop((10, 2, 36, 27))
        keep = [max(abs(a - b) for a, b in zip(p[:3], q[:3])) for p, q in zip(art.get_flattened_data(), back.get_flattened_data())]
        mask = Image.new("L", art.size)
        mask.putdata([255 if v > 40 else 0 for v in keep])
        art.putalpha(mask)
    else:
        art = load(icon)
        art = art.crop(art.getbbox())
        if max(art.size) > 22:
            art.thumbnail((22, 22), Image.LANCZOS)
    art = art if selected else grey(art)
    out.alpha_composite(art, (20 - art.width // 2, 14 - art.height // 2))
    ink = label(text, 14, GOLD if selected else GREY, .3)
    out.alpha_composite(ink, (36 + (118 - ink.width) // 2, (29 - ink.height) // 2))
    return out


def category(text, selected):
    out = Image.new("RGBA", (74, 14))
    ink = label(text, 11, GOLD if selected else GREY)
    out.alpha_composite(ink, ((74 - ink.width) // 2, max(0, (14 - ink.height) // 2)))
    return out


def pack(icons, banner, frame):
    out = Image.new("RGBA", (76, 80))
    draw = ImageDraw.Draw(out)
    draw.rounded_rectangle((0, 0, 75, 79), 5, fill=(16, 14, 18, 235), outline=(10, 8, 8, 255))
    draw.rounded_rectangle((1, 1, 74, 78), 4, outline=frame + (255,))
    for i, name in enumerate(icons):
        art = Image.open(TIMERS / f"{name}.png").convert("RGBA")
        art = art.crop(art.getbbox())
        out.alpha_composite(art, (21 - art.width // 2 + 34 * (i % 2), 19 - art.height // 2 + 31 * (i // 2)))
    draw.rectangle((2, 65, 73, 77), fill=tuple(v // 3 for v in frame) + (255,))
    ink = label(banner, 10, GOLD, face=DIGITS)
    out.alpha_composite(ink, ((76 - ink.width) // 2, 71 - ink.height // 2))
    return out


def hours(value, selected):
    """Same size and dark plate as the quantity counter beside it."""
    out = Image.new("RGBA", (42, 26))
    draw = ImageDraw.Draw(out)
    draw.rectangle((0, 0, 41, 25), fill=(74, 60, 34, 255) if selected else (24, 22, 21, 255), outline=(10, 9, 8, 255))
    draw.rectangle((1, 1, 40, 24), outline=(206, 164, 82, 255) if selected else (66, 60, 54, 255))
    ink = label(f"{value}H", 13, GOLD if selected else GREY, face=DIGITS)
    out.alpha_composite(ink, ((42 - ink.width) // 2, (26 - ink.height) // 2))
    return out


for folder in ("tabs", "categories"):
    (OUT / folder).mkdir(exist_ok=True)
for name, (text, icon, base) in TABS.items():
    for selected in (False, True):
        tab(text, icon, base, selected).save(OUT / f"tabs/{name}{'_' if selected else ''}.png")
for name, text in CATEGORIES.items():
    for selected in (False, True):
        category(text, selected).save(OUT / f"categories/{name}{'_' if selected else ''}.png")
pack(*PACK).save(OUT / "pack_buffs.png")
for value in HOURS:
    for selected in (False, True):
        hours(value, selected).save(OUT / f"hours{value}{'_' if selected else ''}.png")

# The client has no bag icon for the female Gaia Armor, so it uses the one of the male version.
Image.open(ITEMS / "Defense/itda149.bmp").save(OUT / "itda150.bmp")
