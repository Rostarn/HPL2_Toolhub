#!/usr/bin/env python3
"""Generate crisp HiDPI mipmap-ready AngelCode XML .fnt + RGBA .png font atlases for HPL2_Toolhub."""

import os
from PIL import Image, ImageDraw, ImageFont

FONT_CANDIDATES_REGULAR = [
    os.path.expanduser("~/.local/share/fonts/inter/Inter_18pt-Medium.ttf"),
    os.path.expanduser("~/.local/share/fonts/inter/Inter_24pt-Medium.ttf"),
    os.path.expanduser("~/.local/share/fonts/inter/Inter_18pt-Regular.ttf"),
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
]

FONT_CANDIDATES_SEMIBOLD = [
    os.path.expanduser("~/.local/share/fonts/inter/Inter_18pt-Bold.ttf"),
    os.path.expanduser("~/.local/share/fonts/inter/Inter_24pt-Bold.ttf"),
    os.path.expanduser("~/.local/share/fonts/inter/Inter_18pt-SemiBold.ttf"),
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
]

FONT_CANDIDATES_MONO = [
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    "/usr/share/fonts/truetype/noto/NotoMono-Regular.ttf",
    "/usr/share/fonts/truetype/ubuntu/UbuntuSansMono[wght].ttf",
]

EXTRA_SCRIPT_FONTS = [
    ("code_mono_bold", [
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Bold.ttf",
    ]),
    ("code_ubuntu_mono", [
        "/usr/share/fonts/truetype/ubuntu/UbuntuSansMono[wght].ttf",
        "/usr/share/fonts/truetype/ubuntu/UbuntuMono[wght].ttf",
    ]),
    ("code_liberation_mono", [
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    ]),
    ("code_noto_mono", [
        "/usr/share/fonts/truetype/noto/NotoMono-Regular.ttf",
    ]),
]


def pick_font(candidates):
    for p in candidates:
        if os.path.isfile(p):
            return p
    raise FileNotFoundError(f"None of the font candidates exist: {candidates}")


def bake_bmfont(ttf_path, out_dir, base_name, pixel_size=28, atlas_size=1024):
    os.makedirs(out_dir, exist_ok=True)
    font = ImageFont.truetype(ttf_path, pixel_size)
    ascent, descent = font.getmetrics()
    line_height = ascent + descent

    # Printable ASCII (32..126) + Latin-1 Supplement (160..255)
    codepoints = list(range(32, 127)) + list(range(160, 256))

    # Pure white RGB with alpha=0 everywhere prevents dark fringing during mipmap generation
    atlas = Image.new("RGBA", (atlas_size, atlas_size), (255, 255, 255, 0))
    pad = 14     # Wide inter-glyph spacing so mip levels 1-3 never bleed across glyphs
    bleed = 2    # Transparent inner margin inside every glyph UV rect so AA halos are never clipped
    cur_x = pad
    cur_y = pad
    row_h = 0

    glyph_entries = []

    # Reserve a 1x1 transparent pixel at (2, 2) for space/empty glyphs
    cur_x = pad

    for cp in codepoints:
        ch = chr(cp)
        advance = int(round(font.getlength(ch)))
        if cp == 32:
            glyph_entries.append((cp, 2, 2, 1, 1, 0, 0, max(advance, pixel_size // 4)))
            continue

        margin = 20
        scratch_w = max(pixel_size * 3, advance + margin * 2)
        scratch_h = line_height + margin * 2
        mask_img = Image.new("L", (scratch_w, scratch_h), 0)
        draw = ImageDraw.Draw(mask_img)
        # Anchor "ls" = left, exact typographic baseline at (margin, margin + ascent)
        draw.text((margin, margin + ascent), ch, fill=255, font=font, anchor="ls")

        bbox = mask_img.getbbox()
        if bbox is None:
            glyph_entries.append((cp, 2, 2, 1, 1, 0, 0, max(advance, 1)))
            continue

        x0 = max(0, bbox[0] - bleed)
        y0 = max(0, bbox[1] - bleed)
        x1 = min(scratch_w, bbox[2] + bleed)
        y1 = min(scratch_h, bbox[3] + bleed)
        gw = x1 - x0
        gh = y1 - y0
        xoffset = x0 - margin
        yoffset = y0 - margin

        if cur_x + gw + pad >= atlas_size:
            cur_x = pad
            cur_y += row_h + pad
            row_h = 0

        if cur_y + gh + pad >= atlas_size:
            raise RuntimeError(f"Atlas {atlas_size}x{atlas_size} overflowed at codepoint {cp}")

        # Gentle dark-mode alpha gamma boost keeps white-on-dark stems crisp after trilinear filtering
        glyph_alpha = mask_img.crop((x0, y0, x1, y1)).point(
            lambda a: int(round(((a / 255.0) ** 0.78) * 255.0)) if a > 0 else 0
        )
        white = Image.new("RGB", (gw, gh), (255, 255, 255))
        glyph_rgba = Image.merge("RGBA", (*white.split(), glyph_alpha))
        atlas.paste(glyph_rgba, (cur_x, cur_y))

        glyph_entries.append((cp, cur_x, cur_y, gw, gh, xoffset, yoffset, max(advance, 1)))

        cur_x += gw + pad
        if gh > row_h:
            row_h = gh

    png_name = f"{base_name}_0.png"
    png_path = os.path.join(out_dir, png_name)
    atlas.save(png_path, "PNG")

    fnt_path = os.path.join(out_dir, f"{base_name}.fnt")
    lines = [
        '<?xml version="1.0"?>',
        "<font>",
        f'  <info face="{base_name}" size="{pixel_size}" bold="0" italic="0" charset="" unicode="1" stretchH="100" smooth="1" aa="1" padding="0,0,0,0" spacing="2,2" outline="0"/>',
        f'  <common lineHeight="{line_height}" base="{ascent}" scaleW="{atlas_size}" scaleH="{atlas_size}" pages="1" packed="0"/>',
        "  <pages>",
        f'    <page id="0" file="{png_name}"/>',
        "  </pages>",
        f'  <chars count="{len(glyph_entries)}">',
    ]
    for cp, x, y, w, h, xo, yo, adv in glyph_entries:
        lines.append(
            f'    <char id="{cp}" x="{x}" y="{y}" width="{w}" height="{h}" '
            f'xoffset="{xo}" yoffset="{yo}" xadvance="{adv}" page="0" chnl="15"/>'
        )
    lines.append("  </chars>")
    lines.append("</font>")

    with open(fnt_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")

    print(
        f"Baked {base_name} from {ttf_path} -> {fnt_path} "
        f"({len(glyph_entries)} glyphs, lineHeight={line_height}, base={ascent}, atlas={atlas_size})"
    )


def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = os.path.join(repo_root, "assets", "fonts")
    reg_ttf = pick_font(FONT_CANDIDATES_REGULAR)
    semi_ttf = pick_font(FONT_CANDIDATES_SEMIBOLD)
    mono_ttf = pick_font(FONT_CANDIDATES_MONO)
    bake_bmfont(reg_ttf, out_dir, "inter_ui_regular", pixel_size=28, atlas_size=1024)
    bake_bmfont(semi_ttf, out_dir, "inter_ui_semibold", pixel_size=28, atlas_size=1024)
    bake_bmfont(mono_ttf, out_dir, "code_mono", pixel_size=28, atlas_size=1024)

    for font_name, candidates in EXTRA_SCRIPT_FONTS:
        try:
            ttf = pick_font(candidates)
            bake_bmfont(ttf, out_dir, font_name, pixel_size=28, atlas_size=1024)
        except FileNotFoundError:
            print(f"Skipping optional font {font_name} (not installed)")


if __name__ == "__main__":
    main()
