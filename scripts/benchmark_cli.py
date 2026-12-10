"""Measure the complete CLI: open and parse CSV, calculate, write and publish a file."""

import argparse
import datetime as dt
import math
from pathlib import Path
import statistics
import subprocess
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli", type=Path, help="path to the Release build of quantlab_cli")
    parser.add_argument("--rows", type=int, default=65_536)
    parser.add_argument("--runs", type=int, default=5)
    args = parser.parse_args()
    cli = args.cli.resolve()
    start = dt.date(2000, 1, 1)
    if not cli.is_file() or not (3 <= args.rows <= (dt.date.max - start).days + 1):
        parser.error("provide a built executable and between 3 rows and the calendar date limit")
    if args.runs < 1:
        parser.error("--runs must be positive")

    with tempfile.TemporaryDirectory(prefix="quantlab-bench-") as directory:
        source = Path(directory) / "prices.csv"
        result = Path(directory) / "indicators.csv"
        with source.open("w", encoding="utf-8", newline="") as file:
            file.write("date,close\n")
            for i in range(args.rows):
                day = start + dt.timedelta(days=i)
                file.write(f"{day},{100 + 2 * math.sin(i / 50):.9f}\n")
        command = [str(cli), "--csv", str(source), "--periods", "365",
                   "--max-gap-days", "1", "--out", str(result)]
        subprocess.run(command, check=True)  # warm up and create the report
        timings = []
        for _ in range(args.runs):
            before = time.perf_counter()
            subprocess.run(command, check=True)
            timings.append(time.perf_counter() - before)
        with result.open("rb") as file:
            if sum(1 for _ in file) != args.rows + 1:
                raise RuntimeError("unexpected number of output rows")
    median = statistics.median(timings)
    print(f"{args.rows:,} rows, {args.runs} runs: median {median:.3f} s, "
          f"{args.rows / median:,.0f} rows/s (end-to-end, temporary file, no fsync)")


if __name__ == "__main__":
    main()
