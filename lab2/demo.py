import argparse
from pathlib import Path

import numpy as np
from matplotlib.figure import Figure
from PIL import Image

from image_input import read_grayscale, resize_width


def compare(source, filtered, output):
    figure = Figure(figsize=(10.5, 3.4), layout="constrained")
    for axes, path, title in zip(figure.subplots(1, 2), (source, filtered),
                                 ("Исходное изображение", "После фильтрации")):
        with Image.open(path) as image:
            axes.imshow(np.asarray(image), cmap="gray", vmin=0, vmax=255,
                        interpolation="nearest")
        axes.set_title(title, fontsize=15, color="#182F42")
        axes.set_axis_off()
    figure.savefig(output, dpi=160)


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    convert = commands.add_parser("convert", help="Преобразовать изображение в полутоновый P5 PGM")
    convert.add_argument("input", type=Path)
    convert.add_argument("output", type=Path)
    convert.add_argument("--width", type=int, help="Новая ширина с сохранением пропорций")
    export = commands.add_parser("export", help="Сохранить отфильтрованный PGM в выходном формате")
    export.add_argument("input", type=Path)
    export.add_argument("output", type=Path)
    plot = commands.add_parser("compare")
    for name in ("input", "filtered", "output"):
        plot.add_argument(name, type=Path)
    args = parser.parse_args()
    if args.command == "convert":
        if args.width is not None and args.width < 1:
            parser.error("Ширина должна быть положительной")
        try:
            image = read_grayscale(args.input)
            if args.width is not None:
                image = resize_width(image, args.width)
            image.save(args.output, format="PPM")
        except OSError as error:
            parser.error(str(error))
    elif args.command == "export":
        try:
            with Image.open(args.input) as image:
                image.save(args.output)
        except (OSError, ValueError) as error:
            parser.error(str(error))
    else:
        compare(args.input, args.filtered, args.output)


if __name__ == "__main__":
    main()
