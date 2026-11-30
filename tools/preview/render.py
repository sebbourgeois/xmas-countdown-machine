#!/usr/bin/env python3
"""Render the firmware's screens to PNG files on a PC, without any hardware.

Compiles src/screens.cpp and src/scenery.cpp together with Adafruit GFX against
a tiny Arduino stand-in, runs it for each panel size and converts the result
to PNG.

    python tools/preview/render.py                 # 800x480 and 400x300
    python tools/preview/render.py --size 480x800  # portrait 7.5"

Needs Pillow, the project libraries (run `pio pkg install` or any build once)
and a C++17 compiler: g++ or clang++ on PATH, or `pip install ziglang`.
"""

from __future__ import annotations

import argparse
import importlib.util
import logging
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

LOG = logging.getLogger("preview")
ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
GFX_DIR = ROOT / ".pio" / "libdeps" / "esp32" / "Adafruit GFX Library"
DEFAULT_SIZES = ["800x480", "400x300"]
TIMEOUT_S = 300


def find_compiler() -> list[str] | None:
    """Return the command prefix of a usable C++ compiler, or None."""
    for name in ("g++", "clang++"):
        path = shutil.which(name)
        if path:
            return [path]
    if importlib.util.find_spec("ziglang"):
        return [sys.executable, "-m", "ziglang", "c++"]
    return None


def parse_size(text: str) -> tuple[int, int]:
    width, separator, height = text.lower().partition("x")
    if not separator or not width.isdigit() or not height.isdigit():
        raise argparse.ArgumentTypeError(f"expected WIDTHxHEIGHT, got {text!r}")
    return int(width), int(height)


def build(compiler: list[str], binary: Path) -> None:
    command = [
        *compiler, "-std=c++17", "-O1", "-DARDUINO=10800",
        f"-I{HERE / 'arduino_stub'}", f"-I{GFX_DIR}", f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}",
        str(HERE / "preview.cpp"), str(ROOT / "src" / "screens.cpp"), str(ROOT / "src" / "scenery.cpp"),
        str(GFX_DIR / "Adafruit_GFX.cpp"),
        "-o", str(binary),
    ]
    LOG.info("compiling preview")
    subprocess.run(command, check=True, timeout=TIMEOUT_S)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--size", type=parse_size, action="append", metavar="WIDTHxHEIGHT",
                        help=f"panel size, repeatable (default: {' and '.join(DEFAULT_SIZES)})")
    parser.add_argument("--out", type=Path, default=ROOT / ".pio" / "preview",
                        help="output directory (default: .pio/preview)")
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(levelname)s: %(message)s")

    if not GFX_DIR.is_dir():
        LOG.error("Adafruit GFX not found in %s; run `pio pkg install` first", GFX_DIR)
        return 1
    compiler = find_compiler()
    if compiler is None:
        LOG.error("no C++ compiler found: install g++ or clang++, or `pip install ziglang`")
        return 1

    sizes = args.size or [parse_size(size) for size in DEFAULT_SIZES]
    args.out.mkdir(parents=True, exist_ok=True)
    binary = args.out / ("preview.exe" if sys.platform == "win32" else "preview")
    try:
        build(compiler, binary)
        for width, height in sizes:
            subprocess.run([str(binary), str(args.out), str(width), str(height), f"{width}x{height}"],
                           check=True, timeout=TIMEOUT_S)
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired, OSError) as error:
        LOG.error("preview failed: %s", error)
        return 1

    for ppm in sorted(args.out.glob("*.ppm")):
        with Image.open(ppm) as image:
            image.save(ppm.with_suffix(".png"))
        ppm.unlink()
        LOG.info("wrote %s", ppm.with_suffix(".png"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
