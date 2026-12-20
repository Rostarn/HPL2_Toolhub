#!/usr/bin/env python3
"""Generate crisp 64x64 HiDPI (4x supersampled from 256x256) UI tab & action icons for HPL2_Toolhub."""

import math
import os
from PIL import Image, ImageDraw

S = 256
OUT = 64

# High-contrast duotone studio palette (readable on both dark & light themes)
WHITE      = (244, 247, 252, 255)
SILVER     = (196, 206, 224, 255)
SLATE      = (118, 132, 158, 255)
DARK_OUT   = (20, 24, 34, 255)
DARK_FILL  = (42, 50, 66, 255)
COBALT     = (72, 146, 252, 255)
COBALT_DK  = (42, 98, 204, 255)
SKY        = (114, 192, 255, 255)
AMBER      = (248, 186, 64, 255)
AMBER_DK   = (204, 134, 28, 255)
ORANGE     = (248, 128, 56, 255)
EMERALD    = (64, 212, 148, 255)
EMERALD_DK = (34, 156, 104, 255)
CYAN       = (54, 214, 232, 255)
CYAN_DK    = (28, 150, 174, 255)
VIOLET     = (168, 128, 252, 255)
VIOLET_DK  = (112, 74, 206, 255)
ROSE       = (244, 102, 126, 255)
ROSE_DK    = (188, 56, 82, 255)
TEAL       = (56, 208, 192, 255)


def new_canvas():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def save_icon(img, out_dir, name):
    final = img.resize((OUT, OUT), Image.Resampling.LANCZOS)
    final.save(os.path.join(out_dir, f"{name}.png"), "PNG")


def draw_plus_badge(d, cx, cy, r=46, bg=EMERALD, fg=WHITE):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=bg, outline=DARK_OUT, width=10)
    arm = int(r * 0.52)
    w = 14
    d.rounded_rectangle([cx - arm, cy - w // 2, cx + arm, cy + w // 2], radius=5, fill=fg)
    d.rounded_rectangle([cx - w // 2, cy - arm, cx + w // 2, cy + arm], radius=5, fill=fg)


def draw_folder_base(d, fill_top=AMBER_DK, fill_front=AMBER, y_shift=0):
    # Back tab
    d.rounded_rectangle([24, 54 + y_shift, 126, 118 + y_shift], radius=16, fill=fill_top, outline=DARK_OUT, width=10)
    d.rounded_rectangle([24, 78 + y_shift, 232, 206 + y_shift], radius=18, fill=fill_top, outline=DARK_OUT, width=10)
    # Front flap
    d.rounded_rectangle([24, 96 + y_shift, 232, 212 + y_shift], radius=18, fill=fill_front, outline=DARK_OUT, width=10)
    # Subtle top specular line
    d.line([(42, 112 + y_shift), (214, 112 + y_shift)], fill=WHITE, width=6)


def draw_iso_cube(d, cx, cy, r, top_col, left_col, right_col, edge_col=DARK_OUT, edge_w=10):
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
    d.polygon([tip, p1, p2], fill=color, outline=DARK_OUT)


# ------------------------------------------------------------------
# 6 Top-Bar Tab Icons
# ------------------------------------------------------------------

def icon_ui_tab_level():
    """Architectural 3D room / stacked level geometry."""
    img, d = new_canvas()
    # Isometric base floor
    floor = [(128, 120), (232, 174), (128, 228), (24, 174)]
    d.polygon(floor, fill=COBALT_DK, outline=DARK_OUT, width=10)
    # Two raised walls forming an L-shaped room corner
    left_wall = [(38, 166), (38, 80), (128, 34), (128, 120)]
    right_wall = [(128, 120), (128, 34), (218, 80), (218, 166)]
    d.polygon(left_wall, fill=COBALT, outline=DARK_OUT, width=10)
    d.polygon(right_wall, fill=SKY, outline=DARK_OUT, width=10)
    # Little doorway cutout on right wall
    door = [(158, 136), (158, 88), (190, 104), (190, 152)]
    d.polygon(door, fill=DARK_FILL, outline=DARK_OUT, width=8)
    # Small glowing amber point on floor
    d.ellipse([108, 154, 148, 194], fill=AMBER, outline=DARK_OUT, width=8)
    return img


def icon_ui_tab_model():
    """Shaded 3D cube with highlighted axis vertices."""
    img, d = new_canvas()
    draw_iso_cube(d, 128, 128, 96, SKY, EMERALD, TEAL, DARK_OUT, 11)
    # Crisp white highlight edge on top face
    d.line([(128, 48), (198, 88)], fill=WHITE, width=7)
    # Center vertex dot
    d.ellipse([114, 114, 142, 142], fill=WHITE, outline=DARK_OUT, width=7)
    return img


def icon_ui_tab_material():
    """Shaded glossy material sphere with specular highlight."""
    img, d = new_canvas()
    # Outer dark outline + base violet sphere
    d.ellipse([26, 26, 230, 230], fill=VIOLET_DK, outline=DARK_OUT, width=12)
    # Midtone lit hemisphere
    d.ellipse([40, 36, 212, 206], fill=VIOLET)
    # Checker-ish band accent across equator
    d.arc([34, 88, 222, 170], start=10, end=170, fill=SKY, width=14)
    # Bright specular highlight
    d.ellipse([66, 56, 124, 106], fill=SKY)
    d.ellipse([78, 64, 108, 90], fill=WHITE)
    # Re-stroke outer ring cleanly
    d.ellipse([26, 26, 230, 230], outline=DARK_OUT, width=11)
    return img


def icon_ui_tab_particle():
    """Radiant 4-point spark + glowing floating particles."""
    img, d = new_canvas()

    def draw_spark(cx, cy, ro, ri, fill):
        pts = []
        for i in range(8):
            ang = i * math.pi / 4.0
            r = ro if i % 2 == 0 else ri
            pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
        d.polygon(pts, fill=fill, outline=DARK_OUT, width=9)

    draw_spark(114, 134, 86, 28, AMBER)
    draw_spark(196, 66, 42, 14, ORANGE)
    d.ellipse([170, 174, 218, 222], fill=SKY, outline=DARK_OUT, width=8)
    d.ellipse([42, 42, 78, 78], fill=WHITE, outline=DARK_OUT, width=8)
    return img


def icon_ui_tab_script():
    """Code editor badge with crisp </> chevrons."""
    img, d = new_canvas()
    d.rounded_rectangle([24, 34, 232, 222], radius=34, fill=DARK_FILL, outline=DARK_OUT, width=12)
    # Accent top bar
    d.rounded_rectangle([38, 46, 218, 74], radius=12, fill=COBALT_DK)
    # Left chevron <
    d.line([(96, 108), (54, 144), (96, 180)], fill=CYAN, width=18, joint="curve")
    # Right chevron >
    d.line([(160, 108), (202, 144), (160, 180)], fill=CYAN, width=18, joint="curve")
    # Slash /
    d.line([(142, 98), (114, 190)], fill=AMBER, width=16)
    return img


def icon_ui_tab_project():
    """Custom story project folder with a folded map/badge."""
    img, d = new_canvas()
    draw_folder_base(d, AMBER_DK, AMBER, y_shift=6)
    # Small blue-emerald map sheet peeking out
    d.rounded_rectangle([90, 126, 206, 194], radius=12, fill=SKY, outline=DARK_OUT, width=8)
    d.line([(128, 130), (128, 190)], fill=COBALT_DK, width=7)
    d.line([(168, 130), (168, 190)], fill=COBALT_DK, width=7)
    d.ellipse([138, 148, 162, 172], fill=EMERALD, outline=DARK_OUT, width=5)
    return img


# ------------------------------------------------------------------
# Header Utility Icons
# ------------------------------------------------------------------

def icon_ui_settings():
    """Precision 8-tooth gear."""
    img, d = new_canvas()
    cx, cy = 128, 128
    # Teeth
    for i in range(8):
        ang = i * math.pi / 4.0
        tx = cx + math.cos(ang) * 84
        ty = cy + math.sin(ang) * 84
        d.ellipse([tx - 24, ty - 24, tx + 24, ty + 24], fill=SILVER, outline=DARK_OUT, width=9)
    # Main wheel
    d.ellipse([54, 54, 202, 202], fill=SILVER, outline=DARK_OUT, width=11)
    # Inner accent ring
    d.ellipse([86, 86, 170, 170], fill=COBALT, outline=DARK_OUT, width=10)
    d.ellipse([108, 108, 148, 148], fill=DARK_FILL, outline=DARK_OUT, width=7)
    return img


def icon_ui_reload():
    """Twin circular refresh arrows."""
    img, d = new_canvas()
    bbox = [42, 42, 214, 214]
    # Dark outer strokes first for crisp contrast
    d.arc(bbox, start=210, end=355, fill=DARK_OUT, width=38)
    d.arc(bbox, start=30, end=175, fill=DARK_OUT, width=38)
    # Colored inner arcs
    d.arc(bbox, start=212, end=352, fill=CYAN, width=22)
    d.arc(bbox, start=32, end=172, fill=SKY, width=22)
    # Arrowheads
    d.polygon([(226, 124), (178, 92), (222, 68)], fill=CYAN, outline=DARK_OUT, width=8)
    d.polygon([(30, 132), (78, 164), (34, 188)], fill=SKY, outline=DARK_OUT, width=8)
    return img


# ------------------------------------------------------------------
# Action & Toolbar Icons
# ------------------------------------------------------------------

def icon_ui_folder():
    img, d = new_canvas()
    draw_folder_base(d, AMBER_DK, AMBER)
    return img


def icon_ui_folder_plus():
    img, d = new_canvas()
    draw_folder_base(d, AMBER_DK, AMBER, y_shift=-8)
    draw_plus_badge(d, 192, 190, r=46, bg=EMERALD)
    return img


def icon_ui_map_plus():
    """Folded map with + badge."""
    img, d = new_canvas()
    # 3 folded panels
    p1 = [(26, 54), (92, 34), (92, 194), (26, 214)]
    p2 = [(92, 34), (160, 56), (160, 216), (92, 194)]
    p3 = [(160, 56), (226, 36), (226, 196), (160, 216)]
    d.polygon(p1, fill=SKY, outline=DARK_OUT, width=10)
    d.polygon(p2, fill=COBALT, outline=DARK_OUT, width=10)
    d.polygon(p3, fill=TEAL, outline=DARK_OUT, width=10)
    # Dashed trail line
    d.line([(54, 146), (126, 114), (188, 128)], fill=AMBER, width=11)
    draw_plus_badge(d, 194, 192, r=44, bg=EMERALD)
    return img


def icon_ui_open():
    """Open folder with crisp upward launch arrow."""
    img, d = new_canvas()
    # Back folder body
    d.rounded_rectangle([24, 52, 122, 112], radius=14, fill=AMBER_DK, outline=DARK_OUT, width=10)
    d.rounded_rectangle([24, 76, 224, 206], radius=16, fill=AMBER_DK, outline=DARK_OUT, width=10)
    # Slanted front flap (open look)
    flap = [(24, 206), (52, 116), (238, 116), (210, 206)]
    d.polygon(flap, fill=AMBER, outline=DARK_OUT, width=10)
    # Up-right arrow
    d.line([(128, 156), (186, 56)], fill=DARK_OUT, width=28)
    d.line([(128, 156), (186, 56)], fill=SKY, width=14)
    d.polygon([(204, 34), (144, 54), (194, 96)], fill=SKY, outline=DARK_OUT, width=8)
    return img


def icon_ui_code():
    """Document with code brackets."""
    img, d = new_canvas()
    # Page
    pts = [(44, 24), (164, 24), (212, 72), (212, 232), (44, 232)]
    d.polygon(pts, fill=WHITE, outline=DARK_OUT, width=11)
    # Dog-ear fold
    d.polygon([(164, 24), (164, 72), (212, 72)], fill=SILVER, outline=DARK_OUT, width=9)
    # Code <>
    d.line([(106, 116), (72, 152), (106, 188)], fill=COBALT, width=18, joint="curve")
    d.line([(150, 116), (184, 152), (150, 188)], fill=CYAN_DK, width=18, joint="curve")
    return img


def icon_ui_star():
    """Golden 5-point star."""
    img, d = new_canvas()
    cx, cy = 128, 134
    pts = []
    for i in range(10):
        ang = -math.pi / 2.0 + i * math.pi / 5.0
        r = 104 if i % 2 == 0 else 46
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(pts, fill=AMBER, outline=DARK_OUT, width=11)
    # Inner bright facet
    inner = []
    for i in range(10):
        ang = -math.pi / 2.0 + i * math.pi / 5.0
        r = 66 if i % 2 == 0 else 30
        inner.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(inner, fill=(255, 224, 122, 255))
    return img


def icon_ui_save():
    """Modern floppy disk save icon."""
    img, d = new_canvas()
    pts = [(32, 28), (186, 28), (224, 66), (224, 228), (32, 228)]
    d.polygon(pts, fill=COBALT, outline=DARK_OUT, width=11)
    # Top metal shutter
    d.rounded_rectangle([68, 28, 174, 102], radius=8, fill=SILVER, outline=DARK_OUT, width=9)
    d.rectangle([136, 44, 158, 86], fill=DARK_FILL)
    # Bottom label card
    d.rounded_rectangle([62, 132, 194, 228], radius=8, fill=WHITE, outline=DARK_OUT, width=9)
    d.line([(82, 162), (174, 162)], fill=COBALT_DK, width=10)
    d.line([(82, 190), (154, 190)], fill=SLATE, width=10)
    return img


def icon_ui_save_as():
    """Save diskette with an amber pencil badge."""
    img = icon_ui_save()
    d = ImageDraw.Draw(img)
    # Diagonal amber pencil at bottom-right
    pencil = [(134, 224), (152, 176), (212, 116), (242, 146), (182, 206)]
    d.polygon(pencil, fill=AMBER, outline=DARK_OUT, width=9)
    d.polygon([(134, 224), (152, 176), (182, 206)], fill=WHITE, outline=DARK_OUT, width=8)
    return img


def icon_ui_broom():
    """Clean / sweep cache icon (broom + sparkle)."""
    img, d = new_canvas()
    # Handle
    d.line([(194, 34), (118, 132)], fill=DARK_OUT, width=32)
    d.line([(194, 34), (118, 132)], fill=AMBER_DK, width=16)
    # Collar
    d.rounded_rectangle([74, 114, 148, 152], radius=12, fill=COBALT, outline=DARK_OUT, width=9)
    # Bristles fan
    bristles = [(76, 144), (144, 144), (174, 224), (36, 224)]
    d.polygon(bristles, fill=AMBER, outline=DARK_OUT, width=10)
    d.line([(86, 176), (72, 218)], fill=AMBER_DK, width=8)
    d.line([(114, 176), (114, 218)], fill=AMBER_DK, width=8)
    d.line([(136, 176), (148, 218)], fill=AMBER_DK, width=8)
    # Sparkle
    cx, cy = 62, 66
    pts = []
    for i in range(8):
        ang = i * math.pi / 4.0
        r = 34 if i % 2 == 0 else 12
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(pts, fill=CYAN, outline=DARK_OUT, width=6)
    return img


def icon_ui_copy():
    """Two overlapping document sheets."""
    img, d = new_canvas()
    # Back sheet
    d.rounded_rectangle([34, 26, 168, 184], radius=18, fill=SKY, outline=DARK_OUT, width=10)
    # Front sheet
    d.rounded_rectangle([88, 72, 222, 230], radius=18, fill=WHITE, outline=DARK_OUT, width=10)
    d.line([(116, 118), (194, 118)], fill=COBALT, width=12)
    d.line([(116, 152), (194, 152)], fill=SLATE, width=12)
    d.line([(116, 186), (170, 186)], fill=SLATE, width=12)
    return img


def icon_ui_trash():
    """Clean rose/red delete trash bin."""
    img, d = new_canvas()
    # Lid handle
    d.rounded_rectangle([94, 24, 162, 54], radius=10, fill=ROSE_DK, outline=DARK_OUT, width=9)
    # Lid bar
    d.rounded_rectangle([40, 48, 216, 78], radius=12, fill=ROSE, outline=DARK_OUT, width=10)
    # Bin body
    body = [(58, 78), (198, 78), (184, 228), (72, 228)]
    d.polygon(body, fill=ROSE, outline=DARK_OUT, width=10)
    # Vertical ribs
    d.line([(102, 108), (106, 200)], fill=WHITE, width=11)
    d.line([(128, 108), (128, 200)], fill=WHITE, width=11)
    d.line([(154, 108), (150, 200)], fill=WHITE, width=11)
    return img


def icon_ui_file_new():
    """Clean white page with emerald + badge."""
    img, d = new_canvas()
    pts = [(42, 24), (156, 24), (204, 72), (204, 226), (42, 226)]
    d.polygon(pts, fill=WHITE, outline=DARK_OUT, width=11)
    d.polygon([(156, 24), (156, 72), (204, 72)], fill=SILVER, outline=DARK_OUT, width=9)
    d.line([(72, 108), (168, 108)], fill=SLATE, width=11)
    d.line([(72, 140), (144, 140)], fill=SLATE, width=11)
    draw_plus_badge(d, 190, 190, r=46, bg=EMERALD)
    return img


def icon_ui_sync():
    """Bidirectional horizontal sync arrows."""
    img, d = new_canvas()
    # Top right-pointing arrow (teal)
    d.line([(42, 92), (178, 92)], fill=DARK_OUT, width=36)
    d.line([(46, 92), (178, 92)], fill=TEAL, width=20)
    d.polygon([(228, 92), (162, 46), (162, 138)], fill=TEAL, outline=DARK_OUT, width=9)
    # Bottom left-pointing arrow (cobalt)
    d.line([(214, 168), (78, 168)], fill=DARK_OUT, width=36)
    d.line([(210, 168), (78, 168)], fill=COBALT, width=20)
    d.polygon([(28, 168), (94, 122), (94, 214)], fill=COBALT, outline=DARK_OUT, width=9)
    return img


def icon_ui_check():
    """Emerald circle with bold white checkmark."""
    img, d = new_canvas()
    d.ellipse([26, 26, 230, 230], fill=EMERALD, outline=DARK_OUT, width=12)
    d.ellipse([44, 44, 212, 212], fill=EMERALD)
    d.line([(72, 132), (112, 174), (188, 88)], fill=DARK_OUT, width=32, joint="curve")
    d.line([(72, 132), (112, 174), (188, 88)], fill=WHITE, width=18, joint="curve")
    return img


def icon_ui_search():
    """Crisp magnifying glass."""
    img, d = new_canvas()
    # Handle
    d.line([(156, 156), (222, 222)], fill=DARK_OUT, width=38)
    d.line([(156, 156), (222, 222)], fill=COBALT, width=22)
    # Lens rim
    d.ellipse([30, 30, 176, 176], fill=SKY, outline=DARK_OUT, width=12)
    d.ellipse([52, 52, 154, 154], fill=DARK_FILL, outline=DARK_OUT, width=8)
    # Glint
    d.arc([64, 64, 142, 142], start=200, end=265, fill=WHITE, width=10)
    return img


def icon_ui_insert():
    """Curved insert arrow pointing into a code block."""
    img, d = new_canvas()
    # Target code box on right
    d.rounded_rectangle([120, 40, 226, 216], radius=20, fill=DARK_FILL, outline=DARK_OUT, width=10)
    d.line([(146, 86), (200, 86)], fill=SILVER, width=11)
    d.line([(146, 128), (200, 128)], fill=CYAN, width=11)
    d.line([(146, 170), (186, 170)], fill=SILVER, width=11)
    # Bold right-pointing arrow into box
    d.line([(28, 128), (118, 128)], fill=DARK_OUT, width=34)
    d.line([(32, 128), (118, 128)], fill=VIOLET, width=18)
    d.polygon([(156, 128), (98, 82), (98, 174)], fill=VIOLET, outline=DARK_OUT, width=9)
    return img


def icon_ui_moon():
    """Crescent moon + tiny star for Dark Mode."""
    img, d = new_canvas()
    # Draw crescent by drawing full circle then cutting out offset circle on alpha mask
    mask = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(mask)
    md.ellipse([34, 34, 216, 216], fill=255)
    md.ellipse([88, 16, 242, 176], fill=0)

    # Dark outline ring first
    out_mask = Image.new("L", (S, S), 0)
    omd = ImageDraw.Draw(out_mask)
    omd.ellipse([24, 24, 226, 226], fill=255)
    omd.ellipse([96, 24, 234, 168], fill=0)
    img.paste(DARK_OUT, (0, 0), out_mask)
    img.paste(VIOLET, (0, 0), mask)

    # Little amber star
    cx, cy = 190, 72
    pts = []
    for i in range(8):
        ang = i * math.pi / 4.0
        r = 32 if i % 2 == 0 else 12
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(pts, fill=AMBER, outline=DARK_OUT, width=6)
    return img


def icon_ui_sun():
    """Radiant sun for Light Mode."""
    img, d = new_canvas()
    cx, cy = 128, 128
    for i in range(8):
        ang = i * math.pi / 4.0
        p1 = (cx + math.cos(ang) * 74, cy + math.sin(ang) * 74)
        p2 = (cx + math.cos(ang) * 108, cy + math.sin(ang) * 108)
        d.line([p1, p2], fill=DARK_OUT, width=28)
        d.line([p1, p2], fill=ORANGE, width=14)
    d.ellipse([70, 70, 186, 186], fill=AMBER, outline=DARK_OUT, width=11)
    d.ellipse([90, 90, 146, 146], fill=(255, 232, 140, 255))
    return img


def icon_ui_export():
    """Tray with upward export arrow."""
    img, d = new_canvas()
    # Tray U-shape
    d.rounded_rectangle([30, 148, 226, 222], radius=18, fill=COBALT_DK, outline=DARK_OUT, width=10)
    d.rectangle([54, 140, 202, 186], fill=(0, 0, 0, 0))
    d.line([(42, 142), (42, 208), (214, 208), (214, 142)], fill=DARK_OUT, width=30, joint="curve")
    d.line([(42, 142), (42, 208), (214, 208), (214, 142)], fill=SILVER, width=16, joint="curve")
    # Up arrow
    d.line([(128, 168), (128, 72)], fill=DARK_OUT, width=34)
    d.line([(128, 168), (128, 72)], fill=EMERALD, width=18)
    d.polygon([(128, 26), (76, 92), (180, 92)], fill=EMERALD, outline=DARK_OUT, width=9)
    return img


def icon_ui_import():
    """Tray with downward import arrow."""
    img, d = new_canvas()
    d.line([(42, 142), (42, 208), (214, 208), (214, 142)], fill=DARK_OUT, width=30, joint="curve")
    d.line([(42, 142), (42, 208), (214, 208), (214, 142)], fill=SILVER, width=16, joint="curve")
    # Down arrow
    d.line([(128, 34), (128, 132)], fill=DARK_OUT, width=34)
    d.line([(128, 34), (128, 132)], fill=SKY, width=18)
    d.polygon([(128, 176), (76, 110), (180, 110)], fill=SKY, outline=DARK_OUT, width=9)
    return img


def icon_ui_reset():
    """Counter-clockwise reset arrow."""
    img, d = new_canvas()
    bbox = [42, 42, 214, 214]
    d.arc(bbox, start=230, end=145, fill=DARK_OUT, width=38)
    d.arc(bbox, start=232, end=143, fill=ORANGE, width=22)
    # Arrowhead pointing counter-clockwise at top-left
    d.polygon([(36, 98), (94, 52), (96, 118)], fill=ORANGE, outline=DARK_OUT, width=8)
    return img


def icon_ui_lang():
    """Open book / story language file icon."""
    img, d = new_canvas()
    # Left page
    left = [(26, 56), (124, 42), (124, 204), (26, 218)]
    right = [(132, 42), (230, 56), (230, 218), (132, 204)]
    d.polygon(left, fill=WHITE, outline=DARK_OUT, width=10)
    d.polygon(right, fill=SKY, outline=DARK_OUT, width=10)
    # Text lines
    d.line([(46, 96), (104, 88)], fill=VIOLET_DK, width=10)
    d.line([(46, 128), (104, 120)], fill=SLATE, width=10)
    d.line([(46, 160), (96, 152)], fill=SLATE, width=10)
    d.line([(152, 88), (210, 96)], fill=DARK_FILL, width=10)
    d.line([(152, 120), (210, 128)], fill=DARK_FILL, width=10)
    d.line([(152, 152), (196, 160)], fill=DARK_FILL, width=10)
    return img


def icon_ui_tab_lang():
    """Speech/parchment journal icon for the Lang Editor tab."""
    img, d = new_canvas()
    # Warm parchment scroll / note page
    d.rounded_rectangle([32, 26, 224, 230], radius=24, fill=AMBER, outline=DARK_OUT, width=11)
    d.rounded_rectangle([48, 42, 208, 214], radius=14, fill=WHITE)
    # Bold header line (title)
    d.line([(68, 76), (168, 76)], fill=VIOLET_DK, width=16)
    # Body lines
    d.line([(68, 114), (188, 114)], fill=SLATE, width=11)
    d.line([(68, 144), (180, 144)], fill=SLATE, width=11)
    d.line([(68, 174), (144, 174)], fill=SLATE, width=11)
    # Quill pen corner accent
    quill = [(146, 224), (166, 172), (222, 116), (244, 138), (188, 194)]
    d.polygon(quill, fill=CYAN, outline=DARK_OUT, width=9)
    return img


def icon_ui_page_break():
    """Split page with dashed horizontal page-break bar."""
    img, d = new_canvas()
    # Top page half
    d.rounded_rectangle([46, 24, 210, 102], radius=14, fill=WHITE, outline=DARK_OUT, width=10)
    d.line([(72, 64), (184, 64)], fill=SLATE, width=11)
    # Bottom page half
    d.rounded_rectangle([46, 154, 210, 232], radius=14, fill=SKY, outline=DARK_OUT, width=10)
    d.line([(72, 192), (166, 192)], fill=DARK_FILL, width=11)
    # Highlighted dashed break line
    for x0 in [24, 84, 144, 204]:
        d.rounded_rectangle([x0, 118, x0 + 36, 138], radius=6, fill=AMBER, outline=DARK_OUT, width=6)
    return img


def icon_ui_wand():
    """Magic formatting/clean-text wand."""
    img, d = new_canvas()
    # Diagonal wand shaft
    d.line([(42, 214), (176, 80)], fill=DARK_OUT, width=38)
    d.line([(42, 214), (176, 80)], fill=VIOLET, width=20)
    # White tip
    d.line([(146, 110), (178, 78)], fill=WHITE, width=18)
    # Sparkles
    def spark(cx, cy, ro, ri, col):
        pts = []
        for i in range(8):
            ang = i * math.pi / 4.0
            r = ro if i % 2 == 0 else ri
            pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
        d.polygon(pts, fill=col, outline=DARK_OUT, width=6)

    spark(196, 60, 42, 14, AMBER)
    spark(96, 62, 26, 9, CYAN)
    spark(204, 154, 26, 9, SKY)
    return img


# ------------------------------------------------------------------
# Visual Node Scripting Icons & Smooth White SDF Shape Masks
# ------------------------------------------------------------------

def icon_ui_node_event():
    """Crisp lightning bolt badge for Events & Triggers nodes."""
    img, d = new_canvas()
    bolt = [(154, 22), (62, 138), (122, 138), (96, 234), (196, 112), (136, 112)]
    d.polygon(bolt, fill=AMBER, outline=DARK_OUT, width=14)
    inner = [(146, 44), (86, 124), (132, 124), (114, 196), (174, 124), (128, 124)]
    d.polygon(inner, fill=WHITE)
    return img


def icon_ui_node_entity():
    """Arched door & key handle badge for Doors, Keys & Entities nodes."""
    img, d = new_canvas()
    # Door frame
    d.rounded_rectangle([54, 28, 202, 228], radius=22, fill=SKY, outline=DARK_OUT, width=12)
    # Recessed panels
    d.rounded_rectangle([76, 52, 180, 116], radius=10, fill=COBALT_DK, outline=DARK_OUT, width=8)
    d.rounded_rectangle([76, 134, 180, 204], radius=10, fill=COBALT_DK, outline=DARK_OUT, width=8)
    # Glowing brass doorknob
    d.ellipse([156, 118, 186, 148], fill=AMBER, outline=DARK_OUT, width=8)
    return img


def icon_ui_node_audio():
    """Speaker cone with radiant sound waves for Audio, Lights & Scares."""
    img, d = new_canvas()
    # Speaker body
    d.rounded_rectangle([28, 92, 82, 164], radius=12, fill=WHITE, outline=DARK_OUT, width=11)
    cone = [(74, 92), (144, 42), (144, 214), (74, 164)]
    d.polygon(cone, fill=SILVER, outline=DARK_OUT, width=11)
    # Sound waves
    d.arc([124, 72, 198, 184], start=-52, end=52, fill=AMBER, width=16)
    d.arc([148, 42, 234, 214], start=-56, end=56, fill=WHITE, width=15)
    return img


def icon_ui_node_message():
    """Speech scroll / note card for Messages, Quests & Notes."""
    img, d = new_canvas()
    d.rounded_rectangle([32, 36, 224, 184], radius=28, fill=WHITE, outline=DARK_OUT, width=12)
    # Chat tail
    tail = [(74, 178), (54, 228), (122, 178)]
    d.polygon(tail, fill=WHITE, outline=DARK_OUT, width=11)
    d.rectangle([72, 162, 128, 184], fill=WHITE)
    # Text lines inside bubble
    d.rounded_rectangle([64, 72, 192, 92], radius=8, fill=EMERALD_DK)
    d.rounded_rectangle([64, 110, 172, 130], radius=8, fill=EMERALD)
    d.rounded_rectangle([64, 144, 132, 160], radius=8, fill=SLATE)
    return img


def icon_ui_node_flow():
    """Branching node graph symbol for Flow, Timers & Logic."""
    img, d = new_canvas()
    # Connecting branches
    d.line([(68, 128), (128, 128)], fill=DARK_OUT, width=26)
    d.line([(128, 128), (188, 68)], fill=DARK_OUT, width=26)
    d.line([(128, 128), (188, 188)], fill=DARK_OUT, width=26)
    d.line([(68, 128), (128, 128)], fill=WHITE, width=13)
    d.line([(128, 128), (188, 68)], fill=CYAN, width=13)
    d.line([(128, 128), (188, 188)], fill=AMBER, width=13)
    # Nodes
    d.ellipse([28, 92, 100, 164], fill=WHITE, outline=DARK_OUT, width=11)
    d.ellipse([156, 32, 228, 104], fill=EMERALD, outline=DARK_OUT, width=11)
    d.ellipse([156, 152, 228, 224], fill=AMBER, outline=DARK_OUT, width=11)
    return img


def icon_ui_node_enemy():
    """Ominous glowing monster eye for Enemies & AI."""
    img, d = new_canvas()
    # Outer eye silhouette
    d.ellipse([22, 62, 234, 194], fill=WHITE, outline=DARK_OUT, width=14)
    # Iris
    d.ellipse([78, 76, 178, 180], fill=ORANGE, outline=DARK_OUT, width=10)
    # Slit pupil
    d.ellipse([114, 90, 142, 166], fill=DARK_OUT)
    # Specular glint
    d.ellipse([96, 94, 118, 116], fill=WHITE)
    return img


def icon_ui_node_group():
    """Blender-style grouped frame box wrapping two mini nodes."""
    img, d = new_canvas()
    # Outer group frame
    d.rounded_rectangle([24, 28, 232, 228], radius=24, fill=DARK_FILL, outline=DARK_OUT, width=11)
    # Header bar
    d.rounded_rectangle([24, 28, 232, 82], radius=20, fill=COBALT, outline=DARK_OUT, width=10)
    d.rectangle([34, 62, 222, 84], fill=COBALT)
    d.line([(32, 82), (224, 82)], fill=DARK_OUT, width=8)
    # Title bar pill
    d.rounded_rectangle([48, 46, 146, 66], radius=8, fill=WHITE)
    # Two mini nodes inside
    d.rounded_rectangle([44, 104, 126, 156], radius=12, fill=EMERALD, outline=DARK_OUT, width=8)
    d.rounded_rectangle([130, 152, 212, 206], radius=12, fill=AMBER, outline=DARK_OUT, width=8)
    d.line([(122, 130), (144, 174)], fill=WHITE, width=9)
    return img


def icon_ui_node_ungroup():
    """Ungrouped frame splitting apart cleanly."""
    img, d = new_canvas()
    # Dashed outer corner brackets
    w = 14
    d.line([(28, 78), (28, 32), (78, 32)], fill=SLATE, width=w)
    d.line([(178, 32), (228, 32), (228, 78)], fill=SLATE, width=w)
    d.line([(28, 178), (28, 224), (78, 224)], fill=SLATE, width=w)
    d.line([(178, 224), (228, 224), (228, 178)], fill=SLATE, width=w)
    # Two separated nodes
    d.rounded_rectangle([46, 58, 136, 122], radius=14, fill=SKY, outline=DARK_OUT, width=10)
    d.rounded_rectangle([120, 136, 210, 200], radius=14, fill=ROSE, outline=DARK_OUT, width=10)
    return img


def icon_ui_node_fit():
    """Viewfinder corners for Fit View."""
    img, d = new_canvas()
    # Outer dark outline + white brackets
    for col, w in [(DARK_OUT, 28), (SKY, 14)]:
        d.line([(36, 94), (36, 36), (94, 36)], fill=col, width=w)
        d.line([(162, 36), (220, 36), (220, 94)], fill=col, width=w)
        d.line([(36, 162), (36, 220), (94, 220)], fill=col, width=w)
        d.line([(162, 220), (220, 220), (220, 162)], fill=col, width=w)
    d.rounded_rectangle([88, 96, 168, 160], radius=14, fill=WHITE, outline=DARK_OUT, width=10)
    return img


def _make_white_sdf(fn):
    """Build a pure-white RGB (255,255,255,alpha) SDF mask so OpenGL linear filtering never dark-fringes."""
    img = Image.new("RGBA", (S, S), (255, 255, 255, 0))
    px = img.load()
    for y in range(S):
        fy = y + 0.5
        for x in range(S):
            fx = x + 0.5
            a = fn(fx, fy)
            if a <= 0.0:
                continue
            if a >= 1.0:
                px[x, y] = (255, 255, 255, 255)
            else:
                px[x, y] = (255, 255, 255, int(a * 255.0 + 0.5))
    return img


def shape_circle():
    r = S * 0.46
    cx = cy = S * 0.5
    return _make_white_sdf(lambda x, y: max(0.0, min(1.0, (r - math.hypot(x - cx, y - cy)) * 0.5 + 0.5)))


def shape_ring():
    ro = S * 0.47
    ri = S * 0.33
    cx = cy = S * 0.5
    def f(x, y):
        d = math.hypot(x - cx, y - cy)
        a_out = max(0.0, min(1.0, (ro - d) * 0.5 + 0.5))
        a_in  = max(0.0, min(1.0, (d - ri) * 0.5 + 0.5))
        return a_out * a_in
    return _make_white_sdf(f)


def _shape_corner(cx, cy):
    r = float(S)
    return _make_white_sdf(lambda x, y: max(0.0, min(1.0, (r - math.hypot(x - cx, y - cy)) * 0.5 + 0.5)))


def _shape_border_corner(cx, cy, stroke_frac=0.18):
    ro = float(S)
    ri = float(S) * (1.0 - stroke_frac)
    def f(x, y):
        d = math.hypot(x - cx, y - cy)
        a_out = max(0.0, min(1.0, (ro - d) * 0.5 + 0.5))
        a_in  = max(0.0, min(1.0, (d - ri) * 0.5 + 0.5))
        return a_out * a_in
    return _make_white_sdf(f)


ICONS = {
    "ui_tab_level": icon_ui_tab_level,
    "ui_tab_model": icon_ui_tab_model,
    "ui_tab_material": icon_ui_tab_material,
    "ui_tab_particle": icon_ui_tab_particle,
    "ui_tab_script": icon_ui_tab_script,
    "ui_tab_project": icon_ui_tab_project,
    "ui_settings": icon_ui_settings,
    "ui_reload": icon_ui_reload,
    "ui_folder": icon_ui_folder,
    "ui_folder_plus": icon_ui_folder_plus,
    "ui_map_plus": icon_ui_map_plus,
    "ui_open": icon_ui_open,
    "ui_code": icon_ui_code,
    "ui_star": icon_ui_star,
    "ui_save": icon_ui_save,
    "ui_save_as": icon_ui_save_as,
    "ui_broom": icon_ui_broom,
    "ui_copy": icon_ui_copy,
    "ui_trash": icon_ui_trash,
    "ui_file_new": icon_ui_file_new,
    "ui_sync": icon_ui_sync,
    "ui_check": icon_ui_check,
    "ui_search": icon_ui_search,
    "ui_insert": icon_ui_insert,
    "ui_moon": icon_ui_moon,
    "ui_sun": icon_ui_sun,
    "ui_export": icon_ui_export,
    "ui_import": icon_ui_import,
    "ui_reset": icon_ui_reset,
    "ui_lang": icon_ui_lang,
    "ui_tab_lang": icon_ui_tab_lang,
    "ui_page_break": icon_ui_page_break,
    "ui_wand": icon_ui_wand,
    "ui_node_event": icon_ui_node_event,
    "ui_node_entity": icon_ui_node_entity,
    "ui_node_audio": icon_ui_node_audio,
    "ui_node_message": icon_ui_node_message,
    "ui_node_flow": icon_ui_node_flow,
    "ui_node_enemy": icon_ui_node_enemy,
    "ui_node_group": icon_ui_node_group,
    "ui_node_ungroup": icon_ui_node_ungroup,
    "ui_node_fit": icon_ui_node_fit,
    "ui_shape_circle": shape_circle,
    "ui_shape_ring": shape_ring,
    "ui_shape_corner_tl": lambda: _shape_corner(S, S),
    "ui_shape_corner_tr": lambda: _shape_corner(0.0, S),
    "ui_shape_corner_bl": lambda: _shape_corner(S, 0.0),
    "ui_shape_corner_br": lambda: _shape_corner(0.0, 0.0),
    "ui_shape_border_tl": lambda: _shape_border_corner(S, S),
    "ui_shape_border_tr": lambda: _shape_border_corner(0.0, S),
    "ui_shape_border_bl": lambda: _shape_border_corner(S, 0.0),
    "ui_shape_border_br": lambda: _shape_border_corner(0.0, 0.0),
}


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_dir = os.path.normpath(os.path.join(script_dir, "..", "assets", "icons"))
    os.makedirs(out_dir, exist_ok=True)
    for name, fn in ICONS.items():
        img = fn()
        save_icon(img, out_dir, name)
    print(f"Generated {len(ICONS)} crisp 64x64 UI icons in {out_dir}")


if __name__ == "__main__":
    main()
