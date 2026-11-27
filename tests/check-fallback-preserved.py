#!/usr/bin/env python3
"""Development check only: the original downloader remains byte-identical.

This does not prove in-game compatibility. Runtime interactions still require Halo.
"""
import hashlib
import json
import pathlib
import sys


def main():
    root = pathlib.Path(__file__).resolve().parents[1]
    manifest = json.loads((root / "tests/fallback-baseline-sha256.json").read_text())
    expected = manifest["files"]
    actual_names = set()
    for directory in manifest["protected_directories"]:
        actual_names.update(
            p.relative_to(root).as_posix()
            for p in (root / directory).rglob("*") if p.is_file()
        )
    errors = []
    for name in sorted(set(expected) | actual_names):
        if name not in expected:
            errors.append(f"unexpected file: {name}")
        elif name not in actual_names:
            errors.append(f"missing file: {name}")
        elif hashlib.sha256((root / name).read_bytes()).hexdigest() != expected[name]:
            errors.append(f"changed file: {name}")
    for error in errors:
        print("FAIL " + error)
    if errors:
        return 1
    print(f"PASS {len(expected)} fallback/map-loading files match the previous candidate byte for byte")
    print("Source preservation check only; Windows/Halo regression tests were not run.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
