"""Render QuantLab's sample CSV to SVG with the Python standard library."""

import argparse
import csv
import html
import math
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with args.input.open(encoding="utf-8-sig", newline="") as source:
        reader = csv.DictReader(source)
        rows = list(reader)
        if not rows or not {"date", "close", "sma", "ema"} <= set(reader.fieldnames or ()):
            parser.error("expected a nonempty QuantLab output with date, close, sma and ema")
    keys = ("close", "sma", "ema")
    colors = ("#1e3a8a", "#047857", "#b45309")
    series = [[(i, float(row[k])) for i, row in enumerate(rows) if row[k]]
              for k in keys]
    values = [value for line in series for _, value in line]
    if not series[0] or not all(math.isfinite(value) for value in values):
        parser.error("expected finite prices")
    low, high = min(values), max(values)
    pad = (high - low) * 0.05 or 1
    low -= pad
    high += pad

    def x(i):
        return 84 + 662 * i / max(1, len(rows) - 1)

    def y(value):
        return 294 - 210 * (value - low) / (high - low)

    svg = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="780" height="360" viewBox="0 0 780 360"'
        ' role="img" aria-labelledby="title description">',
        '<title id="title">QuantLab sample: closing price, SMA and EMA</title>',
        '<desc id="description">Synthetic daily prices with trailing moving averages;'
        ' missing warm-up values are not plotted.</desc>',
        '<rect width="780" height="360" rx="12" fill="#ffffff"/>',
        '<g font-family="system-ui,sans-serif" fill="#172554">',
        '<text x="84" y="34" font-size="21">QuantLab · Synthetic daily closing prices</text>',
    ]
    for j in range(5):
        value = low + (high - low) * j / 4
        py = y(value)
        svg.append(f'<path d="M84 {py:.2f}H746" stroke="#e2e8f0"/>')
        svg.append(f'<text x="74" y="{py+4:.2f}" text-anchor="end" font-size="12">{value:.3g}</text>')
    for i, (name, color, line) in enumerate(zip(keys, colors, series)):
        points = " ".join(f"{x(index):.2f},{y(value):.2f}" for index, value in line)
        svg.append(f'<polyline points="{points}" fill="none" stroke="{color}"'
                   ' stroke-width="2.5" stroke-linejoin="round"/>')
        for index, value in line:
            svg.append(f'<circle cx="{x(index):.2f}" cy="{y(value):.2f}" r="2.5" fill="{color}"/>')
        lx = 84 + 115 * i
        svg.append(f'<path d="M{lx} 59h20" stroke="{color}" stroke-width="3"/>')
        svg.append(f'<text x="{lx+27}" y="64" font-size="13">{name.upper()}</text>')
    for i in sorted({0, len(rows) // 2, len(rows) - 1}):
        label = html.escape(rows[i]["date"])
        svg.append(f'<text x="{x(i):.2f}" y="321" text-anchor="middle" font-size="12">{label}</text>')
    svg += ['</g>', '</svg>']
    args.output.write_text("\n".join(svg) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
