#!/usr/bin/env python3
"""Vérifie que firmware.bin tient dans l'emplacement OTA (app0) de la carte, avec une marge.

La ligne « Flash: ... % » de PlatformIO ne compte pas tout (le .bin est plus gros de plusieurs dizaines de Ko) :
c'est la taille du fichier qu'il faut comparer à la partition, sinon la puce reboote en boucle après le flash.
Usage : tools/check_firmware_size.py <env PlatformIO>, ex. waveshare-c6
"""
import pathlib
import sys

MARGIN = 8 * 1024  # marge minimale exigée

root = pathlib.Path(__file__).resolve().parent.parent / "platform" / "central"
env = sys.argv[1]
binary = root / ".pio" / "build" / env / "firmware.bin"
table = root / "boards" / env.replace("-", "_").replace("lilygo_t_hmi", "lilygo_thmi") / "partitions.csv"
slot = None
for line in table.read_text().splitlines():
    cells = [c.strip() for c in line.split(",")]
    if cells and cells[0] == "app0":
        slot = int(cells[4], 0)
if slot is None:
    sys.exit(f"app0 introuvable dans {table}")
size = binary.stat().st_size
left = slot - size
print(f"{env} : firmware.bin {size} octets, emplacement {slot}, reste {left} ({size * 100 / slot:.1f} %)")
if left < MARGIN:
    sys.exit(f"ERREUR : il reste moins de {MARGIN} octets (ou c'est trop gros) : la centrale ne démarrerait pas.")
