#!/usr/bin/env python3
"""Build-time only: seal an already reviewed patch and the source compatibility guards.

Before invoking, record new source files with git add -N in source/chimera, then
use regenerate-patches.py to write the patch (excluding the optional font removals). This program
never stages, patches, builds or installs files. It refuses an empty patch.
"""
# SPDX-License-Identifier: GPL-3.0-only
import argparse
import hashlib
import json
import pathlib
import subprocess

ROOT = pathlib.Path(__file__).resolve().parent.parent
BASE = 'f8859e01e6f4608a5138b20299dea064038a7473'
REFERENCE = 'f874e8c05226d5524ad895085b47ea903335a5d4'
AUDITED_MASTER = '2f3e8f7964273e1d8ee6f0a82745b27b55387c0d'
DELETED_OPTIONAL_ASSETS = ('fonts/Interstate-Bold.otf', 'fonts/InterstateCompressed-Bold.otf')
PATCH_PATHS = ('.', *(f':(exclude){p}' for p in DELETED_OPTIONAL_ASSETS))
GUARDS = [
    'CMakeLists.txt', 'dependencies.cmake',
    *DELETED_OPTIONAL_ASSETS,
    'src/chimera/chimera.cmake', 'src/chimera/chimera.cpp',
    'src/chimera/chimera.hpp', 'src/chimera/halo_data/map.hpp',
    'src/chimera/map_loading/map_loading.cpp',
    'src/chimera/map_loading/map_loading.hpp',
    'src/chimera/map_loading/fast_load.cpp',
    'src/chimera/event/game_loop.cpp', 'src/chimera/event/game_loop.hpp',
    'src/map_downloader/map_downloader.cpp',
    'src/map_downloader/map_downloader.hpp',
    'src/map_downloader/map_downloader.cmake',
    'src/monolith/monolith.c', 'src/monolith/monolith.cmake',
    'src/chimera/output/draw_text.cpp', 'src/chimera/output/draw_text.hpp',
    'src/chimera/halo_data/hud_fonts.cpp', 'src/chimera/halo_data/hud_fonts.S',
    'src/chimera/fix/bitmap_formats.cpp', 'src/chimera/halo_data/bitmaps.hpp', 'src/chimera/halo_data/tag.cpp',
    'src/chimera/fix/widescreen_fix.cpp', 'src/chimera/fix/widescreen_fix.hpp',
    'src/chimera/halo_data/keyboard.cpp', 'src/chimera/halo_data/keyboard.hpp',
    'src/chimera/halo_data/controls.cpp', 'src/chimera/halo_data/controls.hpp',
    'src/chimera/halo_data/resolution.cpp', 'src/chimera/halo_data/resolution.hpp',
    'src/chimera/halo_data/pause.cpp', 'src/chimera/halo_data/pause.hpp',
    'src/chimera/halo_data/tag.hpp', 'src/chimera/halo_data/map.cpp',
    'src/chimera/event/frame.cpp', 'src/chimera/event/frame.hpp',
    'src/chimera/event/d3d9_end_scene.cpp', 'src/chimera/event/d3d9_end_scene.hpp',
    'src/chimera/event/d3d9_reset.cpp', 'src/chimera/event/d3d9_reset.hpp',
    'src/chimera/config/config.cpp', 'src/chimera/version.cmake',
    'src/chimera/signature/signature.cpp', 'src/chimera/signature/signature.hpp',
    'src/chimera/signature/hook.cpp', 'src/chimera/signature/hook.hpp',
]
def git(source, *args):
    return subprocess.check_output(['git', '-C', str(source), *args])
def sha(data):
    return hashlib.sha256(data).hexdigest()
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--source', type=pathlib.Path, default=ROOT/'source/chimera')
    ap.add_argument('--patch', type=pathlib.Path, default=ROOT/'patches/chimera-map-fallback.patch')
    ns = ap.parse_args()
    if git(ns.source, 'rev-parse', 'HEAD').decode().strip() != BASE:
        raise SystemExit('Refusing unaudited source base; review and deliberately update guards first.')
    patch = ns.patch.read_bytes()
    if not patch or b'diff --git ' not in patch:
        raise SystemExit('Missing or empty source patch.')
    actual_diff = git(ns.source, 'diff', '--binary', 'HEAD', '--', *PATCH_PATHS)
    if patch != actual_diff:
        raise SystemExit('Patch does not byte-match current source diff; regenerate it after final changes.')
    changed = git(ns.source, 'diff', '--name-only', 'HEAD').decode().splitlines()
    deleted = [p for p in changed if not (ns.source/p).is_file()]
    if not set(deleted).issubset(DELETED_OPTIONAL_ASSETS):
        raise SystemExit('Unapproved source deletion; only the two optional Interstate font assets may be removed.')
    if set(deleted) != set(DELETED_OPTIONAL_ASSETS):
        raise SystemExit('Both optional Interstate font binaries must be omitted; modified or retained assets cannot be sealed for this distribution.')
    # Binary deletion hunks contain reverse bytes. Keep proprietary font data out
    # of the patch entirely; exact preimages/absence are guarded in the manifest.
    if any(('diff --git a/'+p+' ').encode() in patch for p in DELETED_OPTIONAL_ASSETS):
        raise SystemExit('Optional proprietary font bytes must not be present in patch hunks.')
    changed = [p for p in changed if p not in deleted]
    unknown = git(ns.source, 'ls-files', '--others', '--exclude-standard').decode().strip()
    if unknown:
        raise SystemExit('Untracked source files are omitted from patch; review and git add -N them first:\n'+unknown)
    data = {
        'schema_version': 1,
        'base_commit': BASE,
        'audited_master_commit': AUDITED_MASTER,
        'provider_reference_commit': REFERENCE,
        'base_tag': '1.0.0r1326',
        'base_files': [{'path': p, 'sha256': sha(git(ns.source, 'show', BASE+':'+p))} for p in GUARDS],
        'patch': {'path': ns.patch.resolve().relative_to(ROOT).as_posix(), 'sha256': sha(patch)},
        'deleted_files': [{'path': p, 'sha256': sha(git(ns.source, 'show', BASE+':'+p))} for p in deleted],
        'patched_files': [{'path': p, 'sha256': sha((ns.source/p).read_bytes())} for p in changed],
        'policy': 'A different upstream SHA always requires manual review. Unchanged guarded files alone do not authorize a build or establish runtime compatibility.',
    }
    # Seal all shipped source bytes, including unchanged upstream source. This permits
    # archive rebuild checks without .git and guards new calibration modules as well.
    names = sorted(set(git(ns.source, 'ls-files', '-z').decode().rstrip('\0').split('\0')))
    data['source_files'] = [{'path': p, 'sha256': sha((ns.source/p).read_bytes())} for p in names if p not in deleted]
    data['source_tree_policy'] = 'Packaged builds require the exact delivered source snapshot. No unknown or changed source files are accepted.'
    out = ROOT/'compatibility-manifest.json'
    out.write_text(json.dumps(data, indent=2)+'\n', encoding='utf-8')
    print(out)
if __name__ == '__main__': main()
