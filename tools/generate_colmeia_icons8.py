#!/usr/bin/env python3
"""Materializa as máscaras locais da Colmeia com os PNGs iOS Glyph creditados a Icons8."""
import argparse
import hashlib
from decimal import Decimal, Context
from io import BytesIO
import json
import math
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.request import Request, urlopen

from PIL import Image

TOOLS = Path(__file__).resolve().parent
LOCAL = TOOLS.parent / ".local"
MANIFEST = TOOLS / "colmeia_icons8.json"
CANVAS = 34
INK_SIZE = 29  # Enquadramento da prévia aprovada, dentro do disco de 48 px.


def write_if_changed(path, data):
    if path.is_file() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        stage = Path(temp.name)
        try:
            temp.write(data)
            temp.close()
            stage.replace(path)
        finally:
            stage.unlink(missing_ok=True)


def load_png(cache, ident, entry, offline):
    path = cache / f"{ident}.png"
    expected = entry["sha256"]
    if path.is_file():
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() == expected:
            return data
    if offline:
        raise ValueError(f"{path}: PNG ausente ou diferente do SHA-256 aprovado")
    url = f"https://img.icons8.com/ios-glyphs/60/000000/{entry['slug']}.png"
    request = Request(url, headers={"User-Agent": "LumeNano icon build"})
    with urlopen(request, timeout=20) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f"{ident}: o PNG de {url} difere da amostra aprovada")
    write_if_changed(path, data)
    return data


# A prévia usa multiply-add com um único arredondamento (clang/ARM).
# O módulo decimal reproduz a mesma operação nos Pythons anteriores ao 3.13.
def fused(a, b, c):
    return float(Decimal(a).fma(Decimal(b), Decimal(c), context=FMA_CONTEXT))


FMA_CONTEXT = Context(prec=100)
fma = getattr(math, "fma", fused)


def coverage_mask(data):
    with Image.open(BytesIO(data)) as png:
        alpha = png.convert("RGBA").getchannel("A")
    bounds = alpha.point(lambda value: 255 if value > 8 else 0).getbbox()
    if bounds is None:
        raise ValueError("PNG sem silhueta")
    left, top, right, bottom = bounds
    scale = max(right - left, bottom - top) / INK_SIZE
    center_x, center_y = (left + right) / 2, (top + bottom) / 2
    pixels = alpha.load()
    mask = bytearray(CANVAS * CANVAS // 2)
    # Cada pixel do LCD recebe a média de cobertura da área correspondente no PNG.
    for y in range(CANVAS):
        y0 = fma(y - CANVAS / 2, scale, center_y)
        y1 = y0 + scale
        for x in range(CANVAS):
            x0 = fma(x - CANVAS / 2, scale, center_x)
            x1 = x0 + scale
            total = 0.0
            for row in range(max(0, math.floor(y0)), min(alpha.height, math.ceil(y1))):
                dy = min(y1, row + 1) - max(y0, row)
                for col in range(max(0, math.floor(x0)), min(alpha.width, math.ceil(x1))):
                    dx = min(x1, col + 1) - max(x0, col)
                    total = fma(pixels[col, row] * dx, dy, total)
            coverage = min(15, int(total / (scale * scale * 17) + 0.5))
            mask[(y * CANVAS + x) // 2] |= coverage << (0 if x % 2 else 4)
    return mask


def generate(cache, offline):
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    lines = ["// Gerado por tools/generate_colmeia_icons8.py. Arte iOS Glyph por Icons8 (https://icons8.com).",
             f"static_assert(kLadoGlifo == {CANVAS});",
             f"static_assert(icons::emoji::kNumEmojis == {len(manifest)});", "", "namespace {"]
    for ident, entry in manifest.items():
        mask = coverage_mask(load_png(cache, ident, entry, offline))
        lines.append(f"constexpr uint8_t k{ident}[kLadoGlifo * kLadoGlifo / 2] = {{")
        for start in range(0, len(mask), 24):
            lines.append("    " + ", ".join(f"0x{v:02x}" for v in mask[start:start + 24]) + ",")
        lines.append("};")
    lines += ["}", "", "const uint8_t* glifo(icons::emoji::Id id) {", "    switch (id) {"]
    for ident in manifest:
        lines.append(f"    case icons::emoji::Id::{ident}: return k{ident};")
    lines += ["    }", "    return kUnknown;", "}", ""]
    return "\n".join(lines).encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=LOCAL / "icons8",
                        help="Diretório dos PNGs originais, um por identificador.")
    parser.add_argument("--output", type=Path, default=LOCAL / "ColmeiaIcons8.generated.inc",
                        help="Arquivo C++ a incluir no namespace icons::colmeia.")
    parser.add_argument("--offline", action="store_true", help="Usa somente os PNGs do cache.")
    parser.add_argument("--check", action="store_true", help="Confere cache e saída sem escrever ou baixar.")
    args = parser.parse_args()
    try:
        contents = generate(args.cache, args.offline or args.check)
        if args.check:
            if not args.output.is_file() or args.output.read_bytes() != contents:
                parser.exit(1, f"{args.output}: saída ausente ou desatualizada\n")
        else:
            write_if_changed(args.output, contents)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Colmeia Icons8: {error}\n")


if __name__ == "__main__":
    main()
