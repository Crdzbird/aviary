#!/usr/bin/env python3
"""Compares the engine of a published release with the one in this checkout.

Both are the files their packages ship. One program, built once against the C
interface, runs with each in turn; every figure is the best of the rounds, so a
burst of load elsewhere costs a round and not the result.

Usage: compare.py [--from aviary_dart-v1.1.1] [--rounds 5] [--engine path]
"""
import argparse
import os
import pathlib
import platform
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
NATIVE = "bridge/bindings/dart/native"
MAC = platform.system() == "Darwin"
ARCH = "arm64" if platform.machine() in ("arm64", "aarch64") else "x64"
FOLDER = f"{'darwin' if MAC else 'linux'}-{ARCH}"
LIBRARY = "libaviary_c.dylib" if MAC else "libaviary_c.so"
SEARCH_PATH = "DYLD_LIBRARY_PATH" if MAC else "LD_LIBRARY_PATH"
TO_MICROSECONDS = {"us": 1.0, "ms": 1000.0, "s": 1e6}


def git(*arguments):
    return subprocess.run(["git", *arguments], cwd=ROOT, check=True, capture_output=True).stdout


def build(source, work):
    program = work / source.stem
    subprocess.run(["c++", "-std=c++20", "-O2", "-I", ROOT / "bridge", source, "-L", work / "new",
                    "-laviary_c", "-o", program], check=True)
    return program


def measure(program, engine):
    """The figures one run prints, keyed by path, work and unit."""
    text = subprocess.run([program], env={**os.environ, SEARCH_PATH: str(engine)}, check=True,
                          capture_output=True, text=True).stdout
    for line in text.splitlines():
        if "\t" in line:
            path, work, value, unit = line.split("\t")
            yield (path, work, unit), float(value)
            continue
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        if len(cells) == 6 and cells[5].endswith("/s"):
            value, unit = cells[4].split()
            yield (cells[0], cells[1], "us"), float(value) * TO_MICROSECONDS[unit]


def shown(value, unit):
    if unit != "us":
        return f"{value:.1f} {unit}"
    if value >= 1000:
        return f"{value / 1000:.2f} ms"
    return f"{value:.2f} us" if value < 10 else f"{value:.1f} us"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--from", dest="tag", default="aviary_dart-v1.1.1")
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--engine", type=pathlib.Path, default=ROOT / NATIVE / FOLDER / LIBRARY)
    options = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        work = pathlib.Path(folder)
        for name, content in (("old", git("show", f"{options.tag}:{NATIVE}/{FOLDER}/{LIBRARY}")),
                              ("new", options.engine.read_bytes())):
            (work / name).mkdir()
            (work / name / LIBRARY).write_bytes(content)
        programs = [build(ROOT / "tools/bench_paths.cpp", work),
                    build(ROOT / "benchmarks/releases/bench_scale.cpp", work)]
        best = {"old": {}, "new": {}}
        for _ in range(options.rounds):
            for program in programs:
                for name, figures in best.items():
                    for key, value in measure(program, work / name):
                        figures[key] = min(value, figures.get(key, value))
    print(f"| Path | Work | {options.tag.split('-v')[-1]} | {(ROOT / 'VERSION').read_text().strip()} | Old / new |")
    print("|---|---|---|---|---|")
    for key, old in best["old"].items():
        path, work, unit = key
        new = best["new"][key]
        print(f"| {path} | {work} | {shown(old, unit)} | {shown(new, unit)} | {old / new:.2f} |")


if __name__ == "__main__":
    main()
