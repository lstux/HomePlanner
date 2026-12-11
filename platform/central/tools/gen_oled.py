#!/usr/bin/env python3
"""Génère src/images_oled.h : poses des mascottes en 1 bit pour les écrans OLED 128×64 (moitié gauche).

Méthode « contours » : la tête est un aplat allumé, les traits sombres du dessin sont éteints.
Bitmaps au format XBM (octets LSB d'abord, lignes complètes), à dessiner avec u8g2.drawXBMP().
Tables rangées comme hpui::Pose (life.h, POSE_NONE vide, POSE_SLEEP pour la veille de nuit) et hpui::Mood.

Usage :
  python3 tools/gen_oled.py            écrit src/images_oled.h
  python3 tools/gen_oled.py --preview  écrit aussi oled_preview.png (planche à valider)
  python3 tools/gen_oled.py --preview --all  aperçu de tous les thèmes
Nécessite Pillow et numpy.
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
MASCOTS = HERE.parents[2] / "web" / "mascots"
SIZE = 64
# Thème de la centrale (comme images_poses.h) ; --all : tous les thèmes dans l'aperçu seulement.
THEME = "kids"
THEMES_PREVIEW = ("kids", "friends")
WHO = ("fox", "rabbit")
POSES = ("wake", "eat", "teeth", "bath", "pyjama", "sleep", "content", "bravo", "think", "comfort")

# Cadrage : carré de côté `size` (fraction de la hauteur du personnage), dont le haut est à `top`
# (fraction de la hauteur) et centré sur le personnage dans cette bande, décalé de `dx` (fraction du côté).
# Valeurs par défaut, puis ajustements par pose (« theme/who-pose » ou « who-pose »).
DEFAULT = {"fox": dict(size=0.68, top=0.0, dx=0.0), "rabbit": dict(size=0.72, top=0.0, dx=0.0)}
CROPS = {}

DARK = 70        # luminance sous laquelle un pixel du dessin compte comme trait
LINE = 45        # part de trait (sur 255) dans une cellule pour éteindre le pixel OLED
OPAQUE = 100     # alpha minimal pour qu'un pixel appartienne au personnage


def crop(theme, who, pose, picture):
    alpha = picture.getchannel("A").point(lambda a: 255 if a > 40 else 0)
    x0, y0, x1, y1 = alpha.getbbox()
    w, h = x1 - x0, y1 - y0
    c = {**DEFAULT[who], **CROPS.get(f"{theme}/{who}-{pose}", CROPS.get(f"{who}-{pose}", {}))}
    side = c["size"] * h
    top = y0 + c["top"] * h
    band = np.array(alpha.crop((x0, round(top), x1, round(top + side)))) > 0
    weight = band.sum(axis=0)
    centre = x0 + (weight * np.arange(len(weight))).sum() / max(weight.sum(), 1)
    left = centre - side / 2 + c["dx"] * side
    box = tuple(round(v) for v in (left, top, left + side, top + side))
    canvas = Image.new("RGBA", picture.size, (0, 0, 0, 0))
    canvas.paste(picture, (0, 0))
    return canvas.crop(box)


def to_bits(picture):
    small = picture.resize((SIZE, SIZE), Image.LANCZOS)
    body = np.array(small.getchannel("A")) > OPAQUE
    big = picture.resize((SIZE * 4, SIZE * 4), Image.LANCZOS)
    lum = np.array(big.convert("L"), dtype=float)
    dark = (lum < DARK) & (np.array(big.getchannel("A")) > OPAQUE)
    lines = np.array(Image.fromarray((dark * 255).astype("uint8")).resize((SIZE, SIZE), Image.BOX)) > LINE
    return body & ~lines


def xbm(bits):
    out = bytearray()
    for row in bits:
        for i in range(0, SIZE, 8):
            out.append(sum(1 << b for b in range(8) if row[i + b]))
    return out


def preview(entries, path, scale=3):
    cols = 6
    cell = SIZE * scale + 8
    rows = (len(entries) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell, rows * (cell + 14)), (240, 240, 240))
    d = ImageDraw.Draw(sheet)
    for n, (name, bits) in enumerate(entries):
        x, y = (n % cols) * cell, (n // cols) * (cell + 14)
        d.rectangle([x + 2, y + 2, x + cell - 6, y + cell - 6], fill=(0, 0, 0))
        for yy, xx in zip(*np.nonzero(bits)):
            px, py = x + 4 + xx * scale, y + 4 + yy * scale
            d.rectangle([px, py, px + scale - 2, py + scale - 2], fill=(214, 236, 255))
        d.text((x + 4, y + cell - 4), name, fill=(30, 30, 30))
    sheet.save(path)


STEPS = ("wake", "eat", "teeth", "bath", "pyjama", "sleep")   # hpui::Pose, après POSE_NONE (sleep : veille de nuit)
MOODS = ("bravo", "content", "think", "comfort")      # hpui::Mood


def pose_bits(theme, who, pose):
    src = MASCOTS / theme / f"{who}-{pose}.webp"
    return to_bits(crop(theme, who, pose, Image.open(src).convert("RGBA"))) if src.exists() else None


def main():
    chunks = []
    for who in WHO:
        for pose in POSES:
            bits = pose_bits(THEME, who, pose)
            if bits is None:
                sys.exit(f"pose manquante : {THEME}/{who}-{pose}")
            data = ",".join(f"0x{b:02x}" for b in xbm(bits))
            chunks.append(f"static const uint8_t oled_{who}_{pose}[] = {{{data}}};\n")
    row = lambda who, names: "{" + ", ".join(f"oled_{who}_{n}" for n in names) + "}"
    target = HERE.parent / "src" / "images_oled.h"
    target.write_text(
        "// Généré par « python3 tools/gen_oled.py » : ne pas modifier à la main.\n"
        f"// Poses du thème {THEME} en 64×64, 1 bit (XBM), pour u8g2.drawXBMP(x, y, 64, 64, bitmap).\n#pragma once\n#include <stdint.h>\n\n"
        f"#define OLED_POSE_SIZE {SIZE}\n\n" + "".join(chunks) +
        "\n// [0 renard, 1 lapin][hpui::Pose] ; POSE_NONE : pas d'image (l'humeur prend le relais).\n"
        "static const uint8_t* const oled_step_poses[2][7] = {\n"
        + ",\n".join("  {nullptr, " + row(w, STEPS)[1:] for w in WHO) + "};\n"
        "// [0 renard, 1 lapin][hpui::Mood]\n"
        "static const uint8_t* const oled_moods[2][4] = {\n"
        + ",\n".join("  " + row(w, MOODS) for w in WHO) + "};\n")
    count = len(WHO) * len(POSES)
    print(f"{count} poses, {count * SIZE * SIZE // 8} octets")
    if "--preview" in sys.argv:
        themes = THEMES_PREVIEW if "--all" in sys.argv else (THEME,)
        entries = [(f"{t}/{w}-{p}", b) for t in themes for w in WHO for p in POSES
                   if (b := pose_bits(t, w, p)) is not None]
        preview(entries, HERE / "oled_preview.png")
        print(f"aperçu : {HERE / 'oled_preview.png'}")


if __name__ == "__main__":
    main()
