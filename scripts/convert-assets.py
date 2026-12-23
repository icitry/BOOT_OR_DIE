#!/usr/bin/env python3
from collections.abc import Iterator, Sequence
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    raise SystemExit("Install the build dependencies with bash scripts/bootstrap.sh")

PROJECT_ROOT = Path(__file__).resolve().parents[1]
ASSETS = PROJECT_ROOT / "assets"
GENERATED = PROJECT_ROOT / "generated"

TEXTURES = ("wall_1", "wall_2", "door")
SPRITES = (
    "weak", "medium", "boss", "health", "ammo", "projectile", "boss_projectile"
)
ART_SIZE = 32
GUN_SIZE = (46, 39)
LOGO_LIMIT = (240, 240)


def load_pixels(path: Path, size: tuple[int, int], opaque: bool) -> list[int]:
    with Image.open(path) as image:
        if image.format != "PNG" or image.size != size:
            raise ValueError(f"{path.name} must be a {size[0]}x{size[1]} PNG")

        pixels = image.convert("RGBA").get_flattened_data()

    if opaque and any(alpha != 255 for _, _, _, alpha in pixels):
        raise ValueError(f"{path.name} must be fully opaque")

    if not any(alpha for _, _, _, alpha in pixels):
        raise ValueError(f"{path.name} is entirely transparent")

    return [
        int.from_bytes(bytes((alpha, red, green, blue)), "big") if alpha else 0
        for red, green, blue, alpha in pixels
    ]


def load_indexed_art(
    assets: Path, names: Sequence[str], *, opaque: bool
) -> dict[str, list[int]]:
    return {
        name: load_pixels(assets / f"{name}.png", (ART_SIZE, ART_SIZE), opaque=opaque)
        for name in names
    }


def load_logo(path: Path) -> tuple[tuple[int, int], list[int]]:
    with Image.open(path) as original:
        if original.format != "PNG":
            raise ValueError(f"{path.name} must be a PNG")

        logo = original.convert("RGBA")

    if not logo.getbbox():
        raise ValueError(f"{path.name} is entirely transparent")

    logo.thumbnail(LOGO_LIMIT, Image.Resampling.LANCZOS)
    background = Image.new("RGB", logo.size)
    background.paste(logo, mask=logo.getchannel("A"))

    pixels = [
        int.from_bytes(bytes(rgb), "big") for rgb in background.get_flattened_data()
    ]
    return logo.size, pixels


def pixel_rows(pixels: Sequence[int], indent: str) -> Iterator[str]:
    for start in range(0, len(pixels), 8):
        row = ", ".join(f"0x{value:08x}" for value in pixels[start : start + 8])
        yield f"{indent}{row},"


def indexed_table(
    images: dict[str, list[int]], surface: str, symbol: str
) -> list[str]:
    lines = [f"static const uint32_t {symbol}[][{ART_SIZE * ART_SIZE}] = {{"]

    for name, pixels in images.items():
        lines.append(f"    [{name.upper()}_{surface}] = {{")
        lines.extend(pixel_rows(pixels, "        "))
        lines.append("    },")

    lines.append("};")
    return lines


def image_array(
    name: str, size: tuple[int, int], pixels: Sequence[int]
) -> list[str]:
    width, height = size
    symbol = name.upper()

    return [
        f"enum {{ {symbol}_WIDTH = {width}, {symbol}_HEIGHT = {height} }};",
        f"static const uint32_t {name}_pixels[{symbol}_WIDTH * {symbol}_HEIGHT] = {{",
        *pixel_rows(pixels, "    "),
        "};",
    ]


def c_header(name: str, lines: Sequence[str], *, art: bool = False) -> bytes:
    guard = f"BOD_{Path(name).stem.upper()}_H"
    includes = ["#include <stdint.h>"]

    if art:
        includes.extend(["", '#include "../view/art.h"'])

    header = [
        f"#ifndef {guard}",
        f"#define {guard}",
        "",
        *includes,
        "",
        *lines,
        "",
        "#endif",
        "",
    ]
    return "\n".join(header).encode("utf-8")


def compile_assets(assets: Path, output: Path) -> None:
    walls = load_indexed_art(assets, TEXTURES, opaque=True)
    sprites = load_indexed_art(assets, SPRITES, opaque=False)
    gun = load_pixels(assets / "gun.png", GUN_SIZE, opaque=False)
    logo_size, logo = load_logo(assets / "win_logo.png")

    headers = {
        "wall_pixels.h": indexed_table(walls, "TEXTURE", "wall_pixels"),
        "sprite_pixels.h": indexed_table(sprites, "SPRITE", "sprite_pixels"),
        "gun_pixels.h": image_array("gun", GUN_SIZE, gun),
        "win_logo_pixels.h": image_array("win_logo", logo_size, logo),
    }

    output.mkdir(parents=True, exist_ok=True)

    for name, lines in headers.items():
        path = output / name
        content = c_header(name, lines, art=name in ("wall_pixels.h", "sprite_pixels.h"))

        if path.exists() and path.read_bytes() == content:
            continue

        path.write_bytes(content)


def main() -> None:
    try:
        compile_assets(ASSETS, GENERATED)
    except (ValueError, OSError) as error:
        raise SystemExit(str(error))


if __name__ == "__main__":
    main()
