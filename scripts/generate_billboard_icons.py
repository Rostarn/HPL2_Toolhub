#!/usr/bin/env python3
"""Generate 26 crisp 128x128 HiDPI 3D viewport billboard icons (4x supersampled) for HPL2_Toolhub."""

import math
import os
from PIL import Image, ImageDraw

OUT_SIZE = 128
SS = 4
S = OUT_SIZE * SS  # 512x512 working canvas


def new_canvas():
    return Image.new("RGBA", (S, S), (0, 0, 0, 0))


def finish(img, out_path):
    down = img.resize((OUT_SIZE, OUT_SIZE), Image.Resampling.LANCZOS)
    down.save(out_path, "PNG")


def draw_badge(draw, accent, selected=False):
    cx, cy = S // 2, S // 2
    if selected:
        # Outer luminous selection glow rings
        for r, a in [(242, 42), (232, 95), (222, 180)]:
            draw.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(59, 130, 246, a))
        # Crisp bright cobalt/amber ring
        r_ring = 214
        draw.ellipse([cx - r_ring, cy - r_ring, cx + r_ring, cy + r_ring],
                     fill=(26, 36, 56, 240), outline=(96, 165, 250, 255), width=14)
        # Subtle inner accent ring
        r_in = 192
        draw.ellipse([cx - r_in, cy - r_in, cx + r_in, cy + r_in],
                     outline=(*accent[:3], 150), width=5)
    else:
        # Soft drop shadow
        r_sh = 212
        draw.ellipse([cx - r_sh, cy - r_sh + 10, cx + r_sh, cy + r_sh + 10],
                     fill=(0, 0, 0, 95))
        # Dark slate translucent badge with category-tinted ring
        r_ring = 204
        draw.ellipse([cx - r_ring, cy - r_ring, cx + r_ring, cy + r_ring],
                     fill=(20, 24, 34, 224), outline=(*accent[:3], 220), width=11)


def fg_color(accent, selected):
    if selected:
        return (248, 250, 255, 255)
    return (235, 240, 250, 255)


def acc_color(accent, selected):
    if selected:
        return (
            min(255, int(accent[0] * 1.15 + 30)),
            min(255, int(accent[1] * 1.15 + 30)),
            min(255, int(accent[2] * 1.15 + 30)),
            255,
        )
    return (*accent[:3], 255)


def draw_light_point(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Rays
    for i in range(8):
        ang = i * math.pi / 4.0
        r0 = 96
        r1 = 148
        draw.line(
            [cx + math.cos(ang) * r0, cy + math.sin(ang) * r0,
             cx + math.cos(ang) * r1, cy + math.sin(ang) * r1],
            fill=col, width=16
        )
    # Core bulb glow + center
    draw.ellipse([cx - 68, cy - 68, cx + 68, cy + 68], fill=col)
    draw.ellipse([cx - 42, cy - 42, cx + 42, cy + 42], fill=fg)


def draw_light_spot(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Soft beam cone
    draw.polygon(
        [(cx - 32, cy - 36), (cx + 32, cy - 36), (cx + 128, cy + 132), (cx - 128, cy + 132)],
        fill=(*col[:3], 90)
    )
    draw.line([(cx - 32, cy - 36), (cx - 120, cy + 128)], fill=col, width=14)
    draw.line([(cx + 32, cy - 36), (cx + 120, cy + 128)], fill=col, width=14)
    draw.arc([cx - 120, cy + 92, cx + 120, cy + 158], 0, 180, fill=col, width=12)
    # Lamp housing
    draw.rounded_rectangle([cx - 46, cy - 134, cx + 46, cy - 44], radius=16, fill=fg, outline=col, width=10)
    draw.ellipse([cx - 24, cy - 58, cx + 24, cy - 18], fill=col)


def draw_light_box(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Isometric glowing box
    top = [(cx, cy - 120), (cx + 108, cy - 62), (cx, cy - 4), (cx - 108, cy - 62)]
    left = [(cx - 108, cy - 62), (cx, cy - 4), (cx, cy + 116), (cx - 108, cy + 58)]
    right = [(cx + 108, cy - 62), (cx, cy - 4), (cx, cy + 116), (cx + 108, cy + 58)]
    draw.polygon(top, fill=(*col[:3], 130))
    draw.polygon(left, fill=(*col[:3], 70))
    draw.polygon(right, fill=(*col[:3], 95))
    draw.polygon(top, outline=fg, width=12)
    draw.polygon(left, outline=col, width=12)
    draw.polygon(right, outline=col, width=12)
    draw.ellipse([cx - 26, cy - 26, cx + 26, cy + 26], fill=fg)


def draw_billboard(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # 4-point star flare inside subtle card frame
    draw.rounded_rectangle([cx - 116, cy - 116, cx + 116, cy + 116], radius=24, outline=(*col[:3], 170), width=10)
    pts = []
    for i in range(8):
        ang = i * math.pi / 4.0 - math.pi / 2.0
        r = 104 if i % 2 == 0 else 30
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    draw.polygon(pts, fill=col)
    draw.ellipse([cx - 28, cy - 28, cx + 28, cy + 28], fill=fg)


def draw_particle(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Emitter burst sparks
    sparks = [
        (0, -108, 28, fg),
        (-74, -56, 24, col),
        (78, -48, 22, col),
        (-102, 30, 18, fg),
        (98, 38, 20, col),
        (-36, 22, 26, fg),
        (36, 10, 30, col),
        (0, 96, 22, fg),
    ]
    for dx, dy, r, c in sparks:
        draw.ellipse([cx + dx - r, cy + dy - r, cx + dx + r, cy + dy + r], fill=c)
    # Motion trails
    draw.line([(cx, cy + 96), (cx - 34, cy + 24)], fill=(*col[:3], 160), width=10)
    draw.line([(cx, cy + 96), (cx + 34, cy + 14)], fill=(*col[:3], 160), width=10)
    draw.line([(cx - 34, cy + 24), (cx - 72, cy - 52)], fill=(*col[:3], 120), width=8)
    draw.line([(cx + 34, cy + 14), (cx + 76, cy - 44)], fill=(*col[:3], 120), width=8)


def draw_fog_area(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Smooth cloud / layered fog waves
    for row, yoff, w_half, c in [(-1, -66, 98, fg), (0, 0, 124, col), (1, 66, 102, fg)]:
        pts = []
        steps = 28
        for i in range(steps + 1):
            t = i / steps
            x = cx - w_half + t * (2 * w_half)
            y = cy + yoff + math.sin(t * math.pi * 2.5 + row * 1.1) * 18
            pts.append((x, y))
        draw.line(pts, fill=c, width=18, joint="curve")


def draw_sound(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Speaker cone
    draw.rounded_rectangle([cx - 122, cy - 44, cx - 64, cy + 44], radius=12, fill=fg)
    draw.polygon([(cx - 72, cy - 44), (cx - 4, cy - 102), (cx - 4, cy + 102), (cx - 72, cy + 44)], fill=fg)
    # Sound wave arcs
    for r, w in [(68, 16), (114, 15)]:
        draw.arc([cx - 16 - r, cy - r, cx - 16 + r, cy + r], -48, 48, fill=col, width=w)


def draw_decal(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Sticker card with peeled corner
    pts = [
        (cx - 102, cy - 102),
        (cx + 102, cy - 102),
        (cx + 102, cy + 38),
        (cx + 38, cy + 102),
        (cx - 102, cy + 102),
    ]
    draw.polygon(pts, fill=(*col[:3], 85), outline=fg, width=14)
    # Folded peel flap
    draw.polygon([(cx + 38, cy + 102), (cx + 38, cy + 38), (cx + 102, cy + 38)], fill=col, outline=fg, width=10)
    # Inner graphic marks
    draw.line([(cx - 58, cy - 42), (cx + 52, cy - 42)], fill=fg, width=14)
    draw.line([(cx - 58, cy + 2), (cx + 18, cy + 2)], fill=col, width=14)


def draw_area(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Corner bracket trigger volume
    b = 104
    arm = 48
    w = 16
    corners = [
        ((cx - b, cy - b), (1, 0), (0, 1)),
        ((cx + b, cy - b), (-1, 0), (0, 1)),
        ((cx - b, cy + b), (1, 0), (0, -1)),
        ((cx + b, cy + b), (-1, 0), (0, -1)),
    ]
    draw.rectangle([cx - 66, cy - 66, cx + 66, cy + 66], fill=(*col[:3], 90), outline=col, width=10)
    for (x, y), (dx1, dy1), (dx2, dy2) in corners:
        draw.line([(x, y), (x + dx1 * arm, y + dy1 * arm)], fill=fg, width=w)
        draw.line([(x, y), (x + dx2 * arm, y + dy2 * arm)], fill=fg, width=w)


def draw_joint_ball(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Socket arc + ball + lever arm
    draw.arc([cx - 104, cy - 104, cx + 104, cy + 104], 135, 345, fill=col, width=20)
    draw.line([(cx, cy), (cx + 106, cy + 106)], fill=fg, width=22)
    draw.ellipse([cx - 58, cy - 58, cx + 58, cy + 58], fill=fg, outline=col, width=14)


def draw_joint_hinge(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Left & right hinge plates + vertical pin
    draw.rounded_rectangle([cx - 118, cy - 84, cx - 22, cy + 84], radius=16, fill=(*col[:3], 90), outline=fg, width=12)
    draw.rounded_rectangle([cx + 22, cy - 84, cx + 118, cy + 84], radius=16, fill=(*col[:3], 90), outline=fg, width=12)
    draw.rounded_rectangle([cx - 24, cy - 118, cx + 24, cy + 118], radius=18, fill=col, outline=fg, width=10)


def draw_joint_screw(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Vertical shaft + helical threads + rotation arrow
    draw.rounded_rectangle([cx - 28, cy - 112, cx + 28, cy + 112], radius=14, fill=(*col[:3], 100), outline=fg, width=12)
    for yoff in [-64, -18, 28, 74]:
        draw.line([(cx - 56, cy + yoff + 14), (cx + 56, cy + yoff - 14)], fill=col, width=16)
    draw.arc([cx - 106, cy - 112, cx + 106, cy - 22], 195, 345, fill=fg, width=12)


def draw_joint_slider(draw, accent, sel):
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Horizontal rail + sliding block + arrows
    draw.line([(cx - 122, cy), (cx + 122, cy)], fill=col, width=20)
    # Left arrow
    draw.polygon([(cx - 134, cy), (cx - 88, cy - 34), (cx - 88, cy + 34)], fill=col)
    # Right arrow
    draw.polygon([(cx + 134, cy), (cx + 88, cy - 34), (cx + 88, cy + 34)], fill=col)
    # Sliding carriage block
    draw.rounded_rectangle([cx - 46, cy - 58, cx + 46, cy + 58], radius=18, fill=fg, outline=col, width=14)


def draw_pathnode_flag(draw, accent, sel):
    """Modern navigation waypoint pin with subtle path arc & beacon ring."""
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Subtle ground waypoint ellipse ring
    draw.ellipse([cx - 88, cy + 72, cx + 88, cy + 124], outline=(*col[:3], 185), width=11)
    # Map pin teardrop silhouette (top circle + tapered bottom point)
    pin_cy = cy - 38
    pin_r = 76
    tip_y = cy + 94
    # Build smooth teardrop polygon
    pts = []
    for i in range(36):
        ang = math.radians(-205 + i * (230.0 / 35.0))
        pts.append((cx + math.cos(ang) * pin_r, pin_cy + math.sin(ang) * pin_r))
    pts.append((cx, tip_y))
    draw.polygon(pts, fill=col, outline=fg, width=12)
    # Bright inner navigation node dot
    draw.ellipse([cx - 32, pin_cy - 32, cx + 32, pin_cy + 32], fill=fg)
    draw.ellipse([cx - 14, pin_cy - 14, cx + 14, pin_cy + 14], fill=(22, 30, 46, 255))


def draw_pathnode_area(draw, accent, sel):
    """Area brackets enclosing connected scattered navigation waypoints."""
    cx, cy = S // 2, S // 2
    col = acc_color(accent, sel)
    fg = fg_color(accent, sel)
    # Corner bracket zone
    b = 112
    arm = 44
    w = 15
    corners = [
        ((cx - b, cy - b), (1, 0), (0, 1)),
        ((cx + b, cy - b), (-1, 0), (0, 1)),
        ((cx - b, cy + b), (1, 0), (0, -1)),
        ((cx + b, cy + b), (-1, 0), (0, -1)),
    ]
    draw.rectangle([cx - 88, cy - 88, cx + 88, cy + 88], fill=(*col[:3], 55), outline=(*col[:3], 145), width=8)
    for (x, y), (dx1, dy1), (dx2, dy2) in corners:
        draw.line([(x, y), (x + dx1 * arm, y + dy1 * arm)], fill=fg, width=w)
        draw.line([(x, y), (x + dx2 * arm, y + dy2 * arm)], fill=fg, width=w)
    # Scattered connected pathnodes inside the zone
    nodes = [
        (cx - 50, cy - 44),
        (cx + 46, cy - 32),
        (cx - 36, cy + 48),
        (cx + 52, cy + 44),
    ]
    edges = [(0, 1), (0, 2), (1, 2), (1, 3), (2, 3)]
    for a, b_idx in edges:
        draw.line([nodes[a], nodes[b_idx]], fill=(*col[:3], 210), width=10)
    for nx, ny in nodes:
        draw.ellipse([nx - 22, ny - 22, nx + 22, ny + 22], fill=col, outline=fg, width=8)


BILLBOARDS = [
    ("BillboardLightPoint", (245, 178, 52), draw_light_point),
    ("BillboardLightSpot", (245, 178, 52), draw_light_spot),
    ("BillboardLightBox", (245, 178, 52), draw_light_box),
    ("BillboardBB", (56, 189, 248), draw_billboard),
    ("BillboardPS", (251, 146, 60), draw_particle),
    ("BillboardFogArea", (125, 211, 252), draw_fog_area),
    ("BillboardSound", (52, 211, 153), draw_sound),
    ("BillboardDecal", (45, 212, 191), draw_decal),
    ("BillboardArea", (96, 165, 250), draw_area),
    ("BillboardFlag", (99, 179, 255), draw_pathnode_flag),
    ("BillboardPathNodeArea", (45, 212, 191), draw_pathnode_area),
    ("BillboardJointBall", (167, 139, 250), draw_joint_ball),
    ("BillboardJointHinge", (167, 139, 250), draw_joint_hinge),
    ("BillboardJointScrew", (167, 139, 250), draw_joint_screw),
    ("BillboardJointSlider", (167, 139, 250), draw_joint_slider),
]


def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = os.path.join(repo_root, "assets", "icons", "billboards")
    os.makedirs(out_dir, exist_ok=True)

    count = 0
    for name, accent, fn in BILLBOARDS:
        for selected in (False, True):
            img = new_canvas()
            draw = ImageDraw.Draw(img)
            draw_badge(draw, accent, selected=selected)
            fn(draw, accent, selected)
            suffix = "Selected.png" if selected else ".png"
            finish(img, os.path.join(out_dir, name + suffix))
            count += 1

    print(f"Generated {count} crisp {OUT_SIZE}x{OUT_SIZE} HiDPI 3D billboard icons in {out_dir}")


if __name__ == "__main__":
    main()
