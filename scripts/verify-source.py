#!/usr/bin/env python3
"""Build-time only: verify the complete audited source snapshot before rebuilding."""
# SPDX-License-Identifier: GPL-3.0-only
import argparse
import hashlib
import json
import pathlib
import sys


def main():
    root = pathlib.Path(__file__).resolve().parents[1]
    ap = argparse.ArgumentParser()
    ap.add_argument('--source', type=pathlib.Path, default=root/'source/chimera')
    ap.add_argument('--manifest', type=pathlib.Path, default=root/'compatibility-manifest.json')
    ap.add_argument('--section', choices=('source_files', 'result_files'), default='source_files')
    ns = ap.parse_args()
    m = json.loads(ns.manifest.read_text(encoding='utf-8'))
    files = m.get(ns.section)
    if m.get('schema_version') != 1 or not isinstance(files, list) or not files:
        raise SystemExit('FAIL: complete source snapshot guard missing; review and seal before building.')
    base = ns.source.resolve()
    expected = {}
    for entry in files:
        name = entry['path']
        path = pathlib.PurePosixPath(name)
        if path.is_absolute() or '..' in path.parts or '\\' in name or ':' in name or name in expected:
            raise SystemExit('FAIL: unsafe or duplicated source manifest path.')
        expected[name] = entry['sha256']
    actual = {p.relative_to(base).as_posix(): p for p in base.rglob('*')
              if p.is_file() and '.git' not in p.relative_to(base).parts}
    errors = []
    for name in sorted(set(expected) | set(actual)):
        if name not in expected:
            errors.append('unexpected source file: '+name)
        elif name not in actual:
            errors.append('missing source file: '+name)
        elif actual[name].is_symlink() or hashlib.sha256(actual[name].read_bytes()).hexdigest() != expected[name]:
            errors.append('changed source file: '+name)
    if errors:
        for error in errors:
            print('FAIL: '+error)
        print('No approved build: manually review, update the patch and regenerate the manifest before rebuilding.')
        return 1
    print(f'PASS: {len(expected)} source files match the delivered SHA256 snapshot. Runtime compatibility still requires Halo tests.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
