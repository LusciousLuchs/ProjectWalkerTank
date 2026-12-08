#!/usr/bin/env python3
"""Makes Project Walker's icon (a placeholder until the owner has their own):
   assets/logo/walker.png  256x256 (the Linux menu entry)
   assets/logo/walker.ico  16..256 (the .exe, the installer, shortcuts)
A dark rounded plate with a four-legged walker in amber seen from the side: a wedge hull, a cockpit slit, a cannon,
and legs bent at the knee."""
import os
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
N = 1024
AMBER = (245, 184, 51)
DARK = (150, 100, 20)

def draw():
    img = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([24, 24, N - 25, N - 25], 200, fill=(28, 31, 38, 255), outline=(255, 255, 255, 30), width=8)
    # ground line
    d.rectangle([80, 830, N - 80, 846], fill=(255, 255, 255, 40))
    # legs: hip -> knee (up and out) -> foot, a far pair darker behind the near pair
    def leg(hx, hy, kx, ky, fx, fy, col, w):
        d.line([(hx, hy), (kx, ky), (fx, fy)], fill=col, width=w, joint='curve')
        d.ellipse([kx - w * 0.6, ky - w * 0.6, kx + w * 0.6, ky + w * 0.6], fill=col)
        d.polygon([(fx - w, fy + 10), (fx + w, fy + 10), (fx + w * 0.6, fy - w * 0.5), (fx - w * 0.6, fy - w * 0.5)], fill=col)
    leg(400, 470, 250, 300, 200, 820, DARK, 44)
    leg(640, 470, 790, 300, 840, 820, DARK, 44)
    # hull: a low wedge, nose to the right
    hull = [(250, 470), (330, 380), (700, 360), (820, 430), (790, 560), (300, 580)]
    d.polygon(hull, fill=AMBER)
    d.polygon([(300, 580), (790, 560), (770, 600), (330, 615)], fill=DARK)
    # turret, cockpit slit, cannon
    d.polygon([(400, 365), (440, 290), (640, 285), (680, 360)], fill=AMBER)
    d.polygon([(560, 310), (650, 308), (662, 335), (560, 338)], fill=(30, 34, 40, 255))
    d.rectangle([660, 300, 900, 330], fill=AMBER)
    d.rectangle([880, 292, 915, 338], fill=AMBER)
    leg(340, 520, 170, 340, 110, 820, AMBER, 52)
    leg(700, 520, 870, 340, 925, 820, AMBER, 52)
    return img

big = draw()
logo = os.path.join(ROOT, 'assets', 'logo')
os.makedirs(logo, exist_ok=True)
big.resize((256, 256), Image.LANCZOS).save(os.path.join(logo, 'walker.png'))
big.resize((256, 256), Image.LANCZOS).save(os.path.join(logo, 'walker.ico'), sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
print('wrote assets/logo/walker.png and walker.ico')
