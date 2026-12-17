import argparse
from collections import defaultdict
import csv
from pathlib import Path
from statistics import median

from matplotlib.figure import Figure
from matplotlib.ticker import MaxNLocator


def main():
    parser = argparse.ArgumentParser(description="График ускорения по CSV замеров")
    parser.add_argument("csv", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    times = defaultdict(lambda: defaultdict(list))
    with args.csv.open(newline="") as stream:
        for row in csv.DictReader(stream):
            config = (int(row["width"]), int(row["height"]), float(row["sigma"]), int(row["radius"]))
            times[config][int(row["ranks"])].append(float(row["seconds"]))
    if not times or any(1 not in group for group in times.values()):
        parser.error("Нужен замер на одном процессе для каждой конфигурации")

    figure = Figure(figsize=(4.8 * len(times), 3.6), layout="constrained")
    for axes, (config, group) in zip(figure.subplots(1, len(times), squeeze=False)[0],
                                     sorted(times.items())):
        width, height, sigma, radius = config
        ranks = sorted(group)
        medians = [median(group[p]) for p in ranks]
        speedup = [medians[0] / value for value in medians]
        axes.axhline(1, color="#8c9ca8", lw=1, ls="--")
        axes.plot(ranks, speedup, color="#007F79", marker="o", lw=2, ms=4)
        axes.set(title=f"{width} × {height}, σ = {sigma:g}, r = {radius}",
                 xlabel="Число MPI-процессов", ylabel="Ускорение $S_p$",
                 xticks=ranks, ylim=(0, max(1, max(speedup)) * 1.12))
        axes.yaxis.set_major_locator(MaxNLocator(5))
        axes.grid(axis="y", alpha=0.25)
        axes.set_axisbelow(True)
        print(f"{width}x{height}, sigma={sigma:g}, radius={radius}")
        for p, elapsed, factor in zip(ranks, medians, speedup):
            print(f"{p:2d}  {elapsed:.9f} s  {factor:.4f}x")
    figure.savefig(args.output)


if __name__ == "__main__":
    main()
