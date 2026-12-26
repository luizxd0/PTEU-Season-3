"""Draws the shared panel frame, its buttons and the badge icons.

    python make_art.py            (needs numpy, scipy and pillow)

Everything is original vector work rendered at the exact size the HUD uses,
because the client creates its textures without mipmaps.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

OUT = Path(__file__).resolve().parent
S = 3  # Supersampling
SIDE, TOP, BOTTOM = 26, 62, 26  # Ornament overhang around a panel. Keep in step with HudPanel::Frame.

BRONZE = [(0, (24, 15, 11)), (.22, (82, 57, 41)), (.45, (150, 113, 82)), (.66, (205, 168, 126)),
          (.84, (240, 215, 174)), (1, (255, 249, 230))]
GOLD = [(0, (48, 24, 6)), (.3, (138, 84, 22)), (.55, (214, 152, 52)), (.8, (252, 216, 120)), (1, (255, 250, 220))]
STEEL = [(0, (22, 32, 46)), (.3, (84, 104, 126)), (.55, (156, 178, 196)), (.8, (222, 234, 242)), (1, (255, 255, 255))]
LEATHER = [(0, (30, 14, 8)), (.35, (96, 50, 26)), (.6, (156, 90, 48)), (.85, (212, 146, 88)), (1, (250, 210, 160))]
WING = [(0, (60, 78, 104)), (.35, (142, 168, 196)), (.65, (214, 228, 240)), (1, (255, 255, 255))]
RUBY = [(0, (44, 4, 8)), (.4, (150, 20, 28)), (.7, (226, 66, 60)), (1, (255, 214, 200))]
JADE = [(0, (4, 40, 34)), (.4, (24, 122, 98)), (.7, (92, 210, 168)), (1, (230, 255, 244))]
AZURE = [(0, (8, 24, 58)), (.4, (34, 92, 158)), (.7, (104, 172, 230)), (1, (232, 246, 255))]


def ramp(t, stops):
    t = np.clip(t, 0, 1)
    xs = [s[0] for s in stops]
    return np.stack([np.interp(t, xs, [s[1][c] for s in stops]) for c in range(3)], -1)


class Sheet:
    """A float RGBA canvas measured in final pixels."""

    def __init__(self, width, height, ox=0, oy=0):
        self.w, self.h, self.ox, self.oy = width, height, ox, oy
        self.rgb = np.zeros((height * S, width * S, 3))
        self.a = np.zeros((height * S, width * S))

    def mask(self):
        return Image.new("L", (self.w * S, self.h * S), 0)

    def at(self, x, y):
        return ((x + self.ox) * S, (y + self.oy) * S)

    def stroke(self, mask, points, widths, mirror=None):
        draw = ImageDraw.Draw(mask)
        for flip in (False, True) if mirror is not None else (False,):
            for (x, y), w in zip(points, widths):
                if flip:
                    x = 2 * mirror - x
                px, py = self.at(x, y)
                r = w * S / 2
                draw.ellipse((px - r, py - r, px + r, py + r), fill=255)

    def poly(self, mask, points, fill=255):
        ImageDraw.Draw(mask).polygon([self.at(*p) for p in points], fill=fill)

    def over(self, color, alpha):
        color = np.asarray(color, float)
        keep = self.a * (1 - alpha)
        total = keep + alpha
        safe = np.where(total > 0, total, 1)[..., None]
        self.rgb = (self.rgb * keep[..., None] + color * alpha[..., None]) / safe
        self.a = total

    def shadow(self, mask, dx=1.5, dy=2.5, blur=3, strength=.6):
        a = ndimage.gaussian_filter(np.asarray(mask, float) / 255, blur * S)
        self.over((0, 0, 0), ndimage.shift(a, (dy * S, dx * S), order=1) * strength)

    def outline(self, mask, width=1.0, color=(14, 8, 6), alpha=.95):
        a = np.asarray(mask) > 127
        d = ndimage.distance_transform_edt(~a)
        self.over(color, np.clip(width * S + .5 - d, 0, 1) * alpha)

    def metal(self, mask, stops, bevel=3.0, base=.42, gain=.62, edge=1.0, shadow=.5, soften=.35):
        """Emboss a mask: rounded height from the distance field, lit from the top left."""
        solid = np.asarray(mask) > 127
        if shadow:
            self.shadow(mask, strength=shadow)
        if edge:
            self.outline(mask, edge)
        d = np.minimum(ndimage.distance_transform_edt(solid), bevel * S) / (bevel * S)
        height = ndimage.gaussian_filter(np.sqrt(1 - (1 - d) ** 2), soften * S) * bevel * S
        gy, gx = np.gradient(height)
        norm = np.sqrt(gx * gx + gy * gy + 1)
        light = (-gx * -.52 + -gy * -.68 + .52) / norm
        spec = np.clip(light, 0, 1) ** 14 * .35
        tone = base + (light - .52) * gain + spec
        self.over(ramp(tone, stops), np.asarray(mask, float) / 255)

    def image(self):
        # Average premultiplied colour so dark halos never appear on edges.
        def down(v):
            return v.reshape(self.h, S, self.w, S, -1).mean((1, 3))
        a = down(self.a)
        rgb = down(self.rgb * self.a[..., None]) / np.where(a > 0, a, 1)
        return Image.fromarray(np.concatenate([np.clip(rgb, 0, 255), np.clip(a, 0, 1) * 255], -1)
                               .round().astype(np.uint8), "RGBA")


def bezier(p0, p1, p2, p3, n=160):
    t = np.linspace(0, 1, n)[:, None]
    p = [np.array(v, float) for v in (p0, p1, p2, p3)]
    return (1 - t) ** 3 * p[0] + 3 * (1 - t) ** 2 * t * p[1] + 3 * (1 - t) * t * t * p[2] + t ** 3 * p[3]


def spiral(cx, cy, r0, r1, start, turns, n=260):
    t = np.linspace(0, 1, n)
    r = r0 * (r1 / r0) ** t
    a = math.radians(start) + t * turns * 2 * math.pi
    return np.stack([cx + r * np.cos(a), cy + r * np.sin(a)], -1)


def taper(n, a, b, power=1.0):
    return a + (b - a) * np.linspace(0, 1, n) ** power


def noise(shape, sigma, seed):
    v = ndimage.gaussian_filter(np.random.default_rng(seed).standard_normal(shape), sigma)
    return v / v.std()


def scroll(sheet, mask, cx, cy, r, start, turns, width, mirror=None):
    pts = spiral(cx, cy, r, r * .16, start, turns)
    sheet.stroke(mask, pts, taper(len(pts), width, width * .55), mirror)
    sheet.stroke(mask, [pts[-1]], [width * 1.25], mirror)


def frame(width, height, band=44, split=None):
    """One panel: body, cloth header band, bronze border, plaque and crest."""
    s = Sheet(width + 2 * SIDE, height + TOP + BOTTOM, SIDE, TOP)
    ys, xs = np.mgrid[0:s.h * S, 0:s.w * S]
    x, y = xs / S - SIDE, ys / S - TOP
    mid = width / 2

    # Soft shadow of the whole panel.
    m = s.mask()
    s.poly(m, [(0, 0), (width, 0), (width, height), (0, height)])
    s.shadow(m, 3, 5, 6, .75)

    # Slate body, lighter near the top, with fine grain and darkened edges.
    body = np.asarray(m, float) / 255
    down = np.clip(y / height, 0, 1)
    edge = np.clip(np.minimum(np.minimum(x, width - x), np.minimum(y, height - y)) / 60, 0, 1)
    tone = (.82 + .18 * edge) * (1 + .018 * noise(x.shape, S * 1.2, 1) + .03 * noise(x.shape, S * 22, 2))
    color = np.stack([a + (b - a) * down for a, b in ((25, 13), (44, 25), (57, 35))], -1) * tone[..., None]
    s.over(color, body * .985)
    if split:
        # The details side is darker and warmer.
        side = np.clip(x - split, 0, 1) * body * np.clip((y - band) * 1, 0, 1)
        haze = 1 + .16 * noise(x.shape, S * 26, 5)
        warm = np.stack([22 * haze, 20 * haze, 21 * haze], -1) * tone[..., None]
        s.over(warm, side * .9)

    # Cloth band. The parchment starts behind the plaque and ends in a curve.
    inside = np.clip(np.minimum(np.minimum(x - 2, width - 2 - x), np.minimum(y - 2, band - y)) * S, 0, 1)
    away = np.abs(x - mid)
    folds = .5 + .5 * np.sin(away / 17 + np.sin(y / 9) * .7)
    lit = (.72 + .38 * np.clip(1 - y / band, 0, 1)) * (.88 + .16 * folds)
    weave = 1 + .05 * noise(x.shape, S * .5, 3)
    s.over(np.stack([24 + 0 * x, 66 + 0 * x, 104 + 0 * x], -1) * (lit * weave * 1.06)[..., None], inside)
    reach = 146 + 26 * np.sin((y - 4) / band * math.pi * .9) + (10 if split else -16)
    cream = np.clip((reach - away) * 1.2, 0, 1) * inside
    s.over(np.stack([176 + 0 * x, 160 + 0 * x, 122 + 0 * x], -1) * (lit * (1 + .04 * noise(x.shape, S * 3, 4)))[..., None], cream)
    s.over((0, 0, 0), inside * np.clip(1 - np.minimum(y - 2, band - y) / 9, 0, 1) * .42)
    trim = s.mask()
    for side in (-1, 1):
        yy = np.linspace(3, band - 1, 90)
        r = 146 + 26 * np.sin((yy - 4) / band * math.pi * .9) + (10 if split else -16)
        s.stroke(trim, np.stack([mid + side * r, yy], -1), [2.6] * 90)
        scroll(s, trim, mid + side * (r.max() + 13), band / 2 + 3, 9, 180 if side > 0 else 0, side * 1.35, 2.6)
        if split:
            pts = bezier((mid + side * (r.max() + 4), band / 2 + 4), (mid + side * (r.max() + 22), 4),
                         (mid + side * (r.max() + 40), 34), (mid + side * (r.max() + 62), 16))
            s.stroke(trim, pts, taper(len(pts), 3.2, .8))
    s.metal(trim, GOLD, 1.4, .48, .5, .7, .4)

    # Double rail: a wide outer strip and a thin inner bead.
    rail = s.mask()
    d = ImageDraw.Draw(rail)
    for grow, wide in ((4, 6), (-4.5, 1.6)):
        x0, y0 = s.at(-grow, -grow)
        x1, y1 = s.at(width + grow, height + grow)
        d.rounded_rectangle((x0, y0, x1, y1), radius=(5 if grow > 0 else 2) * S, outline=255, width=round(wide * S))
    a, b = s.at(4, band - .5), s.at(width - 4, band + 2.3)
    d.rectangle((*a, *b), fill=255)
    if split:
        a, b = s.at(split - 1, band), s.at(split + .8, height - 4)
        d.rectangle((*a, *b), fill=255)
    s.metal(rail, BRONZE, 2.2, .5, .66, 1, .55)

    # Corner volutes, side knots and the bottom flourish.
    orn = s.mask()
    for left in (True, False):
        def X(v):
            return v if left else width - v
        turn = 1 if left else -1
        def curl(cx, cy, r, start, turns, w):
            scroll(s, orn, X(cx), cy, r, start if left else 180 - start, turns * turn, w)
        def vine(p0, p1, p2, p3, w0, w1):
            pts = bezier(*[(X(px), py) for px, py in (p0, p1, p2, p3)])
            s.stroke(orn, pts, taper(len(pts), w0, w1))
        # Top corners sweep up over the band.
        curl(1, 7, 12, 60, 1.6, 4.6)
        vine((9, -5), (26, -18), (52, -14), (80, -4), 5.2, 1.2)
        vine((3, -4), (-6, -14), (6, -22), (20, -18), 4.0, 1.0)
        vine((-7, 14), (-14, 30), (-10, 52), (-2, 74), 4.6, 1.2)
        # Side knots.
        y0 = height * .5
        curl(-3, y0 - 13, 8, 70, 1.35, 3.4)
        curl(-3, y0 + 13, 8, -70, -1.35, 3.4)
        vine((-5, y0 - 20), (-8, y0 - 34), (-3, y0 - 44), (-2, y0 - 58), 3.6, .9)
        vine((-5, y0 + 20), (-8, y0 + 34), (-3, y0 + 44), (-2, y0 + 58), 3.6, .9)
        s.stroke(orn, [(X(-6), y0)], [8])
        # Bottom corners.
        curl(3, height - 7, 13, -60, -1.6, 4.8)
        vine((12, height + 4), (30, height + 16), (56, height + 12), (88, height + 3), 5.4, 1.2)
        vine((-8, height - 16), (-15, height - 34), (-10, height - 58), (-2, height - 84), 4.8, 1.2)
        # Middle of the bottom rail.
        dx = 1 if left else -1
        pts = bezier((mid + dx * 5, height + 3), (mid + dx * 22, height + 15), (mid + dx * 40, height + 9),
                     (mid + dx * 66, height + 3))
        s.stroke(orn, pts, taper(len(pts), 4.4, 1))
        scroll(s, orn, mid + dx * 13, height + 1, 7, 90, -dx * 1.3, 2.8)
    s.metal(orn, BRONZE, 2.2, .54, .7, 1.1, .6)

    # Title plaque with concave ends.
    half = 122 if width > 760 else 112
    # Tabs start right below the band, so that plaque ends inside it.
    top, base = (-7, band + 9) if split else (-15, band - 3)
    ends = (12, band - 10) if split else (4, band - 20)
    plaque = [(mid - half, ends[0])]
    plaque += [tuple(p) for p in bezier((mid - half, ends[0]), (mid - half + 12, ends[0] - 3), (mid - half + 13, ends[0] - 10), (mid - half + 14, top), 24)]
    plaque += [tuple(p) for p in bezier((mid - half + 14, top), (mid - 50, top - 7), (mid - 24, top - 8), (mid, top - 8), 24)]
    plaque += [(2 * mid - px, py) for px, py in reversed(plaque)]
    lower = [tuple(p) for p in bezier((mid + half, ends[1]), (mid + half - 12, ends[1] + 3), (mid + half - 13, ends[1] + 10), (mid + half - 14, base - 4), 24)]
    lower += [tuple(p) for p in bezier((mid + half - 14, base - 4), (mid + 50, base + 2), (mid + 24, base + 3), (mid, base + 3), 24)]
    plaque += lower + [(2 * mid - px, py) for px, py in reversed(lower)]
    m = s.mask()
    s.poly(m, plaque)
    s.shadow(m, 0, 3, 4, .85)
    solid = np.asarray(m, float) / 255
    glow = np.exp(-((x - mid) / (half * .72)) ** 2 - ((y - 18) / 24) ** 2)
    damask = np.sin(x / 7.5) * np.sin(y / 6.5)
    s.over(np.stack([34 + 58 * glow, 21 + 34 * glow, 12 + 10 * glow], -1) *
           (1 + .07 * np.sign(damask) * np.clip(np.abs(damask) * 3 - 1, 0, 1))[..., None], solid)
    rim = np.asarray(m) > 127
    dist = ndimage.distance_transform_edt(rim)
    out = ndimage.distance_transform_edt(~rim)
    ring = Image.fromarray((((dist < 1.4 * S) & rim) | ((out < 3.0 * S) & ~rim)).astype(np.uint8) * 255)
    s.metal(ring, BRONZE, 2.2, .54, .7, 1.1, .5)
    inner = Image.fromarray((((dist > 3.4 * S) & (dist < 4.4 * S))).astype(np.uint8) * 255)
    s.metal(inner, GOLD, .6, .42, .4, 0, 0)

    # Crest above the plaque and curls on both of its ends.
    crest = s.mask()
    y0 = top - 9
    for dx in (-1, 1):
        def vine2(p0, p1, p2, p3, w0, w1):
            pts = bezier(*[(mid + dx * px, y0 + py) for px, py in (p0, p1, p2, p3)])
            s.stroke(crest, pts, taper(len(pts), w0, w1))
        vine2((0, 0), (16, -2), (24, -14), (14, -20), 4.2, 1.6)
        scroll(s, crest, mid + dx * 12, y0 - 14, 6.2, -40 if dx > 0 else 220, -dx * 1.2, 2.4)
        vine2((3, -4), (10, -16), (9, -25), (3, -29), 3.4, 1.1)
        vine2((6, 1), (26, 3), (40, -6), (58, 1), 4.0, 1.0)
        scroll(s, crest, mid + dx * (half + 1), ends[0] + 2, 8 if split else 6.5, 180 if dx > 0 else 0, dx * 1.3, 3)
        scroll(s, crest, mid + dx * (half + 1), ends[1] - 2, 7 if split else 6, 180 if dx > 0 else 0, -dx * 1.3, 2.8)
        if split:
            pts = bezier((mid + dx * 4, base + 4), (mid + dx * 16, base + 12), (mid + dx * 30, base + 2), (mid + dx * 46, base + 3))
            s.stroke(crest, pts, taper(len(pts), 3.6, .9))
    s.stroke(crest, [(mid, y0 - 27)], [6])
    s.stroke(crest, bezier((mid, y0 - 28), (mid, y0 - 31), (mid, y0 - 34), (mid, y0 - 36)), taper(160, 3.4, .8))
    s.stroke(crest, [(mid, y0 - 12)], [13])
    if split:
        s.stroke(crest, [(mid, base + 5)], [7])
    s.metal(crest, BRONZE, 2.4, .56, .72, 1.1, .6)
    gem = s.mask()
    s.stroke(gem, [(mid, y0 - 12)], [7.5])
    s.metal(gem, AZURE, 3, .46, .8, .8, 0)
    return s.image()


def close(size=28):
    s = Sheet(size, size)
    m = s.mask()
    ImageDraw.Draw(m).rounded_rectangle((*s.at(1.5, 1.5), *s.at(size - 1.5, size - 1.5)), 3 * S, fill=255)
    s.metal(m, BRONZE, 2, .5, .6, .8, 0)
    m = s.mask()
    ImageDraw.Draw(m).rounded_rectangle((*s.at(4, 4), *s.at(size - 4, size - 4)), 1.5 * S, fill=255)
    s.metal(m, RUBY, 2.4, .4, .5, .8, 0)
    m = s.mask()
    c = size / 2
    for dx in (-1, 1):
        t = np.linspace(-1, 1, 60)
        s.stroke(m, np.stack([c + dx * t * 4.4, c + t * 4.4], -1), [2.8] * 60)
    s.metal(m, [(0, (190, 170, 160)), (.5, (255, 246, 236)), (1, (255, 255, 255))], 1, .7, .3, .9, 0)
    return s.image()


def button(width, height, stops):
    """A plate with a metal rim. The HUD stretches the middle column."""
    s = Sheet(width, height)
    m = s.mask()
    ImageDraw.Draw(m).rounded_rectangle((*s.at(1, 1), *s.at(width - 1, height - 1)), 3 * S, fill=255)
    s.metal(m, BRONZE, 1.8, .44, .6, .8, 0)
    m = s.mask()
    ImageDraw.Draw(m).rounded_rectangle((*s.at(3, 3), *s.at(width - 3, height - 3)), 2 * S, fill=255)
    s.outline(m, .8)
    y = np.linspace(0, 1, height * S)[:, None] * np.ones((1, width * S))
    s.over(ramp(1 - y, stops), np.asarray(m, float) / 255)
    s.over((255, 255, 255), np.asarray(m, float) / 255 * np.clip(1 - np.abs(y * height - 4) / 1.2, 0, 1) * .16)
    return s.image()


# --- Badge icons ------------------------------------------------------------

def rotate(points, angle, cx, cy):
    c, n = math.cos(math.radians(angle)), math.sin(math.radians(angle))
    return [(cx + (px * c - py * n), cy + (px * n + py * c)) for px, py in points]


def halo(s, cx, cy, r, color, strength):
    ys, xs = np.mgrid[0:s.h * S, 0:s.w * S]
    d = np.hypot(xs / S - cx, ys / S - cy) / r
    s.over(color, np.clip(1 - d, 0, 1) ** 1.4 * strength)


def hunt(size=36):
    """Crossed swords over a red glow."""
    s = Sheet(size, size)
    k = size / 36
    halo(s, 18 * k, 17 * k, 19 * k, (206, 62, 34), .7)
    for angle in (45, -45):
        def part(points):
            m = s.mask()
            s.poly(m, rotate([(px * k, py * k) for px, py in points], angle, 18 * k, 17.5 * k))
            return m
        blade = part([(-2.9, 8), (-2.9, -15), (0, -21), (2.9, -15), (2.9, 8)])
        s.shadow(blade, .8, 1.2, 1, .8)
        s.outline(blade, 1.1)
        s.over((226, 238, 246), np.asarray(blade, float) / 255)
        s.over((112, 138, 164), np.asarray(part([(0, 8), (0, -21), (2.9, -15), (2.9, 8)]), float) / 255)
        s.over((255, 255, 255), np.asarray(part([(-2.9, 8), (-2.9, -15), (-1.9, -17), (-1.9, 8)]), float) / 255)
        s.metal(part([(-1.7, 9), (1.7, 9), (1.7, 16), (-1.7, 16)]), LEATHER, 1.2, .5, .5, .9, 0)
        s.metal(part([(-6.6, 6.6), (-5.6, 9.8), (5.6, 9.8), (6.6, 6.6), (3, 7.8), (-3, 7.8)]), GOLD, 1.3, .62, .6, .9, .4)
        m = s.mask()
        s.stroke(m, rotate([(0, 17.4 * k)], angle, 18 * k, 17.5 * k), [4.8 * k])
        s.metal(m, GOLD, 1.8, .6, .7, .9, 0)
    return s.image()


def walk(size=36):
    """A winged boot with speed lines."""
    s = Sheet(size, size)
    k = size / 36
    halo(s, 19 * k, 18 * k, 19 * k, (236, 170, 60), .6)
    def curve(*segments):
        pts = []
        for seg in segments:
            pts += [(px * k, py * k) for px, py in (bezier(*seg, 30) if len(seg) == 4 else seg)]
        return pts
    lines = s.mask()
    for y0, x0, x1 in ((20, 1.5, 7.5), (24.6, 3, 9), (29.2, 1.5, 9)):
        pts = np.stack([np.linspace(x0, x1, 40) * k, np.full(40, y0 * k)], -1)
        s.stroke(lines, pts, taper(40, .5 * k, 2.1 * k))
    s.metal(lines, GOLD, .9, .72, .4, .7, 0)
    boot = s.mask()
    s.poly(boot, curve(((14, 7), (23.4, 7)), ((23.4, 7), (23, 13), (23.2, 17), (24.4, 20)),
                       ((24.4, 20), (28, 22), (33.6, 22.6), (34, 28.4)), ((34, 28.4), (34, 30), (11.6, 30)),
                       ((11.6, 30), (11.4, 24), (14.6, 18), (14, 7))))
    s.metal(boot, LEATHER, 4, .5, .8, 1.1, .7)
    sole = s.mask()
    s.poly(sole, curve(((11, 28.6), (34.6, 28.6), (34.2, 32), (22.6, 32), (21.6, 30.6), (18, 30.6), (17.6, 32.6), (11, 32.6))))
    s.metal(sole, [(0, (20, 12, 10)), (.5, (74, 48, 36)), (1, (190, 150, 116))], 1.4, .5, .6, 1, 0)
    cuff = s.mask()
    s.poly(cuff, curve(((12.8, 4.6), (24.8, 4.6), (24.4, 9.2), (13.4, 9.2))))
    s.metal(cuff, GOLD, 1.8, .6, .7, 1, .3)
    strap = s.mask()
    s.poly(strap, curve(((14, 18.6), (23.8, 17.4), (24.8, 20), (13.2, 21.4))))
    s.metal(strap, GOLD, 1.1, .56, .6, .8, .2)
    for i, (tipx, tipy, w) in enumerate(((1.4, 15.6, 4.2), (1.0, 10.4, 4.6), (2.4, 4.6, 5.0))):
        feather = s.mask()
        root = (18.4, 16.4 - i * 1.5)
        pts = bezier(root, (13, root[1] + 2.4 - i), (6.5, tipy + 4.4), (tipx, tipy), 90)
        t = np.linspace(0, 1, 90)
        s.stroke(feather, pts * k, np.maximum(w * k * np.sin(np.clip(t * .9 + .12, 0, 1) * math.pi) ** .6, .6 * k))
        s.metal(feather, WING, 1.8, .6, .6, .9, .4)
    return s.image()


def party(size=36):
    """Three hooded companions under a magnifying glass."""
    s = Sheet(size, size)
    k = size / 36
    halo(s, 17 * k, 17 * k, 19 * k, (48, 150, 190), .6)
    def person(cx, cy, r, stops):
        body = s.mask()
        top = cy + r * .75
        pts = [tuple(p) for p in bezier((cx - r * 1.75, top + r * 2.1), (cx - r * 1.8, top + r * .2), (cx - r * .8, top), (cx, top), 30)]
        pts += [(2 * cx - px, py) for px, py in reversed(pts)]
        s.poly(body, [(px * k, py * k) for px, py in pts])
        s.metal(body, stops, 3, .5, .7, 1.1, .5)
        head = s.mask()
        s.stroke(head, [(cx * k, cy * k)], [2 * r * k])
        s.metal(head, [(0, (74, 40, 26)), (.45, (206, 146, 104)), (.75, (248, 206, 164)), (1, (255, 244, 224))], 3, .55, .6, 1.1, .3)
        hair = s.mask()
        ImageDraw.Draw(hair).pieslice((*[v * k * S for v in (cx - r - .3, cy - r - .5)], *[v * k * S for v in (cx + r + .3, cy + r)]),
                                      176, 364, fill=255)
        s.metal(hair, stops, 2, .4, .6, .3, 0)
    person(8.4, 11.4, 4.0, JADE)
    person(26.4, 11.4, 4.0, AZURE)
    person(17.4, 13.6, 5.0, GOLD)
    cx, cy, r = 24 * k, 23 * k, 6.2 * k
    handle = s.mask()
    pts = np.stack([np.linspace(cx + r * .8, 32.4 * k, 60), np.linspace(cy + r * .8, 31.6 * k, 60)], -1)
    s.stroke(handle, pts, [4.2 * k] * 60)
    s.metal(handle, LEATHER, 1.8, .55, .7, 1.1, .5)
    ys, xs = np.mgrid[0:s.h * S, 0:s.w * S]
    d = np.hypot(xs / S - cx, ys / S - cy)
    glass = np.clip((r - d) * S, 0, 1)
    s.over(np.stack([116 + 90 * (1 - ys / S / size), 196 + 40 * (1 - ys / S / size), 226 + 0 * d], -1), glass * .62)
    s.over((255, 255, 255), np.clip((r * .34 - np.hypot(xs / S - cx + r * .36, ys / S - cy + r * .4)) * S, 0, 1) * .85)
    ring = Image.fromarray(((np.abs(d - r) < 1.25 * k) * 255).astype(np.uint8))
    s.metal(ring, GOLD, 1.3, .62, .7, .9, .6)
    return s.image()


def shop(size=36):
    """A treasure chest full of coins with a gem on its lock."""
    s = Sheet(size, size)
    k = size / 36
    halo(s, 18 * k, 14 * k, 19 * k, (240, 190, 70), .75)
    def shape(points, stops, bevel, base=.5, gain=.7, outline=1.1, shadow=.5, soften=.4):
        m = s.mask()
        s.poly(m, [(px * k, py * k) for px, py in points])
        s.metal(m, stops, bevel, base, gain, outline, shadow, soften)
    def arc(p0, p1, p2, p3):
        return [tuple(p) for p in bezier(p0, p1, p2, p3, 30)]
    # Open lid behind the coins.
    shape(arc((4.4, 15), (4.6, 1.2), (31.4, 1.2), (31.6, 15)), GOLD, 2)
    shape(arc((7, 15), (7.4, 4.2), (28.6, 4.2), (29, 15)), [(0, (20, 8, 6)), (.5, (74, 26, 20)), (1, (120, 52, 34))], 3, .4, .5, .6, 0)
    # Coins, back to front.
    for cx, cy, r in ((11, 14.6, 3.6), (25.4, 14.4, 3.6), (18.2, 11.4, 4.2), (14.4, 16, 3.8), (22, 16, 3.8)):
        coin = s.mask()
        s.stroke(coin, [(cx * k, cy * k)], [2 * r * k])
        s.metal(coin, GOLD, 1.3, .66, .6, .9, .3)
        face = s.mask()
        s.stroke(face, [(cx * k, cy * k)], [1.1 * r * k])
        s.metal(face, GOLD, .8, .8, .5, 0, 0)
    # Box with metal bands.
    shape([(3.6, 17.4), (32.4, 17.4), (31, 31.6), (5, 31.6)], LEATHER, 3)
    shape([(2.8, 16), (33.2, 16), (33, 19.6), (3, 19.6)], GOLD, 1.5, .56)
    for x0, x1 in ((6.6, 10), (26, 29.4)):
        shape([(x0, 19), (x1, 19), (x1 - .2, 31.8), (x0 + .2, 31.8)], GOLD, 1.2, .56, .6, .8, 0)
    shape([(4.6, 29.6), (31.4, 29.6), (31.1, 32.6), (4.9, 32.6)], GOLD, 1.3, .52, .6, .9, .3)
    # Lock.
    lock = s.mask()
    s.stroke(lock, [(18 * k, 22 * k)], [9.6 * k])
    s.metal(lock, GOLD, 1.8, .6, .7, 1, .5)
    gem = s.mask()
    s.stroke(gem, [(18 * k, 22 * k)], [5.6 * k])
    s.metal(gem, RUBY, 2.2, .52, .8, .8, 0)
    return s.image()


def dex(size=36):
    """A bestiary: a red tome with gold fittings, a blue lens and a jade ribbon."""
    s = Sheet(size, size)
    k = size / 36
    halo(s, 18 * k, 17 * k, 19 * k, (226, 74, 58), .7)
    def shape(points, stops, bevel, base=.5, gain=.7, outline=1.1, shadow=.5, soften=.4):
        m = s.mask()
        s.poly(m, [(px * k, py * k) for px, py in rotate([(px - 18, py - 18) for px, py in points], 7, 18, 18)])
        s.metal(m, stops, bevel, base, gain, outline, shadow, soften)
    # Back cover, the page block and the ribbon hanging out of it.
    shape([(6.6, 5), (30.6, 5), (30.6, 33), (6.6, 33)], RUBY, 1.6, .3, .5)
    shape([(20.4, 29), (24.6, 29), (24.6, 35.8), (22.5, 33.8), (20.4, 35.8)], JADE, 1.2, .6, .6, .8, .4)
    paper = [(0, (120, 92, 58)), (.5, (226, 206, 164)), (1, (255, 248, 226))]
    shape([(8, 27), (29.4, 27), (29.4, 31.6), (8, 31.6)], paper, 1.2, .62, .5, .7, 0)
    for y in (28.9, 30.3):
        shape([(8.6, y), (29.2, y), (29.2, y + .5), (8.6, y + .5)], LEATHER, .5, .5, .2, 0, 0)
    # Front cover with a rounded spine.
    shape([(5.6, 2.4), (30.2, 2.4), (30.2, 28.6), (5.6, 28.6)], RUBY, 3, .47, .6)
    shape([(5, 2.2), (9.6, 2.2), (9.6, 28.8), (5, 28.8)], RUBY, 2.4, .36, .7, .9, 0)
    for y in (6, 22.4):
        shape([(4.6, y), (10, y), (10, y + 2.6), (4.6, y + 2.6)], GOLD, 1.1, .6, .6, .8, 0)
    # Corner fittings.
    shape([(24.4, 1.8), (30.8, 1.8), (30.8, 8.2)], GOLD, 1.4, .6, .6, .8, 0)
    shape([(24.4, 29.2), (30.8, 29.2), (30.8, 22.8)], GOLD, 1.4, .6, .6, .8, 0)
    # The lens.
    (cx, cy), = rotate([(1.6, -2.6)], 7, 18, 18)
    ring = s.mask()
    s.stroke(ring, [(cx * k, cy * k)], [14.6 * k])
    s.metal(ring, GOLD, 1.9, .6, .7, 1, .5)
    glass = s.mask()
    s.stroke(glass, [(cx * k, cy * k)], [10 * k])
    s.metal(glass, AZURE, 4.2, .5, .8, .9, 0)
    ys, xs = np.mgrid[0:s.h * S, 0:s.w * S]
    s.over((255, 255, 255), np.clip((1.5 * k - np.hypot(xs / S - (cx - 1.8) * k, ys / S - (cy - 1.9) * k)) * S, 0, 1) * .9)
    return s.image()


def market(size=36):
    """A market stall: a striped awning over a counter with goods."""
    s = Sheet(size, size)
    k = size / 36
    halo(s, 18 * k, 16 * k, 19 * k, (110, 190, 120), .7)
    def shape(points, stops, bevel, base=.5, gain=.7, outline=1.1, shadow=.5, soften=.4):
        m = s.mask()
        s.poly(m, [(px * k, py * k) for px, py in points])
        s.metal(m, stops, bevel, base, gain, outline, shadow, soften)
    def ball(x, y, d, stops, base=.55):
        m = s.mask()
        s.stroke(m, [(x * k, y * k)], [d * k])
        s.metal(m, stops, d * k * .4, base, .7, .8, .3)
    # The dark inside and two posts.
    shape([(5.6, 12), (30.4, 12), (30.4, 26), (5.6, 26)], [(0, (10, 8, 10)), (1, (58, 40, 30))], 2, .35, .4, .6)
    for x in (5, 28.4):
        shape([(x, 12), (x + 2.8, 12), (x + 2.8, 33), (x, 33)], LEATHER, 1.2, .5)
    # Goods on the counter.
    ball(11.6, 22.4, 5.4, RUBY)
    ball(17.8, 21.4, 6.4, AZURE)
    ball(24.4, 22.4, 5.4, GOLD, .62)
    shape([(3.4, 24.6), (32.6, 24.6), (31.6, 32.8), (4.4, 32.8)], LEATHER, 2.2, .5)
    shape([(2.8, 23.8), (33.2, 23.8), (33.2, 26.6), (2.8, 26.6)], GOLD, 1.2, .56, .6, .9, .3)
    # Awning: five stripes that end in round flaps.
    cream = [(0, (120, 96, 66)), (.5, (232, 214, 176)), (1, (255, 250, 232))]
    for i in range(5):
        top0, top1 = 7.4 + i * 4.24, 7.4 + (i + 1) * 4.24
        low0, low1 = 2.6 + i * 6.16, 2.6 + (i + 1) * 6.16
        flap = [tuple(p) for p in bezier((low1, 13.4), (low1, 18.4), (low0, 18.4), (low0, 13.4), 14)]
        shape([(top0, 3.4), (top1, 3.4)] + flap, cream if i % 2 else JADE, 1.5, .56, .6, .8, .3)
    shape([(6.6, 2), (29.4, 2), (29.4, 4.6), (6.6, 4.6)], GOLD, 1.1, .58, .6, .9, .2)
    return s.image()


# --- Market -----------------------------------------------------------------

def slot(width=64, height=86):
    """A place for an item, with small knots in the middle of each side."""
    s = Sheet(width, height)
    m = s.mask()
    ImageDraw.Draw(m).rectangle((*s.at(4, 4), *s.at(width - 4, height - 4)), fill=255)
    ys = np.mgrid[0:s.h * S, 0:s.w * S][0] / (s.h * S)
    s.over(np.stack([20 - 6 * ys, 25 - 6 * ys, 28 - 6 * ys], -1), np.asarray(m, float) / 255 * .96)
    rail = s.mask()
    ImageDraw.Draw(rail).rectangle((*s.at(3, 3), *s.at(width - 3, height - 3)), outline=255, width=round(1.6 * S))
    for x, y, dx, dy in ((width / 2, 3, 1, 0), (width / 2, height - 3, 1, 0), (3, height / 2, 0, 1), (width - 3, height / 2, 0, 1)):
        s.stroke(rail, [(x, y)], [4])
        for side in (-1, 1):
            s.stroke(rail, [(x + side * dx * 5, y + side * dy * 5)], [2.8])
    dim = [(int(r * .72), int(g * .72), int(b * .72)) for _, (r, g, b) in BRONZE]
    s.metal(rail, [(at, c) for (at, _), c in zip(BRONZE, dim)], 1, .5, .5, .7, .3)
    return s.image()


def gold(size=14):
    """A small heap of gold bars, for prices."""
    s = Sheet(size, size)
    for points in ([(4.6, 3.4), (10.6, 3.4), (12, 7.6), (3.2, 7.6)], [(1.6, 7), (6.6, 7), (7.6, 11.6), (.8, 11.6)],
                   [(7.8, 7), (12.4, 7), (13.4, 11.6), (7, 11.6)]):
        m = s.mask()
        s.poly(m, points)
        s.metal(m, GOLD, 1.2, .62, .7, .7, .2)
    return s.image()


def credit(size=14):
    """The coin of the Premium Shop, for prices."""
    s = Sheet(size, size)
    amber = [(0, (60, 20, 4)), (.35, (176, 78, 14)), (.6, (244, 146, 38)), (.85, (255, 206, 112)), (1, (255, 246, 214))]
    m = s.mask()
    s.stroke(m, [(size / 2, size / 2)], [size - 2])
    s.metal(m, amber, 1.8, .56, .7, .8, .2)
    letter = s.mask()
    a = np.radians(np.linspace(48, 312, 60))
    s.stroke(letter, np.stack([size / 2 + 2.6 * np.cos(a), size / 2 + 2.6 * np.sin(a)], -1), [1.7] * 60)
    s.metal(letter, [(0, (70, 24, 6)), (1, (120, 44, 8))], .6, .4, .3, 0, 0)
    return s.image()


def pin(width=30, height=38):
    """Marks a stall on the map and above its sign. The tip is the place."""
    s = Sheet(width, height)
    c = width / 2
    drop = s.mask()
    s.stroke(drop, [(c, 14)], [24])
    s.poly(drop, [(c - 9.4, 21.4), (c + 9.4, 21.4), (c, 35)])
    s.metal(drop, GOLD, 2.4, .55, .7, 1.1, .5)
    face = s.mask()
    s.stroke(face, [(c, 14)], [18])
    s.metal(face, [(0, (30, 14, 8)), (1, (92, 52, 28))], 2, .4, .4, .8, 0)
    # The same awning as on the badge, only three stripes.
    for i in range(3):
        x0, x1 = c - 6.6 + i * 4.4, c - 6.6 + (i + 1) * 4.4
        flap = [tuple(p) for p in bezier((x1, 14), (x1, 18), (x0, 18), (x0, 14), 10)]
        m = s.mask()
        s.poly(m, [(x0 + .8 * (1 - i), 8.6), (x1 + .8 * (1 - i) - .2, 8.6)] + flap)
        s.metal(m, RUBY if i % 2 == 0 else [(0, (120, 96, 66)), (1, (255, 250, 232))], 1, .6, .5, .6, 0)
    return s.image()


def main():
    jobs = {
        "panel_720": lambda: frame(720, 492),
        "panel_820": lambda: frame(820, 520, split=516),
        "close": close,
        "button": lambda: button(48, 32, [(0, (24, 42, 56)), (1, (52, 80, 100))]),
        "button_brown": lambda: button(48, 32, [(0, (52, 28, 16)), (1, (122, 76, 46))]),
        "button_green": lambda: button(48, 32, [(0, (20, 62, 30)), (1, (72, 138, 66))]),
        "button_red": lambda: button(48, 32, [(0, (74, 14, 14)), (1, (168, 52, 44))]),
        # The divider lies under the left rail, so the whole body has the dark tone.
        "panel_market": lambda: frame(820, 520, split=4),
        "slot": slot, "gold": gold, "credit": credit, "pin": pin,
        "hunt": hunt, "walk": walk, "party": party, "shop": shop, "dex": dex, "market": market,
    }
    for name in sys.argv[1:] or jobs:
        jobs[name]().save(OUT / f"{name}.png", optimize=True)
        print(name)


if __name__ == "__main__":
    main()
