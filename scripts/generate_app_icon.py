#!/usr/bin/env python3
"""
Generate the official HPL2 Toolhub studio application icon:
  - assets/icons/hpl2_toolhub_icon.png  (256x256 RGBA PNG for Linux .desktop, docs & UI)
  - assets/icons/hpl2_toolhub_64.png    (64x64 RGBA PNG for fast SDL2 window/taskbar icon)
  - assets/icons/hpl2_toolhub.ico       (Multi-resolution 16..256 Windows .ico for .exe & shortcuts)
"""

import math
import os
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "icons")
S = 1024  # 4x supersampled master canvas


def lerp(a, b, t):
    return a + (b - a) * t


def clamp(v, lo, hi):
    return lo if v < lo else (hi if v > hi else v)


def lerp_col(c1, c2, t):
    return tuple(int(clamp(lerp(a, b, t), 0, 255)) for a, b in zip(c1, c2))


def make_squircle_mask(size, margin, radius):
    mask = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle([margin, margin, size - margin, size - margin], radius=radius, fill=255)
    return mask


def render_icon():
    os.makedirs(OUT_DIR, exist_ok=True)
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

    margin = 44
    radius = 216
    tile_mask = make_squircle_mask(S, margin, radius)

    # 1. Soft outer drop shadow
    shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    sd.rounded_rectangle([margin, margin + 18, S - margin, S - margin + 18], radius=radius, fill=(0, 0, 0, 145))
    shadow = shadow.filter(ImageFilter.GaussianBlur(24))
    img.alpha_composite(shadow)

    # 2. Rich obsidian-midnight gradient tile background with warm lantern ambiance + cool studio top-left sheen
    bg = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    px = bg.load()
    cx_f, cy_f = S * 0.50, S * 0.52
    for y in range(S):
        ty = y / float(S - 1)
        # Vertical obsidian slate base
        base = lerp_col((22, 29, 46), (11, 14, 24), ty)
        for x in range(S):
            dx = (x - cx_f) / (S * 0.48)
            dy = (y - cy_f) / (S * 0.48)
            r2 = dx * dx + dy * dy
            # Warm golden-amber center glow
            warm = math.exp(-r2 * 2.15)
            # Subtle cool studio-blue glow from top-right & bottom-left corners
            bx = (x - S * 0.22) / (S * 0.55)
            by = (y - S * 0.18) / (S * 0.55)
            cool = math.exp(-(bx * bx + by * by) * 2.2) * 0.36
            # Subtle edge vignette
            vig = clamp(1.0 - r2 * 0.22, 0.58, 1.0)

            r = int(clamp((base[0] * vig) + warm * 78 + cool * 34, 0, 255))
            g = int(clamp((base[1] * vig) + warm * 46 + cool * 82, 0, 255))
            b = int(clamp((base[2] * vig) + warm * 12 + cool * 160, 0, 255))
            px[x, y] = (r, g, b, 255)

    # Subtle blueprint grid lines inside tile
    grid = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grid)
    step = 64
    for i in range(margin, S - margin, step):
        gd.line([(i, margin), (i, S - margin)], fill=(120, 175, 255, 14), width=2)
        gd.line([(margin, i), (S - margin, i)], fill=(120, 175, 255, 14), width=2)
    bg.alpha_composite(grid)

    # Clip tile background to squircle
    tile_layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    tile_layer.paste(bg, (0, 0), tile_mask)
    img.alpha_composite(tile_layer)

    # 3. Crisp metallic bezel border & top specular sheen
    bezel = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd = ImageDraw.Draw(bezel)
    bd.rounded_rectangle([margin, margin, S - margin, S - margin], radius=radius, outline=(74, 110, 175, 175), width=10)
    bd.rounded_rectangle([margin + 10, margin + 10, S - margin - 10, S - margin - 10], radius=radius - 10, outline=(255, 255, 255, 28), width=4)
    img.alpha_composite(bezel)

    # 4. Isometric 3D Studio Wireframe Cube (Level / Model / Node Studio emblem)
    cx, cy = S * 0.50, S * 0.515
    R = 348.0
    # Isometric hexagon vertices (top, top-right, bot-right, bot, bot-left, top-left)
    pts = []
    for k in range(6):
        ang = math.radians(-90 + k * 60)
        pts.append((cx + R * math.cos(ang), cy + R * math.sin(ang)))
    top, tr, br, bot, bl, tl = pts
    center = (cx, cy)

    # Translucent dark-glass facets for 3D cube depth
    facets = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    fd = ImageDraw.Draw(facets)
    # Top face (cool sky sheen)
    fd.polygon([top, tr, center, tl], fill=(56, 130, 246, 36))
    # Left face (deep slate)
    fd.polygon([tl, center, bot, bl], fill=(15, 23, 42, 72))
    # Right face (mid studio blue)
    fd.polygon([tr, br, bot, center], fill=(30, 64, 138, 52))
    img.alpha_composite(facets)

    # Soft cyan-blue outer glow behind cube wireframe
    wire_glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    wgd = ImageDraw.Draw(wire_glow)
    outer_edges = [(top, tr), (tr, br), (br, bot), (bot, bl), (bl, tl), (tl, top)]
    inner_back_edges = [(top, center), (bl, center), (br, center)]
    for a, b in outer_edges:
        wgd.line([a, b], fill=(56, 189, 248, 165), width=26, joint="curve")
    wire_glow = wire_glow.filter(ImageFilter.GaussianBlur(18))
    img.alpha_composite(wire_glow)

    # Back cube wireframe edges (subtle dashed/dim lines behind lantern)
    wire_back = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    wbd = ImageDraw.Draw(wire_back)
    for a, b in inner_back_edges:
        wbd.line([a, b], fill=(96, 165, 250, 95), width=8)
    img.alpha_composite(wire_back)

    # 5. Radiant Amnesia Oil Lantern centered inside the 3D Studio Cube!
    # Wide warm volumetric light bloom
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gld = ImageDraw.Draw(glow)
    gld.ellipse([cx - 240, cy - 220, cx + 240, cy + 220], fill=(245, 158, 11, 135))
    gld.ellipse([cx - 145, cy - 135, cx + 145, cy + 135], fill=(253, 224, 71, 195))
    glow = glow.filter(ImageFilter.GaussianBlur(58))
    img.alpha_composite(glow)

    lantern = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ld = ImageDraw.Draw(lantern)

    # Brass bail handle arch at top (connects cleanly into the chimney cap shoulders)
    ld.arc([cx - 66, cy - 238, cx + 66, cy - 110], start=185, end=355, fill=(217, 173, 98, 255), width=15)
    # Top hanging ring
    ld.ellipse([cx - 21, cy - 266, cx + 21, cy - 224], outline=(245, 206, 132, 255), width=11)

    # Lantern top chimney dome & cap (warm aged brass)
    ld.polygon([
        (cx - 48, cy - 176), (cx + 48, cy - 176),
        (cx + 70, cy - 138), (cx - 70, cy - 138)
    ], fill=(180, 132, 62, 255), outline=(245, 206, 132, 255))
    ld.rounded_rectangle([cx - 98, cy - 142, cx + 98, cy - 114], radius=14, fill=(148, 104, 46, 255), outline=(245, 206, 132, 255), width=5)

    # Lantern glowing glass chamber (tapered amber glass)
    glass_poly = [
        (cx - 78, cy - 114), (cx + 78, cy - 114),
        (cx + 96, cy + 16), (cx + 74, cy + 104),
        (cx - 74, cy + 104), (cx - 96, cy + 16),
    ]
    ld.polygon(glass_poly, fill=(245, 158, 11, 220))
    # Bright inner radiant core of glass
    inner_glass = [
        (cx - 60, cy - 96), (cx + 60, cy - 96),
        (cx + 74, cy + 12), (cx + 56, cy + 88),
        (cx - 56, cy + 88), (cx - 74, cy + 12),
    ]
    ld.polygon(inner_glass, fill=(253, 210, 72, 235))

    # Crisp stylized teardrop flame right in the center
    flame_outer = [
        (cx, cy - 78),
        (cx + 38, cy - 18),
        (cx + 42, cy + 32),
        (cx + 22, cy + 68),
        (cx, cy + 78),
        (cx - 22, cy + 68),
        (cx - 42, cy + 32),
        (cx - 38, cy - 18),
    ]
    ld.polygon(flame_outer, fill=(255, 244, 180, 255))
    flame_core = [
        (cx, cy - 42),
        (cx + 20, cy + 8),
        (cx + 16, cy + 48),
        (cx, cy + 60),
        (cx - 16, cy + 48),
        (cx - 20, cy + 8),
    ]
    ld.polygon(flame_core, fill=(255, 255, 250, 255))

    # Subtle curved glass highlight streak on left
    ld.line([(cx - 64, cy - 84), (cx - 76, cy + 10), (cx - 58, cy + 72)], fill=(255, 252, 230, 145), width=8, joint="curve")

    # Protective dark-bronze lantern cage ribs (left, right, center-subtle)
    cage_col = (72, 50, 28, 255)
    cage_hi = (224, 178, 102, 255)
    for sign in (-1, 1):
        rib = [(cx + sign * 80, cy - 114), (cx + sign * 98, cy + 16), (cx + sign * 76, cy + 106)]
        ld.line(rib, fill=cage_col, width=14, joint="curve")
        ld.line(rib, fill=cage_hi, width=4, joint="curve")

    # Horizontal guard band across glass
    ld.line([(cx - 94, cy + 16), (cx + 94, cy + 16)], fill=(96, 68, 36, 210), width=9)

    # Lantern oil reservoir base (tiered brass)
    ld.rounded_rectangle([cx - 94, cy + 102, cx + 94, cy + 130], radius=12, fill=(148, 104, 46, 255), outline=(245, 206, 132, 255), width=5)
    ld.polygon([
        (cx - 86, cy + 130), (cx + 86, cy + 130),
        (cx + 108, cy + 178), (cx - 108, cy + 178)
    ], fill=(116, 80, 34, 255), outline=(232, 188, 110, 255))
    ld.rounded_rectangle([cx - 118, cy + 174, cx + 118, cy + 202], radius=12, fill=(92, 62, 26, 255), outline=(245, 206, 132, 255), width=5)

    img.alpha_composite(lantern)

    # 6. Crisp Foreground Isometric Cube Frame + Glowing Vertex Nodes
    wire_fg = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    wfd = ImageDraw.Draw(wire_fg)

    # Outer hexagon edges (bold studio cyan-blue)
    for a, b in outer_edges:
        wfd.line([a, b], fill=(56, 189, 248, 255), width=16)
        wfd.line([a, b], fill=(186, 230, 253, 215), width=5)

    # Subtle front Y-edges near corners (fading smoothly toward center so lantern stays crystal clear)
    def draw_corner_stub(p_outer, p_inner, frac=0.30):
        p_mid = (lerp(p_outer[0], p_inner[0], frac), lerp(p_outer[1], p_inner[1], frac))
        wfd.line([p_outer, p_mid], fill=(56, 189, 248, 215), width=12)
        wfd.line([p_outer, p_mid], fill=(224, 242, 254, 185), width=4)

    draw_corner_stub(tl, center, 0.27)
    draw_corner_stub(tr, center, 0.27)
    draw_corner_stub(bot, center, 0.22)

    # Crisp glowing studio vertex nodes on all 6 cube corners (nod to Visual Node & Vertex Snapping!)
    for vx, vy in pts:
        r_out = 21
        r_in = 10
        wfd.ellipse([vx - r_out, vy - r_out, vx + r_out, vy + r_out], fill=(15, 23, 42, 255), outline=(125, 211, 252, 255), width=7)
        wfd.ellipse([vx - r_in, vy - r_in, vx + r_in, vy + r_in], fill=(240, 249, 255, 255))

    img.alpha_composite(wire_fg)

    # Save 256x256 PNG, 64x64 PNG, and multi-size Windows .ICO
    png_256 = img.resize((256, 256), Image.LANCZOS)
    png_64 = img.resize((64, 64), Image.LANCZOS)

    path_256 = os.path.join(OUT_DIR, "hpl2_toolhub_icon.png")
    path_64 = os.path.join(OUT_DIR, "hpl2_toolhub_64.png")
    path_ico = os.path.join(OUT_DIR, "hpl2_toolhub.ico")

    png_256.save(path_256, "PNG")
    png_64.save(path_64, "PNG")
    img.save(path_ico, format="ICO", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])

    print(f"Generated:\n  {path_256}\n  {path_64}\n  {path_ico}")


if __name__ == "__main__":
    render_icon()
