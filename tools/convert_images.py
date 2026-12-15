#!/usr/bin/env python3
"""
M8AX NerdMiner PC - Conversor De imagenes Del Firmware A Binario Embebido.

Leo Mis Arrays RGB565 Originales:
    src/media/images_320_170.h        (12 imagenes De 320x170)
    src/media/images_bottom_320_70.h  (2 imagenes De 320x70)
Y Genera:
    src/assets/m8ax_images.bin        (RGB565 Little-endian, Concatenado)
    src/assets/images_manifest.hpp    (Enum + offsets/tamanos)

Uso:
    python tools/convert_images.py [ruta_a_la_carpeta_media]

Si No Se Pasa Ruta, Busca ../../analysis/src_0_72o9/src/media (El Arbol
De Trabajo Donde Extraje Mi ZIP) Y Luego ./media.
El .Bin Se Embebe En El .exe Como Recurso De Windows (Ver Assets.rc),
Asi Que El Ejecutable Final No Necesita Ficheros Sueltos.
"""
import os
import re
import struct
import sys

# nombre en el array C -> (ancho, alto, nombre en el enum C++)
WANTED = [
    ("images_320_170.h", [
        ("initScreen", 320, 170, "Init"),
        ("MinerScreen", 320, 170, "Miner"),
        ("setupModeScreen", 320, 170, "Setup"),
        ("minerClockScreen", 320, 170, "MinerClock"),
        ("globalHashScreen", 320, 170, "GlobalHash"),
        ("priceScreen", 320, 170, "Price"),
        ("ImagenM8AX", 320, 170, "ImagenM8AX"),
        ("ImagenFinalPM8AX", 320, 170, "Final"),
        ("CreditosScreen", 320, 170, "Creditos"),
        ("M8AXRelojLunar", 320, 170, "RelojLunar"),
        ("M8AXQuote1", 320, 170, "Quote1"),
        ("M8AXQuote2", 320, 170, "Quote2"),
    ]),
    ("images_bottom_320_70.h", [
        ("bottonPoolScreen", 320, 70, "BottomPool"),
        ("bottonPoolScreen_g", 320, 70, "BottomPoolG"),
    ]),
]


def find_media_dir(argv):
    if len(argv) > 1:
        return argv[1]
    here = os.path.dirname(os.path.abspath(__file__))
    candidates = [
        os.path.join(here, "..", "..", "analysis", "src_0_72o9", "src", "media"),
        os.path.join(here, "..", "media"),
        "media",
    ]
    for cand in candidates:
        if os.path.isfile(os.path.join(cand, "images_320_170.h")):
            return cand
    return candidates[0]


def parse_arrays(path):
    with open(path, "r", encoding="utf-8", errors="ignore") as f:
        text = f.read()
    arrays = {}
    for m in re.finditer(
        r"const unsigned short (\w+)\[[^\]]+\][^{]*\{(.*?)\};", text, re.S
    ):
        arrays[m.group(1)] = [int(v, 16) for v in re.findall(r"0x[0-9a-fA-F]+", m.group(2))]
    return arrays


def main():
    media = find_media_dir(sys.argv)
    here = os.path.dirname(os.path.abspath(__file__))
    assets = os.path.join(here, "..", "src", "assets")
    os.makedirs(assets, exist_ok=True)

    blob = bytearray()
    entries = []
    for filename, wanted in WANTED:
        path = os.path.join(media, filename)
        if not os.path.isfile(path):
            print(f"ERROR: no encuentro {path}")
            return 1
        arrays = parse_arrays(path)
        for c_name, w, h, enum_name in wanted:
            if c_name not in arrays:
                print(f"ERROR: array {c_name} no esta en {filename}")
                return 1
            values = arrays[c_name][: w * h]
            if len(values) < w * h:
                print(f"ERROR: {c_name} tiene {len(values)} pixeles, esperaba {w*h}")
                return 1
            offset = len(blob)
            # RGB565 tal cual esta en el array (verificado: sin swap de bytes
            # los colores salen correctos; el setSwapBytes(true) de TFT_eSPI
            # solo compensa el orden de bytes del bus SPI).
            blob += struct.pack("<%dH" % len(values), *values)
            entries.append((enum_name, c_name, filename, w, h, offset))
            print(f"  {c_name:22s} {w}x{h}  offset {offset}")

    bin_path = os.path.join(assets, "m8ax_images.bin")
    with open(bin_path, "wb") as f:
        f.write(blob)

    manifest_path = os.path.join(assets, "images_manifest.hpp")
    with open(manifest_path, "w", encoding="utf-8") as f:
        f.write("// Generado Por tools/convert_images.py Desde Los Arrays RGB565\n")
        f.write("// originales de M8AX (images_320_170.h + images_bottom_320_70.h).\n")
        f.write("// No editar a mano: regenerar con el script.\n#pragma once\n")
        f.write("#include <cstddef>\n#include <cstdint>\n\nnamespace m8ax {\n\n")
        f.write("enum class Img : int {\n")
        for enum_name, c_name, filename, w, h, offset in entries:
            f.write(f"    {enum_name},  // {c_name} ({filename})\n")
        f.write("    Count\n};\n\n")
        f.write("struct ImageInfo { int width; int height; size_t offset; };\n")
        f.write("static const ImageInfo IMAGE_INFO[] = {\n")
        for enum_name, c_name, filename, w, h, offset in entries:
            f.write(f"    {{{w}, {h}, {offset}}},  // {enum_name}\n")
        f.write("};\n")
        f.write(f"static const size_t IMAGE_BLOB_SIZE = {len(blob)};\n\n")
        f.write("} // namespace m8ax\n")

    print(f"OK: {bin_path} ({len(blob)} bytes, {len(entries)} imagenes)")
    print(f"OK: {manifest_path}")
    return 0

if __name__ == "__main__":
    sys.exit(main())