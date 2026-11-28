#!/usr/bin/env python3
"""Gera as máscaras do seletor de hábitos a partir dos vetores locais (Phosphor Regular 2.1.1 e Lume).

Uso na pasta do firmware: ../.venv/bin/python -I tools/generate_colmeia_phosphor.py [--check]
"""
import argparse
from io import BytesIO
from pathlib import Path
from xml.etree import ElementTree

import resvg_py
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets/icons"
OUT = ROOT / "src/ui/icons"
GLYPH_SIZE = 34
DISK_SIZE = 48

# Cada chave corresponde ao símbolo já resolvido pelo seletor do TickTick.
GLYPHS = {
    "Bullseye": "target", "Droplet": "drop", "Shoe": "sneaker-move",
    "Meditation": "flower-lotus", "Barbell": "barbell", "Coffee": "coffee",
    "Laptop": "laptop", "Microscope": "microscope", "Book": "book-open",
    "Toothbrush": "toothbrush-regular", "Pill": "pill", "Meal": "fork-knife",
    "Bottle": "jar-label", "Sun": "sun", "Brain": "brain", "Calendar": "calendar",
    "Prohibited": "prohibit", "Check": "check-circle", "Seedling": "plant",
    "NoSnacks": "no-snacks", "DailySmile": "smiley", "ClosedNotebook": "book-bookmark",
    "PinkLotus": "flower-lotus", "PlanCalendar": "calendar-check",
    "PositivePerson": "positive-person", "Unknown": "question",
}


def regular_shapes(name):
    root = ElementTree.parse(ASSETS / "phosphor/regular" / f"{name}.svg").getroot()
    return "".join(ElementTree.tostring(child, encoding="unicode") for child in root)


def glyph_svg(name):
    if name == "toothbrush-regular":
        return (ASSETS / "habitos/toothbrush-regular.svg").read_text()
    if name == "positive-person":
        shapes = (f'<g transform="translate(-10 40) scale(.82)">{regular_shapes("user")}</g>'
                  f'<g transform="translate(142 5) scale(.46)">{regular_shapes("arrow-up-right")}</g>')
    elif name == "no-snacks":
        shapes = f"""<defs><mask id="cut" maskUnits="userSpaceOnUse" x="0" y="0" width="256" height="256">
          <rect width="256" height="256" fill="white"/>
          <path d="M39 39 217 217" stroke="black" stroke-width="34" stroke-linecap="round"/>
          </mask></defs><g mask="url(#cut)">{regular_shapes("ice-cream")}</g>
          <path d="M39 39 217 217" fill="none" stroke="currentColor" stroke-width="16" stroke-linecap="round"/>"""
    else:
        shapes = regular_shapes(name)
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">{shapes}</svg>'


def packed_coverage(svg, size):
    pixels = resvg_py.svg_to_bytes(svg_string=svg, width=size * 6, height=size * 6)
    with Image.open(BytesIO(pixels)) as image:
        alpha = image.convert("RGBA").getchannel("A").resize((size, size), Image.Resampling.LANCZOS)
    nibbles = alpha.point([(v * 15 + 127) // 255 for v in range(256)]).tobytes()
    return bytes((high << 4) | low for high, low in zip(nibbles[::2], nibbles[1::2]))


def array_definition(name, values):
    rows = ["    " + ",".join(f"0x{v:02x}" for v in values[i:i + 24]) + ","
            for i in range(0, len(values), 24)]
    return "\n".join([f"const uint8_t {name}[] = {{", *rows, "};"])


def generate():
    banner = "// Gerado por tools/generate_colmeia_phosphor.py. Phosphor Icons 2.1.1 (MIT) e Lume."
    header = f"""{banner}
#pragma once

#include "ui/icons/EmojiSprites.generated.h"

namespace icons::colmeia {{
    // Cobertura alfa de 0 a 15, por linhas. O pixel da esquerda ocupa o nibble alto.
    inline constexpr int kLado = {DISK_SIZE};
    inline constexpr int kLadoGlifo = {GLYPH_SIZE};
    extern const uint8_t kDisco[kLado * kLado / 2];
    const uint8_t* glifo(icons::emoji::Id id);
}}
"""
    disk = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 48 48"><circle cx="24" cy="24" r="23.75"/></svg>'
    lines = [banner, '#include "ui/icons/ColmeiaPhosphor.generated.h"', "", "namespace icons::colmeia {",
             array_definition("kDisco", packed_coverage(disk, DISK_SIZE)), "",
             "#ifdef LUME_COLMEIA_ICONS8", '#include "ColmeiaIcons8.generated.inc"', "#else", "namespace {"]
    arrays = {}
    for ident, name in GLYPHS.items():
        if name not in arrays:
            arrays[name] = f"k{ident}"
            lines.append(array_definition(arrays[name], packed_coverage(glyph_svg(name), GLYPH_SIZE)))
    lines.extend(["}", "", f"static_assert(icons::emoji::kNumEmojis == {len(GLYPHS)});",
                  "const uint8_t* glifo(icons::emoji::Id id) {", "    switch (id) {"])
    for ident, name in GLYPHS.items():
        lines.append(f"    case icons::emoji::Id::{ident}: return {arrays[name]};")
    lines.extend(["    }", "    return kUnknown;", "}", "#endif", "}", ""])
    return {OUT / "ColmeiaPhosphor.generated.h": header, OUT / "ColmeiaPhosphor.generated.cpp": "\n".join(lines)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Confere a saída já salva.")
    args = parser.parse_args()
    files = generate()
    if args.check:
        for path, contents in files.items():
            if not path.is_file() or path.read_text() != contents:
                parser.exit(1, f"{path.name} desatualizado. Rode o gerador.\n")
        print("Máscaras da Colmeia conferidas.")
    else:
        for path, contents in files.items():
            path.write_text(contents)


if __name__ == "__main__":
    main()
