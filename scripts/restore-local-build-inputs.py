#!/usr/bin/env python3
"""Copy reviewed build inputs from an existing authorized local snapshot."""

# SPDX-License-Identifier: GPL-3.0-only
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inside(root, relative):
    path = root / relative
    if not path.resolve().is_relative_to(root):
        raise SystemExit(f'Linked path leaves its permitted root: {relative}')
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('local_snapshot', type=Path, help='Root of the matching local Chimera-Restored source snapshot')
    parser.add_argument('--check-only', action='store_true', help='Validate inputs without copying them')
    args = parser.parse_args()
    origin = args.local_snapshot.resolve(strict=True)
    checkout = Path(__file__).resolve().parents[1]
    if not origin.is_dir() or origin == checkout:
        raise SystemExit('Specify a separate directory containing the reviewed local build inputs.')
    manifest = json.loads((checkout / 'local-build-inputs.json').read_text(encoding='utf-8'))
    pending = []
    for entry in manifest['files']:
        value = entry['path']
        relative = PurePosixPath(value)
        if relative.is_absolute() or '..' in relative.parts or '\\' in value or ':' in value:
            raise SystemExit(f'Unsafe input path: {value}')
        source = inside(origin, relative)
        dest = inside(checkout, relative)
        if not source.is_file() or source.is_symlink() or sha256(source) != entry['sha256']:
            raise SystemExit(f'Missing or mismatched local input: {value}')
        if dest.exists():
            if not dest.is_file() or dest.is_symlink() or sha256(dest) != entry['sha256']:
                raise SystemExit(f'Existing file differs, refusing overwrite: {value}')
        else:
            pending.append((source, dest))
    if not args.check_only:
        for source, dest in pending:
            dest.parent.mkdir(parents=True, exist_ok=True)
            with source.open('rb') as input_file, dest.open('xb') as output_file:
                shutil.copyfileobj(input_file, output_file)
            if sha256(source) != sha256(dest):
                raise SystemExit(f'Copied file failed verification: {dest.relative_to(checkout)}')
    print(f"Verified {len(manifest['files'])} local build inputs.")
    if args.check_only:
        print(f'{len(pending)} inputs would be copied.')
    else:
        print(f'Copied {len(pending)} inputs. Keep these files outside Git commits.')


if __name__ == '__main__':
    main()
