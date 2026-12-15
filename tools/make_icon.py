#!/usr/bin/env python3
"""
M8AX NerdMiner PC - Genera El Icono Del Programa (src/assets/m8ax.ico)
Desde Mis Imagenes Originales Ya Embebidas En
src/assets/m8ax_images.bin (Ver tools/convert_images.py).

Fuente Por Defecto: El Logo M8AX Blanco Sobre Negro De La Esquina
Superior Izquierda De initScreen (La Pantalla De Arranque Del
Firmware). Es El Que Mejor Se Lee En Tamanos Pequenos (16x16 De La
Bandeja / Barra De Tareas): La ImagenM8AX Del Minero Con El Pico Es
Muy Oscura Y A 16 Px Se Vuelve Una Mancha. Si Prefiero El
Minero, Regenero Con:  python tools/make_icon.py --fuente minero
(Recorte Cuadrado Centrado De ImagenM8AX, Con Un Empujon De Brillo).

El Logo Se Recorta Y Se Centra Sobre Un Cuadrado Negro (Su Propio
Fondo, No Desentona), Se Amplia A 256x256 Y Se Guarda Un .ico
Multi-tamano: 16, 24, 32, 48, 64, 128 Y 256. El .ico Se Embebe En
El .exe Como Recurso ICON id 1 (Ver src/assets/assets.rc), Asi Que
Es El Icono Del Ejecutable, La Ventana, La Barra De Tareas Y La
Bandeja Del Sistema.

Requiere Pillow:  pip install pillow
Uso:  python tools/make_icon.py [--fuente Logo|minero]
"""
import os
import re
import struct
import sys

from PIL import Image, ImageEnhance, ImageFilter

W, H = 320, 170  # todas las imagenes 320x170 del manifiesto


def load_image(bin_path, manifest_path, enum_name):
    """Lee una imagen RGB565 del .bin usando el offset del manifiesto."""
    with open(manifest_path, "r", encoding="utf-8") as f:
        manifest = f.read()
    m = re.search(r"\{%d, %d, (\d+)\},\s*// %s\b" % (W, H, enum_name),
                  manifest)
    if not m:
        raise SystemExit(f"ERROR: {enum_name} no esta en {manifest_path}")
    offset = int(m.group(1))
    with open(bin_path, "rb") as f:
        f.seek(offset)
        raw = f.read(W * H * 2)
    if len(raw) < W * H * 2:
        raise SystemExit(f"ERROR: {bin_path} truncado en {enum_name}")
    px = struct.unpack("<%dH" % (W * H), raw)
    img = Image.new("RGB", (W, H))
    img.putdata([(((v >> 11) & 31) * 255 // 31,
                  ((v >> 5) & 63) * 255 // 63,
                  (v & 31) * 255 // 31) for v in px])
    return img


def icon_from_logo(assets):
    # Logo M8AX de initScreen: letras M/8/A/X en las esquinas y el
    # simbolo en el centro, sobre negro. El logo ocupa x=8..100,
    # y=1..88; recorte con margen sin pillar el texto de la derecha
    # (x>=102) ni el chip de abajo (y>=90), centrado sobre un
    # cuadrado negro (el fondo propio del logo).
    img = load_image(os.path.join(assets, "m8ax_images.bin"),
                     os.path.join(assets, "images_manifest.hpp"), "Init")
    logo = img.crop((4, 0, 102, 90))
    side = max(logo.size)
    square = Image.new("RGB", (side, side), (0, 0, 0))
    square.paste(logo, ((side - logo.width) // 2,
                        (side - logo.height) // 2))
    return square


def icon_from_miner(assets):
    # ImagenM8AX: el minero con el pico, recorte cuadrado centrado
    # (170x170 del centro de 320x170) y brillo subido porque el
    # original es muy oscuro para un icono.
    img = load_image(os.path.join(assets, "m8ax_images.bin"),
                     os.path.join(assets, "images_manifest.hpp"),
                     "ImagenM8AX")
    left = (W - H) // 2
    square = img.crop((left, 0, left + H, H))
    square = ImageEnhance.Brightness(square).enhance(1.3)
    square = ImageEnhance.Color(square).enhance(1.1)
    return square


def main(argv):
    fuente = "logo"
    if "--fuente" in argv:
        i = argv.index("--fuente")
        if i + 1 >= len(argv) or argv[i + 1] not in ("logo", "minero"):
            print("Uso: python tools/make_icon.py [--fuente logo|minero]")
            return 1
        fuente = argv[i + 1]

    here = os.path.dirname(os.path.abspath(__file__))
    assets = os.path.join(here, "..", "src", "assets")
    square = icon_from_logo(assets) if fuente == "logo" \
        else icon_from_miner(assets)

    # Base 256x256 (el mayor tamano del .ico): ampliado suave desde el
    # original y un pelin de enfoque para que las letras no se laven.
    base = square.resize((256, 256), Image.LANCZOS)
    base = base.filter(ImageFilter.UnsharpMask(radius=2, percent=60,
                                               threshold=2))
    ico_path = os.path.join(assets, "m8ax.ico")
    sizes = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64),
             (128, 128), (256, 256)]
    base.save(ico_path, format="ICO", sizes=sizes)
    print(f"OK: {ico_path} ({os.path.getsize(ico_path)} bytes, fuente "
          f"{fuente}, tamanos {[s[0] for s in sizes]})")
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv))