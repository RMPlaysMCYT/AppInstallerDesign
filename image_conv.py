"""Convert the two branding PNGs beside this script into Windows ICO files."""
from pathlib import Path
import sys

try:
    from PIL import Image, ImageOps
except ImportError:
    raise SystemExit(
        "Pillow is missing from this Python environment.\n"
        "Run from the project root:\n"
        "  uv run --no-project --python 3.12 --with Pillow .\\image_conv.py\n"
        "Or install Pillow into your project virtual environment."
    )

ROOT = Path(__file__).resolve().parent
SIZES = [(n, n) for n in (16, 24, 32, 48, 64, 128, 256)]

def convert(name):
    source = ROOT / f"{name}.png"
    output = ROOT / f"{name}.ico"
    if not source.is_file():
        raise FileNotFoundError(f"Cannot find {source}")
    with Image.open(source) as image:
        if min(image.size) < 256:
            print(f"Warning: {source.name} is small ({image.size}); "
                  "a larger original will look sharper.")
        # Preserve aspect ratio and use transparent padding, not stretching.
        canvas = ImageOps.pad(
            image.convert("RGBA"), (256, 256),
            method=Image.Resampling.LANCZOS, color=(0, 0, 0, 0)
        )
        canvas.save(output, format="ICO", sizes=SIZES)
    with Image.open(output) as icon:
        if set(icon.ico.sizes()) != set(SIZES):
            raise ValueError(f"Unexpected icon sizes in {output}")
    print(f"Created: {output}")

if __name__ == "__main__":
    try:
        for name in ("Installer", "Uninstaller"):
            convert(name)
    except (OSError, ValueError) as error:
        raise SystemExit(f"Icon conversion failed: {error}")
