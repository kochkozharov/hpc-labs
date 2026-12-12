import argparse
import base64
import csv
import math
import struct
import subprocess
import zlib
from pathlib import Path


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def render(grid):
    n = len(grid)
    palette = [(35, 18, 78), (71, 52, 141), (40, 121, 142),
               (48, 170, 124), (168, 214, 75), (252, 231, 43)]
    pixels = bytearray()
    for row in reversed(grid):
        pixels.append(0)
        for temp in row:
            pos = min(1, max(0, temp / 100)) * (len(palette) - 1)
            index = min(int(pos), len(palette) - 2)
            for low, high in zip(palette[index], palette[index + 1]):
                pixels.append(round(low + (high - low) * (pos - index)))
    header = struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(pixels)) + chunk(b'IEND', b'')
    data = base64.b64encode(png).decode()
    stops = ''.join(f'<stop offset="{i/5}" stop-color="rgb{rgb}"/>' for i, rgb in enumerate(palette))
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="510" height="420" font-family="Arial" font-size="16"><rect width="510" height="420" fill="white"/><defs><linearGradient id="t" x2="0" y1="1" y2="0">{stops}</linearGradient></defs>',
             f'<image x="48" y="24" width="342" height="342" xlink:href="data:image/png;base64,{data}"/>',
             '<rect x="414" y="24" width="16" height="342" fill="url(#t)"/>']
    for i in range(6):
        parts.append(f'<text x="438" y="{371-342*i/5}">{20*i}</text>')
    for i, label in enumerate(['0', '0,5', '1']):
        parts.append(f'<text x="{48+171*i}" y="388" text-anchor="middle">{label}</text>')
        parts.append(f'<text x="39" y="{371-171*i}" text-anchor="end">{label}</text>')
    parts.append('<text x="218" y="413">x</text><text x="8" y="193">y</text><text x="414" y="17">T, °C</text></svg>')
    return ''.join(parts)


def main():
    parser = argparse.ArgumentParser(description="Тепловая карта из CSV программы heat (шкала 0–100 °C)")
    parser.add_argument("csv", type=Path)
    parser.add_argument("output", type=Path, help="Файл .svg, .png или .pdf")
    args = parser.parse_args()
    with args.csv.open(newline="") as file:
        grid = [list(map(float, row)) for row in csv.reader(file)]
    if not grid or any(len(row) != len(grid) or not all(map(math.isfinite, row)) for row in grid):
        parser.error("Нужна квадратная матрица конечных температур")
    fmt = args.output.suffix.lower()[1:]
    if fmt not in ("svg", "png", "pdf"):
        parser.error("Поддерживаются .svg, .png и .pdf")
    svg = render(grid)
    if fmt == "svg":
        args.output.write_text(svg, encoding="utf-8")
    else:
        subprocess.run(["rsvg-convert", "-f", fmt, "-o", str(args.output)], input=svg.encode(), check=True)


if __name__ == "__main__":
    main()
