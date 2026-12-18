#!/usr/bin/env python3
"""Génère src/images.h : mascottes de la PWA pour l'écran de la centrale (palette + RLE).

Usage : python3 tools/gen_images.py   (nécessite Pillow et imagequant)
"""
import math
from pathlib import Path
import imagequant
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
MASCOTS = HERE.parents[2] / "web" / "mascots"
SIZE = 150
NAMES = [f"{who}-{mood}" for who in ("fox", "rabbit") for mood in ("bravo", "content", "think", "comfort")]
SKIES = ["sun", "partly", "cloud", "fog", "rain", "snow", "storm"]
ICON = 120


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def rle(pixels):
    out, i = bytearray(), 0
    while i < len(pixels):
        n = 1
        while n < 255 and i + n < len(pixels) and pixels[i + n] == pixels[i]:
            n += 1
        out += bytes((n, pixels[i]))
        i += n
    return out


def array(values, width):
    return ",\n".join("  " + ",".join(values[i:i + width]) for i in range(0, len(values), width))


def encode(name, picture, colors=128):
    """Palette de couleurs avec transparence : le fond (jour ou nuit) est ajouté à l'affichage."""
    indexed = imagequant.quantize_pil_image(picture, dithering_level=0.0, max_colors=colors)
    raw = indexed.getpalette("RGBA")
    entries = [tuple(raw[i:i + 4]) for i in range(0, len(raw), 4)]
    colors = [f"0x{rgb565(r, g, b):04x}" for r, g, b, _ in entries]
    alphas = [str(a) for _, _, _, a in entries]
    data = rle(indexed.tobytes())
    ident = name.replace("-", "_")
    return (f"static const uint16_t {ident}_palette[] = {{\n{array(colors, 12)}}};\n"
            f"static const uint8_t {ident}_alpha[] = {{\n{array(alphas, 24)}}};\n"
            f"static const uint8_t {ident}_data[] = {{\n{array([str(b) for b in data], 24)}}};\n"
            f"static const HpImage img_{ident} = {{{picture.width}, {picture.height}, {ident}_palette, {ident}_alpha, {ident}_data, {len(data)}}};\n"), len(data)


def weather_icon(kind):
    """Icônes dessinées ici (formes simples), en quatre fois la taille puis réduites."""
    k = 4
    picture = Image.new("RGBA", (ICON * k, ICON * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(picture)
    box = lambda x0, y0, x1, y1: [x0 * k, y0 * k, x1 * k, y1 * k]
    line = lambda points, color, width: d.line([(x * k, y * k) for x, y in points], fill=color, width=width * k)

    def sun(cx, cy, r):
        for i in range(8):
            a = math.pi * i / 4
            line([(cx + math.cos(a) * r * 1.35, cy + math.sin(a) * r * 1.35), (cx + math.cos(a) * r * 1.8, cy + math.sin(a) * r * 1.8)], (255, 205, 60, 255), 6)
        d.ellipse(box(cx - r, cy - r, cx + r, cy + r), fill=(255, 205, 60, 255))

    def cloud(dy, color):
        d.ellipse(box(14, 46 + dy, 58, 90 + dy), fill=color)
        d.ellipse(box(34, 24 + dy, 86, 76 + dy), fill=color)
        d.ellipse(box(64, 44 + dy, 108, 90 + dy), fill=color)
        d.rectangle(box(36, 66 + dy, 88, 90 + dy), fill=color)

    light, dark = (225, 232, 242, 255), (150, 164, 186, 255)
    if kind == "sun":
        sun(60, 60, 28)
    elif kind == "partly":
        sun(78, 40, 21)
        cloud(10, light)
    elif kind == "cloud":
        cloud(2, light)
    elif kind == "fog":
        cloud(-18, dark)
        for y, x0, x1 in ((84, 16, 96), (98, 30, 106), (112, 20, 86)):
            line([(x0, y), (x1, y)], light, 6)
    else:
        cloud(-16, dark)
        if kind == "rain":
            for x in (36, 60, 84):
                line([(x + 4, 82), (x - 6, 108)], (90, 180, 255, 255), 7)
        elif kind == "snow":
            for x, y in ((34, 88), (60, 104), (86, 88)):
                for i in range(3):
                    a = math.pi * i / 3
                    line([(x - math.cos(a) * 10, y - math.sin(a) * 10), (x + math.cos(a) * 10, y + math.sin(a) * 10)], (255, 255, 255, 255), 3)
        else:
            d.polygon([(x * k, y * k) for x, y in ((64, 68), (42, 96), (58, 96), (50, 118), (82, 86), (64, 86), (76, 68))], fill=(255, 205, 60, 255))
    return picture.resize((ICON, ICON), Image.LANCZOS)


def tab_icon(kind):
    """Pictogrammes des onglets (20 px), en blanc : la couleur est choisie à l'affichage."""
    k, size, white = 4, 20, (255, 255, 255, 255)
    picture = Image.new("RGBA", (size * k, size * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(picture)
    p = lambda points: [(x * k, y * k) for x, y in points]
    line = lambda points: d.line(p(points), fill=white, width=2 * k, joint="curve")
    ring = lambda x0, y0, x1, y1: d.ellipse(p([(x0, y0), (x1, y1)]), outline=white, width=2 * k)
    if kind == "home":
        line([(2, 10), (10, 3), (18, 10)])
        line([(5, 9), (5, 17), (15, 17), (15, 9)])
    elif kind == "agenda":
        d.rounded_rectangle(p([(2, 4), (18, 18)]), radius=2 * k, outline=white, width=2 * k)
        line([(2, 9), (18, 9)])
        line([(7, 2), (7, 5)])
        line([(13, 2), (13, 5)])
    elif kind == "check":
        ring(2, 2, 18, 18)
        line([(6, 10), (9, 13), (14, 7)])
    elif kind == "cart":
        line([(1, 3), (4, 3), (6, 13), (15, 13), (18, 6), (5, 6)])
        ring(5, 15, 9, 19)
        ring(12, 15, 16, 19)
    elif kind == "weather":
        # Nuage : forme pleine, puis le même creusé de 2 px.
        def cloud(grow, fill):
            for cx, cy, r in ((6.5, 12.5, 4.5), (11, 8.5, 5.5), (15, 12.5, 3.8)):
                d.ellipse(p([(cx - r + grow, cy - r + grow), (cx + r - grow, cy + r - grow)]), fill=fill)
            d.rectangle(p([(6.5 + (grow and 1), 11 if grow else 12), (15 - (grow and 1), 17 - grow)]), fill=fill)
        cloud(0, white)
        cloud(2, (0, 0, 0, 0))
    elif kind == "todo":
        line([(2, 5), (4, 7), (7, 3)])
        line([(10, 5), (18, 5)])
        line([(2, 11), (4, 13), (7, 9)])
        line([(10, 11), (18, 11)])
        d.rounded_rectangle(p([(2.5, 15), (6.5, 19)]), radius=1 * k, outline=white, width=int(1.5 * k))
        line([(10, 17), (18, 17)])
    else:
        for x in (4, 10, 16):
            d.ellipse(p([(x - 2, 8), (x + 2, 12)]), fill=white)
    return picture.resize((size, size), Image.LANCZOS)


# Poses des étapes de routine (thème par défaut) : 128 px et 16 couleurs, la flash de la C6 est presque pleine.
# « sleep » et les versions 96 px (accueil de la T-HMI) ne sont utilisées que par les cartes tactiles : le reste est éliminé à l'édition de liens.
POSES = ("wake", "eat", "teeth", "bath", "pyjama", "sleep")
POSE_SIZE = 128
POSE_SMALL = 96


def main_poses():
    chunks, total = [], 0
    for who in ("fox", "rabbit"):
        for pose in POSES:
            picture = Image.open(MASCOTS / "kids" / f"{who}-{pose}.webp").convert("RGBA").resize((POSE_SIZE, POSE_SIZE), Image.LANCZOS)
            text, size = encode(f"{who}-{pose}", picture, 16)
            chunks.append(text)
            total += size
            small = picture.resize((POSE_SMALL, POSE_SMALL), Image.LANCZOS)
            text, size = encode(f"{who}-{pose}-s", small, 16)
            chunks.append(text)
            total += size
    target = HERE.parent / "src" / "images_poses.h"
    target.write_text("// Généré par « python3 tools/gen_images.py poses » : ne pas modifier à la main.\n#pragma once\n#include \"draw.h\"\n\n" + "\n".join(chunks))
    print(f"{len(chunks)} poses, {total} octets")


def main_tabs():
    """Ajoute les pictogrammes d'onglets absents d'images.h sans toucher au reste (les mascottes ont changé de dossier depuis)."""
    target = HERE.parent / "src" / "images.h"
    text = target.read_text()
    added = 0
    for kind in ("weather", "todo"):
        if f"img_tab_{kind}" in text:
            continue
        chunk, size = encode(f"tab-{kind}", tab_icon(kind))
        text = text.rstrip("\n") + "\n\n" + chunk
        added += size
    target.write_text(text if text.endswith("\n") else text + "\n")
    print(f"pictogrammes ajoutés : {added} octets")


def main_wide():
    """Icônes du ciel en 64 px pour l'ONX3248G035 (480x320) ; fichier à part, donc absent des autres cartes."""
    chunks, total = [], 0
    for kind in SKIES:
        text, size = encode(f"sky64-{kind}", weather_icon(kind).resize((64, 64), Image.LANCZOS), 32)
        chunks.append(text)
        total += size
    target = HERE.parent / "src" / "images_wide.h"
    target.write_text("// Généré par « python3 tools/gen_images.py wide » : ne pas modifier à la main.\n#pragma once\n#include \"draw.h\"\n\n" + "\n".join(chunks))
    print(f"{len(chunks)} icônes, {total} octets")


MONO_POSES = ["content", "bravo", "think", "comfort", "wake", "eat", "teeth", "bath", "pyjama", "sleep"]


def mono_picture(picture, size, threshold=110):
    """Silhouette blanche sur fond noir (écran OLED 1 bit) : pixels clairs allumés, contours et fond éteints."""
    from PIL import ImageOps
    alpha = picture.getchannel("A").point(lambda a: 255 if a > 40 else 0)
    picture = picture.crop(alpha.getbbox())
    picture.thumbnail((size, size), Image.LANCZOS)
    grey = ImageOps.autocontrast(picture.convert("L"))
    lit = grey.point(lambda v: 255 if v > threshold else 0)
    shape = picture.getchannel("A").point(lambda a: 255 if a > 128 else 0)
    lit = Image.composite(lit, Image.new("L", lit.size, 0), shape)
    canvas = Image.new("L", (size, size), 0)
    canvas.paste(lit, ((size - lit.width) // 2, (size - lit.height) // 2))
    return canvas


def encode_mono(name, picture):
    """Deux couleurs : 0 transparent (éteint), 1 blanc (allumé). Même format que les autres images (palette + RLE)."""
    data = rle(bytes(1 if v else 0 for v in picture.tobytes()))
    ident = name.replace("-", "_")
    return (f"static const uint16_t {ident}_palette[] = {{0x0000, 0xffff}};\n"
            f"static const uint8_t {ident}_alpha[] = {{0, 255}};\n"
            f"static const uint8_t {ident}_data[] = {{\n{array([str(b) for b in data], 24)}}};\n"
            f"static const HpImage img_{ident} = {{{picture.width}, {picture.height}, {ident}_palette, {ident}_alpha, {ident}_data, {len(data)}}};\n"), len(data)


def main_mono():
    """Écran OLED 128x64 (ESP32-C3) : mascottes en 48 px et ciel en 24 px, en 1 bit ; fichier à part (images_mono.h)."""
    chunks, total = [], 0
    for who in ("fox", "rabbit"):
        for pose in MONO_POSES:
            picture = Image.open(MASCOTS / "kids" / f"{who}-{pose}.webp").convert("RGBA")
            text, size = encode_mono(f"mono-{who}-{pose}", mono_picture(picture, 48))
            chunks.append(text)
            total += size
    for kind in SKIES:
        text, size = encode_mono(f"mono-sky-{kind}", mono_picture(weather_icon(kind).convert("RGBA"), 24, 60))
        chunks.append(text)
        total += size
    target = HERE.parent / "src" / "images_mono.h"
    target.write_text("// Généré par « python3 tools/gen_images.py mono » : ne pas modifier à la main.\n#pragma once\n#include \"draw.h\"\n\n" + "\n".join(chunks))
    print(f"{len(chunks)} images 1 bit, {total} octets")


def main():
    chunks, total = [], 0
    for name in NAMES:
        picture = Image.open(MASCOTS / f"{name}.webp").convert("RGBA").resize((SIZE, SIZE), Image.LANCZOS)
        text, size = encode(name, picture)
        chunks.append(text)
        total += size
    for kind in SKIES:
        text, size = encode(f"sky-{kind}", weather_icon(kind))
        chunks.append(text)
        total += size
    # Tableau de bord des écrans tactiles : mascottes et ciel en plus petit, pictogrammes des onglets.
    small = [(f"{who}-small", Image.open(MASCOTS / f"{who}-content.webp").convert("RGBA").resize((96, 96), Image.LANCZOS)) for who in ("fox", "rabbit")]
    small += [(f"mini-{kind}", weather_icon(kind).resize((32, 32), Image.LANCZOS)) for kind in SKIES]
    small += [(f"tab-{kind}", tab_icon(kind)) for kind in ("home", "agenda", "check", "cart", "more", "weather", "todo")]
    for name, picture in small:
        text, size = encode(name, picture)
        chunks.append(text)
        total += size
    target = HERE.parent / "src" / "images.h"
    target.write_text("// Généré par tools/gen_images.py : ne pas modifier à la main.\n#pragma once\n#include \"draw.h\"\n\n" + "\n".join(chunks))
    print(f"{len(NAMES) + len(SKIES) + len(small)} images, {total} octets")


if __name__ == "__main__":
    import sys
    main_mono() if sys.argv[1:] == ["mono"] else main_poses() if sys.argv[1:] == ["poses"] else main_tabs() if sys.argv[1:] == ["tabs"] else main_wide() if sys.argv[1:] == ["wide"] else main()
