#!/usr/bin/env python3
"""Rapport de taille d'un firmware : qui occupe la flash ? (lit firmware.map produit par PlatformIO)

Usage : tools/size_report.py <env PlatformIO> [nombre de lignes]     ex. waveshare-c6 25
Sans fichier map (ou hors CI), rien n'est cassé : le script le dit et s'arrête.
Les tailles sont celles des sections d'entrée retenues par l'éditeur de liens (code + données en flash, pas la RAM) :
elles donnent l'ordre de grandeur, pas l'octet près (le .bin ajoute en-têtes et alignements).
"""
import collections
import os
import pathlib
import re
import sys

RAM_ONLY = (".bss", ".noinit", "COMMON", ".dram0.bss", ".tbss", ".heap", ".stack")
ADDRESS = re.compile(r"^\s+(?:(\S+)\s+)?(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S.*)$")
SECTION_ONLY = re.compile(r"^ (\.\S+|COMMON)\s*$")


def owner(path: str) -> str:
    """Archive de bibliothèque, ou fichier du projet."""
    match = re.search(r"([^/\\]+\.a)\(", path)
    if match:
        return match.group(1)
    if "/src/" in path or "/boards/" in path:
        return "projet : " + path.split("/.pio/build/")[-1].split("/", 1)[-1].replace(".o", "")
    return os.path.basename(path)


def parse(text: str):
    entries = []  # (section, taille, chemin)
    pending = None
    started = False
    for line in text.splitlines():
        if line.startswith("Linker script and memory map"):
            started = True
            continue
        if not started:
            continue
        only = SECTION_ONLY.match(line)
        if only:
            pending = only.group(1)
            continue
        match = ADDRESS.match(line)
        if not match:
            pending = None
            continue
        name, address, size, path = match.groups()
        if int(address, 16) < 0x1000:
            continue  # sections de débogage ou d'attributs : adresse 0, jamais flashées
        section = name or pending
        pending = None
        if not section or not section.startswith((".", "COMMON")) or section.startswith((".debug", ".riscv", ".comment")):
            continue
        if section.startswith(RAM_ONLY) or ".bss" in section or section.startswith(".noinit"):
            continue
        if "." not in os.path.basename(path.split("(")[0]) and "(" not in path:
            continue  # lignes de définition de symboles, pas d'objet
        entries.append((section, int(size, 16), path))
    return entries


def kind(section: str) -> str:
    if section.startswith((".text", ".iram", ".literal", ".flash.text", ".init", ".fini")):
        return "code"
    if section.startswith((".rodata", ".flash.rodata", ".eh_frame", ".gcc_except_table", ".srodata")):
        return "données en lecture seule"
    return "autres données"


def main():
    env = sys.argv[1]
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 25
    path = pathlib.Path(__file__).resolve().parent.parent / "platform" / "central" / ".pio" / "build" / env / "firmware.map"
    if not path.exists():
        print(f"{env} : pas de firmware.map ({path}), rien à rapporter.")
        return
    entries = parse(path.read_text(errors="replace"))
    total = sum(size for _s, size, _p in entries)
    by_owner = collections.Counter()
    by_kind = collections.Counter()
    by_symbol = collections.Counter()
    for section, size, file in entries:
        by_owner[owner(file)] += size
        by_kind[kind(section)] += size
        by_symbol[section] += size
    lines = [f"### Taille de {env} : {total} octets en flash (hors en-têtes)", "", "| Par nature | octets |", "|---|---:|"]
    lines += [f"| {k} | {v} |" for k, v in by_kind.most_common()]
    lines += ["", f"| {count} plus gros propriétaires | octets |", "|---|---:|"]
    lines += [f"| {k} | {v} |" for k, v in by_owner.most_common(count)]
    lines += ["", f"| {count} plus gros symboles ou sections | octets |", "|---|---:|"]
    lines += [f"| `{k[:90]}` | {v} |" for k, v in by_symbol.most_common(count)]
    report = "\n".join(lines)
    print(report)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a") as handle:
            handle.write(report + "\n\n")


if __name__ == "__main__":
    main()
