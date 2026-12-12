import argparse
from pathlib import Path

import numpy as np
from matplotlib.figure import Figure


def main():
    parser = argparse.ArgumentParser(description="Тепловая карта из CSV программы heat")
    parser.add_argument("csv", type=Path)
    parser.add_argument("output", type=Path, help="Файл .svg, .png или .pdf")
    args = parser.parse_args()
    if args.output.suffix.lower() not in (".pdf", ".png", ".svg"):
        parser.error("Поддерживаются .svg, .png и .pdf")

    grid = np.loadtxt(args.csv, delimiter=",", ndmin=2)
    if not grid.size or grid.shape[0] != grid.shape[1] or not np.isfinite(grid).all():
        parser.error("Нужна квадратная матрица конечных температур")

    figure = Figure(figsize=(5.1, 4.2), layout="constrained")
    axes = figure.subplots()
    image = axes.imshow(grid, origin="lower", extent=(0, 1, 0, 1),
                        interpolation="nearest", cmap="viridis", vmin=0, vmax=100)
    axes.set(xlabel="x", ylabel="y", xticks=[0, 0.5, 1], yticks=[0, 0.5, 1])
    figure.colorbar(image, ax=axes, label="T, °C")
    figure.savefig(args.output, dpi=180)


if __name__ == "__main__":
    main()
