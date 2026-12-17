from pathlib import Path

from PIL import Image, ImageOps


DEFAULT_PHOTO = Path(__file__).resolve().parent / "assets" / "golden-retriever.jpg"


def read_grayscale(path):
    with Image.open(path) as source:
        return ImageOps.exif_transpose(source).convert("L")


def resize_width(image, width):
    height = max(1, round(image.height * width / image.width))
    return image.resize((width, height), Image.Resampling.LANCZOS)
