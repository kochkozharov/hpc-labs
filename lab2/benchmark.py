import argparse
import csv
from pathlib import Path
import random
import subprocess
import sys
import tempfile

from image_input import DEFAULT_PHOTO, read_grayscale, resize_width


def main():
    parser = argparse.ArgumentParser(description="Замер времени фильтрации на разных числах процессов MPI")
    parser.add_argument("executable", type=Path)
    parser.add_argument("--image", type=Path, default=DEFAULT_PHOTO,
                        help="Исходная фотография (по умолчанию золотистый ретривер из assets)")
    parser.add_argument("--sizes", type=int, nargs="+", default=[256, 4096],
                        help="Ширины фотографии после масштабирования с сохранением пропорций")
    parser.add_argument("--ranks", type=int, nargs="+", default=list(range(1, 11)))
    parser.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args()
    if min(args.ranks) < 1 or min(args.sizes) < max(args.ranks) or args.repeats < 1:
        parser.error("Требуется 1 ≤ число процессов ≤ ширина изображения и хотя бы один повтор")
    try:
        photo = read_grayscale(args.image)
    except OSError as error:
        parser.error(str(error))

    writer = csv.DictWriter(sys.stdout, lineterminator="\n",
                            fieldnames=["image", "repeat", "width", "height", "ranks",
                                        "sigma", "radius", "seconds"])
    writer.writeheader()
    executable = str(args.executable.resolve())
    order_rng = random.Random(42)
    with tempfile.TemporaryDirectory() as directory:
        for width in args.sizes:
            image = Path(directory) / "input.pgm"
            resize_width(photo, width).save(image, format="PPM")
            for repeat in range(1, args.repeats + 1):
                order = args.ranks.copy()
                order_rng.shuffle(order)
                for ranks in order:
                    run = subprocess.run(
                        ["mpiexec", "-n", str(ranks), executable,
                         str(image), "-", "3", "9"],
                        check=True, stdout=subprocess.PIPE, text=True,
                    )
                    row = dict(item.split("=") for item in run.stdout.split())
                    writer.writerow(dict(image=args.image.name, repeat=repeat, **row))
                    sys.stdout.flush()


if __name__ == "__main__":
    main()
