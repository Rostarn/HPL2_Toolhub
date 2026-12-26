#!/usr/bin/env python3
"""Generate crisp 64x64 HiDPI (4x supersampled from 256x256) 2026 studio vector icons for HPL2_Toolhub."""

import math
import os
from PIL import Image, ImageDraw

S = 256   # Supersampled canvas
OUT = 64  # Final HiDPI texture size (mipmapped + trilinear downsampled to 16-30px logical)

# Cohesive 2026 Obsidian Slate Studio Icon Palette
WHITE    = (236, 240, 248, 255)
SILVER   = (185, 196, 214, 255)
SLATE    = (120, 132, 154, 255)
DARK_OUT = (16, 19, 25, 255)
COBALT   = (78, 148, 252, 255)
SKY      = (106, 182, 255, 255)
AMBER    = (248, 186, 68, 255)
ORANGE   = (250, 132, 58, 255)
EMERALD  = (68, 214, 152, 255)
CYAN     = (56, 214, 232, 255)
VIOLET   = (172, 138, 252, 255)
ROSE     = (250, 118, 142, 255)
TEAL     = (64, 216, 198, 255)
LIME     = (104, 224, 128, 255)


def new_canvas():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def save_icon(img, out_dir, name):
    final = img.resize((OUT, OUT), Image.Resampling.LANCZOS)
    final.save(os.path.join(out_dir, f"{name}.png"), "PNG")


def stroke_circle(d, cx, cy, r, color, width=16):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=color, width=width)


def fill_circle(d, cx, cy, r, color):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=color)


def draw_iso_cube(d, cx, cy, r, top_col, left_col, right_col, edge_col, edge_w=10):
    dx = r * 0.866
    dy = r * 0.5
    top = (cx, cy - r)
    tr  = (cx + dx, cy - dy)
    br  = (cx + dx, cy + dy)
    bot = (cx, cy + r)
    bl  = (cx - dx, cy + dy)
    tl  = (cx - dx, cy - dy)
    ctr = (cx, cy)

    d.polygon([top, tr, ctr, tl], fill=top_col)
    d.polygon([tl, ctr, bot, bl], fill=left_col)
    d.polygon([ctr, tr, br, bot], fill=right_col)

    for a, b in [(top, tr), (tr, br), (br, bot), (bot, bl), (bl, tl), (tl, top), (tl, ctr), (tr, ctr), (ctr, bot)]:
        d.line([a, b], fill=edge_col, width=edge_w, joint="curve")


def draw_arrow_head(d, tip, angle_rad, length, half_angle, color):
    a1 = angle_rad + math.pi - half_angle
    a2 = angle_rad + math.pi + half_angle
    p1 = (tip[0] + math.cos(a1) * length, tip[1] + math.sin(a1) * length)
    p2 = (tip[0] + math.cos(a2) * length, tip[1] + math.sin(a2) * length)
    d.polygon([tip, p1, p2], fill=color)


# ------------------------------------------------------------------
# 14 EditMode Sidebar Icons
# ------------------------------------------------------------------

def icon_select():
    img, d = new_canvas()
    pts = [(66, 36), (66, 204), (112, 162), (144, 224), (170, 210), (138, 150), (196, 150)]
    d.polygon(pts, fill=WHITE, outline=DARK_OUT, width=10)
    # Subtle cobalt accent tail
    d.line([(66, 36), (196, 150)], fill=WHITE, width=4)
    return img


def icon_lights():
    img, d = new_canvas()
    # Rays
    cx, cy = 128, 108
    for deg in [0, 45, 135, 180, 225, 270, 315]:
        rad = math.radians(deg)
        p0 = (cx + math.cos(rad) * 74, cy + math.sin(rad) * 74)
        p1 = (cx + math.cos(rad) * 98, cy + math.sin(rad) * 98)
        d.line([p0, p1], fill=AMBER, width=14)
    # Bulb
    d.ellipse([cx - 52, cy - 52, cx + 52, cy + 52], fill=(248, 186, 68, 70), outline=AMBER, width=16)
    d.rounded_rectangle([100, 156, 156, 194], radius=12, fill=SILVER, outline=WHITE, width=8)
    d.line([(106, 210), (150, 210)], fill=SILVER, width=14)
    return img


def icon_billboards():
    img, d = new_canvas()
    # Glowing quad with 4-point star
    d.rounded_rectangle([42, 42, 214, 214], radius=24, fill=(78, 148, 252, 45), outline=SKY, width=14)
    # 4-point star inside
    cx, cy = 128, 128
    star = [
        (cx, cy - 58), (cx + 16, cy - 16), (cx + 58, cy), (cx + 16, cy + 16),
        (cx, cy + 58), (cx - 16, cy + 16), (cx - 58, cy), (cx - 16, cy - 16),
    ]
    d.polygon(star, fill=WHITE)
    return img


def icon_particles():
    img, d = new_canvas()
    # Dynamic rising particle burst
    fill_circle(d, 128, 190, 22, ORANGE)
    fill_circle(d, 86, 136, 18, AMBER)
    fill_circle(d, 168, 128, 20, ORANGE)
    fill_circle(d, 124, 88, 24, WHITE)
    fill_circle(d, 64, 72, 13, SKY)
    fill_circle(d, 192, 68, 14, AMBER)
    fill_circle(d, 160, 180, 12, AMBER)
    fill_circle(d, 90, 188, 11, ORANGE)
    return img


def icon_sounds():
    img, d = new_canvas()
    # Speaker cone
    pts = [(44, 96), (86, 96), (138, 52), (138, 204), (86, 160), (44, 160)]
    d.polygon(pts, fill=WHITE)
    # Sound waves
    d.arc([132, 82, 186, 174], start=-52, end=52, fill=EMERALD, width=16)
    d.arc([152, 54, 224, 202], start=-54, end=54, fill=EMERALD, width=16)
    return img


def icon_staticobjects():
    img, d = new_canvas()
    draw_iso_cube(
        d, 128, 128, 92,
        top_col=(224, 232, 244, 255),
        left_col=(156, 168, 190, 255),
        right_col=(108, 120, 142, 255),
        edge_col=WHITE, edge_w=10,
    )
    return img


def icon_entities():
    img, d = new_canvas()
    draw_iso_cube(
        d, 128, 128, 72,
        top_col=(106, 172, 255, 255),
        left_col=(56, 122, 236, 255),
        right_col=(36, 86, 186, 255),
        edge_col=WHITE, edge_w=9,
    )
    # Orbiting dynamic ring / sparks
    d.arc([26, 62, 230, 194], start=15, end=165, fill=AMBER, width=12)
    d.arc([26, 62, 230, 194], start=195, end=345, fill=SKY, width=12)
    fill_circle(d, 212, 108, 14, WHITE)
    return img


def icon_areas():
    img, d = new_canvas()
    # Dashed bounding box + corner handles
    m = 50
    seg = 28
    # Top & bottom dashes
    for x in range(m, S - m, seg * 2):
        d.line([(x, m), (min(x + seg, S - m), m)], fill=CYAN, width=12)
        d.line([(x, S - m), (min(x + seg, S - m), S - m)], fill=CYAN, width=12)
    # Left & right dashes
    for y in range(m, S - m, seg * 2):
        d.line([(m, y), (m, min(y + seg, S - m))], fill=CYAN, width=12)
        d.line([(S - m, y), (S - m, min(y + seg, S - m))], fill=CYAN, width=12)
    # Semi-transparent fill
    d.rectangle([m + 10, m + 10, S - m - 10, S - m - 10], fill=(56, 214, 232, 38))
    # Corner nodes
    for cx, cy in [(m, m), (S - m, m), (m, S - m), (S - m, S - m)]:
        d.rounded_rectangle([cx - 16, cy - 16, cx + 16, cy + 16], radius=6, fill=WHITE, outline=CYAN, width=6)
    return img


def icon_primitives():
    img, d = new_canvas()
    # Tilted tiled plane primitive
    pts = [(128, 52), (226, 128), (128, 204), (30, 128)]
    d.polygon(pts, fill=(172, 138, 252, 70), outline=VIOLET, width=14)
    # Inner cross grid lines
    d.line([(79, 90), (177, 166)], fill=WHITE, width=10)
    d.line([(177, 90), (79, 166)], fill=WHITE, width=10)
    return img


def icon_decals():
    img, d = new_canvas()
    # Layered surface + peeled decal sticker
    d.rounded_rectangle([42, 66, 186, 210], radius=20, fill=(250, 118, 142, 55), outline=ROSE, width=14)
    # Splatter/brush dot inside
    fill_circle(d, 114, 138, 30, ROSE)
    fill_circle(d, 146, 112, 12, WHITE)
    # Overlay corner badge
    d.polygon([(142, 42), (218, 42), (218, 118)], fill=WHITE)
    d.line([(142, 42), (218, 118)], fill=ROSE, width=10)
    return img


def icon_fogareas():
    img, d = new_canvas()
    # Layered horizontal atmospheric fog waves
    for i, (y, col) in enumerate([(80, SKY), (128, WHITE), (176, SILVER)]):
        pts = []
        for x in range(34, 224, 8):
            wy = y + math.sin((x - 34) / 30.0 + i * 1.1) * 14
            pts.append((x, wy))
        d.line(pts, fill=col, width=18, joint="curve")
    return img


def icon_combine():
    img, d = new_canvas()
    # Two linked / merged squares (union)
    d.rounded_rectangle([38, 38, 152, 152], radius=18, fill=(64, 216, 198, 65), outline=TEAL, width=14)
    d.rounded_rectangle([104, 104, 218, 218], radius=18, fill=(64, 216, 198, 95), outline=WHITE, width=14)
    return img


def icon_shapes():
    img, d = new_canvas()
    # Physics collision wireframe capsule + bounding ticks
    d.rounded_rectangle([72, 34, 184, 222], radius=56, fill=(104, 224, 128, 55), outline=LIME, width=16)
    d.line([(74, 92), (182, 92)], fill=WHITE, width=10)
    d.line([(74, 164), (182, 164)], fill=WHITE, width=10)
    d.line([(128, 36), (128, 220)], fill=(236, 240, 248, 160), width=8)
    return img


def icon_joints():
    img, d = new_canvas()
    # Hinge / ball joint connecting two arms
    d.line([(54, 196), (128, 128)], fill=SILVER, width=22)
    d.line([(128, 128), (202, 60)], fill=SILVER, width=22)
    fill_circle(d, 54, 196, 22, WHITE)
    fill_circle(d, 202, 60, 22, WHITE)
    fill_circle(d, 128, 128, 36, AMBER)
    fill_circle(d, 128, 128, 14, DARK_OUT)
    return img


# ------------------------------------------------------------------
# 3 Transform Tool Icons
# ------------------------------------------------------------------

def icon_translate():
    img, d = new_canvas()
    c = 128
    # Cross shafts
    d.line([(c, 46), (c, 210)], fill=WHITE, width=16)
    d.line([(46, c), (210, c)], fill=WHITE, width=16)
    # 4 arrowheads (RGB-hinted like modern 3D gizmos!)
    draw_arrow_head(d, (c, 24), -math.pi / 2, 42, 0.55, EMERALD)
    draw_arrow_head(d, (c, 232), math.pi / 2, 42, 0.55, WHITE)
    draw_arrow_head(d, (232, c), 0, 42, 0.55, ROSE)
    draw_arrow_head(d, (24, c), math.pi, 42, 0.55, WHITE)
    fill_circle(d, c, c, 14, COBALT)
    return img


def icon_rotate():
    img, d = new_canvas()
    d.arc([44, 44, 212, 212], start=30, end=310, fill=COBALT, width=18)
    draw_arrow_head(d, (206, 86), math.radians(48), 44, 0.58, WHITE)
    fill_circle(d, 128, 128, 14, WHITE)
    return img


def icon_scale():
    img, d = new_canvas()
    # Inner small cube + outer expanded corner + diagonal arrow
    d.rounded_rectangle([42, 118, 138, 214], radius=14, fill=(78, 148, 252, 70), outline=SKY, width=14)
    d.line([(122, 134), (196, 60)], fill=WHITE, width=16)
    draw_arrow_head(d, (216, 40), -math.pi / 4, 46, 0.58, WHITE)
    d.line([(152, 42), (214, 42), (214, 104)], fill=COBALT, width=14, joint="curve")
    return img


# ------------------------------------------------------------------
# 3 Lower Toolbar Icons
# ------------------------------------------------------------------

def icon_snap():
    img, d = new_canvas()
    # Crisp U-magnet
    d.arc([58, 52, 198, 192], start=180, end=360, fill=COBALT, width=26)
    d.rectangle([58, 118, 84, 206], fill=COBALT)
    d.rectangle([172, 118, 198, 206], fill=COBALT)
    # Bright silver magnet tips
    d.rectangle([58, 174, 84, 208], fill=WHITE)
    d.rectangle([172, 174, 198, 208], fill=WHITE)
    return img


def icon_enlarge():
    img, d = new_canvas()
    # 4 outward maximize corners
    m = 42
    ln = 58
    w = 18
    # Top-left
    d.line([(m, m + ln), (m, m), (m + ln, m)], fill=WHITE, width=w, joint="curve")
    # Top-right
    d.line([(S - m - ln, m), (S - m, m), (S - m, m + ln)], fill=COBALT, width=w, joint="curve")
    # Bottom-left
    d.line([(m, S - m - ln), (m, S - m), (m + ln, S - m)], fill=COBALT, width=w, joint="curve")
    # Bottom-right
    d.line([(S - m - ln, S - m), (S - m, S - m), (S - m, S - m - ln)], fill=WHITE, width=w, joint="curve")
    return img


def icon_test():
    img, d = new_canvas()
    # Physics simulation play button
    stroke_circle(d, 128, 128, 92, EMERALD, width=16)
    d.polygon([(104, 80), (186, 128), (104, 176)], fill=WHITE)
    return img


# ------------------------------------------------------------------
# 2 Sound Browser Transport Icons
# ------------------------------------------------------------------

def icon_play():
    img, d = new_canvas()
    d.polygon([(74, 48), (206, 128), (74, 208)], fill=EMERALD)
    return img


def icon_stop():
    img, d = new_canvas()
    d.rounded_rectangle([62, 62, 194, 194], radius=18, fill=ROSE)
    return img


# ------------------------------------------------------------------
# 5 Modern Cursors / Pointers
# ------------------------------------------------------------------

def icon_pointer_normal():
    img, d = new_canvas()
    # Crisp desktop cursor anchored cleanly at top-left (16, 12)
    pts = [(18, 14), (18, 192), (66, 150), (100, 220), (128, 206), (94, 136), (156, 136)]
    d.polygon(pts, fill=WHITE, outline=DARK_OUT, width=14)
    return img


def icon_pointer_text():
    img, d = new_canvas()
    cx = 128
    # Dark outer halo for contrast on any surface
    for w, col in [(22, DARK_OUT), (12, WHITE)]:
        d.line([(cx, 38), (cx, 218)], fill=col, width=w)
        d.line([(cx - 34, 38), (cx + 34, 38)], fill=col, width=w)
        d.line([(cx - 34, 218), (cx + 34, 218)], fill=col, width=w)
    return img


def icon_pointer_tumble():
    img, d = new_canvas()
    d.arc([36, 36, 220, 220], start=20, end=155, fill=AMBER, width=18)
    d.arc([36, 36, 220, 220], start=200, end=335, fill=SKY, width=18)
    draw_arrow_head(d, (214, 96), math.radians(52), 42, 0.58, SKY)
    draw_arrow_head(d, (42, 160), math.radians(232), 42, 0.58, AMBER)
    fill_circle(d, 128, 128, 16, WHITE)
    return img


def icon_pointer_track():
    img, d = new_canvas()
    c = 128
    d.line([(c, 50), (c, 206)], fill=WHITE, width=16)
    d.line([(50, c), (206, c)], fill=WHITE, width=16)
    draw_arrow_head(d, (c, 26), -math.pi / 2, 42, 0.55, SKY)
    draw_arrow_head(d, (c, 230), math.pi / 2, 42, 0.55, SKY)
    draw_arrow_head(d, (230, c), 0, 42, 0.55, SKY)
    draw_arrow_head(d, (26, c), math.pi, 42, 0.55, SKY)
    return img


def icon_pointer_zoom():
    img, d = new_canvas()
    stroke_circle(d, 108, 108, 64, WHITE, width=18)
    d.line([(154, 154), (218, 218)], fill=SKY, width=24)
    d.line([(78, 108), (138, 108)], fill=AMBER, width=14)
    d.line([(108, 78), (108, 138)], fill=AMBER, width=14)
    return img


# ------------------------------------------------------------------
# 7 Modern File Picker Icons
# ------------------------------------------------------------------

def icon_fp_up():
    img, d = new_canvas()
    # Folder outline with crisp up arrow
    d.rounded_rectangle([32, 68, 224, 208], radius=22, fill=(78, 148, 252, 45), outline=SKY, width=14)
    d.line([(128, 180), (128, 104)], fill=WHITE, width=18)
    draw_arrow_head(d, (128, 80), -math.pi / 2, 44, 0.6, WHITE)
    return img


def icon_fp_folder():
    img, d = new_canvas()
    d.polygon([(30, 56), (108, 56), (128, 80), (226, 80), (226, 206), (30, 206)],
              fill=(248, 186, 68, 210), outline=AMBER, width=10)
    d.rounded_rectangle([30, 86, 226, 206], radius=16, fill=AMBER)
    return img


def icon_fp_graphics():
    img, d = new_canvas()
    d.rounded_rectangle([34, 48, 222, 208], radius=18, fill=(56, 122, 236, 55), outline=SKY, width=14)
    fill_circle(d, 86, 98, 18, AMBER)
    d.polygon([(46, 194), (106, 126), (150, 168), (176, 138), (210, 194)], fill=WHITE)
    return img


def icon_fp_models():
    img, d = new_canvas()
    draw_iso_cube(
        d, 128, 128, 86,
        top_col=(106, 182, 255, 255),
        left_col=(62, 128, 236, 255),
        right_col=(40, 88, 188, 255),
        edge_col=WHITE, edge_w=10,
    )
    return img


def icon_fp_sounds():
    img, d = new_canvas()
    # Audio waveform bars
    bars = [(56, 44), (92, 92), (128, 136), (164, 78), (200, 48)]
    for x, h in bars:
        d.rounded_rectangle([x - 12, 128 - h // 2, x + 12, 128 + h // 2], radius=10, fill=EMERALD)
    return img


def icon_fp_text():
    img, d = new_canvas()
    d.rounded_rectangle([50, 34, 206, 222], radius=18, fill=(236, 240, 248, 30), outline=SILVER, width=14)
    for y, x2 in [(86, 178), (124, 178), (162, 152)]:
        d.line([(78, y), (x2, y)], fill=WHITE, width=14)
    return img


def icon_fp_other():
    img, d = new_canvas()
    d.polygon([(56, 34), (156, 34), (204, 82), (204, 222), (56, 222)],
              fill=(120, 132, 154, 55), outline=SILVER, width=14)
    d.line([(154, 34), (154, 84), (204, 84)], fill=SILVER, width=12)
    return img


def icon_variables():
    img, d = new_canvas()
    # Sleek modern 3-track sliders / properties icon
    tracks = [
        (68, 100, COBALT),
        (128, 166, AMBER),
        (188, 114, EMERALD),
    ]
    for y, kx, col in tracks:
        d.line([(40, y), (216, y)], fill=SLATE, width=16)
        d.line([(40, y), (kx, y)], fill=col, width=16)
        fill_circle(d, kx, y, 24, DARK_OUT)
        fill_circle(d, kx, y, 18, WHITE)
        fill_circle(d, kx, y, 9, col)
    return img


def icon_animations():
    img, d = new_canvas()
    # Modern filmstrip / motion clip with bright play triangle & keyframe diamond
    d.rounded_rectangle([34, 46, 222, 210], radius=22, fill=(172, 138, 252, 42), outline=VIOLET, width=14)
    # Top and bottom filmstrip rails
    d.line([(40, 82), (216, 82)], fill=VIOLET, width=10)
    d.line([(40, 174), (216, 174)], fill=VIOLET, width=10)
    for x in [66, 114, 162, 198]:
        d.line([(x, 50), (x, 80)], fill=VIOLET, width=8)
        d.line([(x, 176), (x, 206)], fill=VIOLET, width=8)
    # Center play triangle
    d.polygon([(104, 100), (104, 156), (156, 128)], fill=EMERALD, outline=WHITE, width=4)
    # Keyframe diamond accent at bottom-right
    cx, cy, r = 186, 128, 15
    d.polygon([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fill=AMBER)
    return img


def icon_doctor():
    img, d = new_canvas()
    # Emerald shield / health-check badge with crisp white cross & checkmark pulse
    shield = [(128, 30), (212, 62), (204, 150), (128, 224), (52, 150), (44, 62)]
    d.polygon(shield, fill=(68, 214, 152, 50), outline=EMERALD, width=14)
    # Medical cross inside shield
    d.rounded_rectangle([112, 76, 144, 168], radius=8, fill=WHITE)
    d.rounded_rectangle([82, 106, 174, 138], radius=8, fill=WHITE)
    # Bright cobalt accent dot at bottom of shield
    fill_circle(d, 128, 192, 11, SKY)
    return img


ALL_ICONS = {
    # 14 EditModes + Model Editor Entity Tools
    "editmode_select": icon_select,
    "editmode_lights": icon_lights,
    "editmode_billboards": icon_billboards,
    "editmode_particlesystems": icon_particles,
    "editmode_sounds": icon_sounds,
    "editmode_staticobjects": icon_staticobjects,
    "editmode_entities": icon_entities,
    "editmode_areas": icon_areas,
    "editmode_primitives": icon_primitives,
    "editmode_decals": icon_decals,
    "editmode_fogareas": icon_fogareas,
    "editmode_combine": icon_combine,
    "editmode_shapes": icon_shapes,
    "editmode_joints": icon_joints,
    "editmode_variables": icon_variables,
    "editmode_animations": icon_animations,
    "editmode_doctor": icon_doctor,

    # 3 Select tools
    "editmode_select_translate": icon_translate,
    "editmode_select_rotate": icon_rotate,
    "editmode_select_scale": icon_scale,

    # 3 Lower toolbar buttons
    "button_snap": icon_snap,
    "button_enlarge": icon_enlarge,
    "button_test": icon_test,

    # 2 Sound browser transport buttons
    "gui_icon_play": icon_play,
    "gui_icon_stop": icon_stop,

    # 5 Cursors / pointers
    "pointer_normal": icon_pointer_normal,
    "pointer_text": icon_pointer_text,
    "gui_def_pointer_tumble": icon_pointer_tumble,
    "gui_def_pointer_track": icon_pointer_track,
    "gui_def_pointer_zoom": icon_pointer_zoom,

    # 7 File picker icons
    "fp_up": icon_fp_up,
    "fp_folder": icon_fp_folder,
    "fp_graphics": icon_fp_graphics,
    "fp_models": icon_fp_models,
    "fp_sounds": icon_fp_sounds,
    "fp_text": icon_fp_text,
    "fp_other": icon_fp_other,
}


def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = os.path.join(repo_root, "assets", "icons")
    os.makedirs(out_dir, exist_ok=True)
    for name, fn in ALL_ICONS.items():
        save_icon(fn(), out_dir, name)
    print(f"Generated {len(ALL_ICONS)} crisp 64x64 HiDPI icons in {out_dir}")


if __name__ == "__main__":
    main()
