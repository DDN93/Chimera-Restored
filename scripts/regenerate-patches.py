#!/usr/bin/env python3
"""Developer-only sealing after code review: isolated staging, never modifies source trees.

This is deliberately not called by the update or build scripts. The audited constants
in finalize-manifest.py must be manually reviewed before porting to a new upstream SHA.
"""
# SPDX-License-Identifier: GPL-3.0-only
import argparse
import hashlib
import importlib.util
import json
import pathlib
import shutil
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
OPTIONAL_ASSET_REMOVALS = {'fonts/Interstate-Bold.otf', 'fonts/InterstateCompressed-Bold.otf'}
PATCH_PATHS = ('.', *(f':(exclude){p}' for p in sorted(OPTIONAL_ASSET_REMOVALS)))


def command(*args, cwd=None):
    result = subprocess.run([str(x) for x in args], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode:
        raise SystemExit(result.stderr.decode(errors='replace') or result.stdout.decode(errors='replace'))
    return result.stdout


def files(source):
    result = {}
    for path in source.rglob('*'):
        name = path.relative_to(source)
        if '.git' in name.parts:
            continue
        if path.is_symlink():
            raise SystemExit('Refusing source symlink: '+str(path))
        if path.is_file():
            result[name.as_posix()] = path
    return result


def overlay(source, destination):
    source_files = files(source)
    present = files(destination)
    removed = set(present) - set(source_files)
    if removed - OPTIONAL_ASSET_REMOVALS:
        raise SystemExit('Source deletions require explicit review/support: '+', '.join(sorted(removed - OPTIONAL_ASSET_REMOVALS)))
    for name in removed:
        (destination/name).unlink()
    for name, path in source_files.items():
        target = destination/name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)
    return source_files


def snapshot(source):
    return [{'path': name, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()}
            for name, path in sorted(files(source).items())]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--upstream-repository', required=True, help='Existing local official Chimera Git clone')
    ap.add_argument('--previous-source', type=pathlib.Path, required=True, help='Exact Text Calibration 0.1.0 candidate source archive')
    ap.add_argument('--work-directory', type=pathlib.Path, required=True, help='NEW isolated staging directory')
    ap.add_argument('--source', type=pathlib.Path, default=ROOT/'source/chimera')
    ns = ap.parse_args()
    if ns.work_directory.exists():
        raise SystemExit('Staging directory must not exist; no existing work is overwritten.')
    spec = importlib.util.spec_from_file_location('seal', ROOT/'scripts/finalize-manifest.py')
    seal = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(seal)
    if any((ns.source/p).exists() for p in OPTIONAL_ASSET_REMOVALS):
        raise SystemExit('Both optional Interstate font binaries must be omitted from the final source snapshot.')
    ns.work_directory.mkdir(parents=True)
    combined = ns.work_directory/'combined'
    delta = ns.work_directory/'text-delta'
    for repo in (combined, delta):
        command('git', 'clone', '--no-hardlinks', '--no-checkout', ns.upstream_repository, repo)
        command('git', '-C', repo, '-c', 'core.autocrlf=false', 'checkout', '--detach', seal.BASE)
        command('git', '-C', repo, 'config', 'core.autocrlf', 'false')
    overlay(ns.source.resolve(), combined)
    command('git', '-C', combined, 'add', '-N', '.')
    patch = command('git', '-C', combined, 'diff', '--binary', 'HEAD', '--', *PATCH_PATHS)
    patches = ROOT/'patches'
    patches.mkdir(exist_ok=True)
    combined_patch = patches/'chimera-map-fallback.patch'
    combined_patch.write_bytes(patch)
    command('python3', ROOT/'scripts/finalize-manifest.py', '--source', combined, '--patch', combined_patch)

    # Index holds the exact prior fallback; working tree holds the combined result.
    old = overlay(ns.previous_source.resolve(), delta)
    command('git', '-C', delta, 'add', '-A')
    new = overlay(ns.source.resolve(), delta)
    additions = sorted(set(new) - set(old))
    if additions:
        command('git', '-C', delta, 'add', '-N', '--', *additions)
    delta_patch = command('git', '-C', delta, 'diff', '--binary', '--', *PATCH_PATHS)
    if not delta_patch or b'diff --git ' not in delta_patch:
        raise SystemExit('Empty text extension patch; refusing to seal.')
    delta_path = patches/'chimera-text-calibration.patch'
    delta_path.write_bytes(delta_patch)
    manifest = {
        'schema_version': 1,
        'kind': 'exact-previous-fallback-snapshot',
        'base_commit': seal.BASE,
        'previous_candidate': 'Chimera Text Calibration 0.1.0 Candidate (includes fallback); exact source bytes required',
        'patch': {'path': delta_path.relative_to(ROOT).as_posix(), 'sha256': hashlib.sha256(delta_patch).hexdigest()},
        'deleted_files': [{'path': p, 'sha256': hashlib.sha256(old[p].read_bytes()).hexdigest()} for p in sorted(set(old)-set(new))],
        'source_files': snapshot(ns.previous_source.resolve()),
        'result_files': snapshot(ns.source.resolve()),
        'policy': 'Apply ONLY to the complete Text Calibration 0.1.0 source snapshot. This delta does not include official later commits and is not an independent DLL.',
    }
    (ROOT/'text-extension-manifest.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')
    print('Sealed combined official-base patch and isolated previous-fallback text delta.')
    print('Next run verify-source.py, patch guard tests, host tests and Windows/Halo validation. No binary was built or installed.')


if __name__ == '__main__':
    main()
