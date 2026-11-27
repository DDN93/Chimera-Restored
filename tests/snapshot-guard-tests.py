#!/usr/bin/env python3
"""Host-only source snapshot and previous-fallback delta guards, using isolated copies."""
# SPDX-License-Identifier: GPL-3.0-only
import argparse
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys


def snapshot(root):
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in root.rglob('*') if p.is_file() and '.git' not in p.relative_to(root).parts}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--pwsh', default='pwsh')
    ap.add_argument('--package', type=pathlib.Path, default=pathlib.Path(__file__).resolve().parents[1])
    ap.add_argument('--previous-source', type=pathlib.Path, required=True)
    ap.add_argument('--work-dir', type=pathlib.Path, required=True)
    ns = ap.parse_args()
    package = ns.package.resolve()
    work = ns.work_dir.resolve()
    if work.exists():
        raise SystemExit('Use a new isolated --work-dir; existing fixtures are never overwritten.')
    work.mkdir(parents=True)
    pwsh = str(pathlib.Path(ns.pwsh).resolve()) if '/' in ns.pwsh else ns.pwsh
    manifest_path = package/'compatibility-manifest.json'
    manifest = json.loads(manifest_path.read_text())
    extension_path = package/'text-extension-manifest.json'
    extension = json.loads(extension_path.read_text())
    source = work/'combined-source'
    previous = work/'previous-fallback'
    shutil.copytree(package/'source/chimera', source, ignore=shutil.ignore_patterns('.git'))
    shutil.copytree(ns.previous_source.resolve(), previous, ignore=shutil.ignore_patterns('.git'))
    results = []

    def check(name, args, success, message):
        result = subprocess.run([str(x) for x in args], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (work/(name+'.log')).write_text(result.stdout+'\nExit code: '+str(result.returncode)+'\n')
        passed = (result.returncode == 0) == success and message in result.stdout
        results.append({'test': name, 'passed': passed, 'exit_code': result.returncode,
                        'expected_success': success, 'expected_message': message})
        print(('PASS ' if passed else 'FAIL ')+name)
        if not passed:
            print(result.stdout)
        return passed

    def verify(name, success, message, custom_manifest=None):
        return check(name, [sys.executable, package/'scripts/verify-source.py', '--source', source,
                           '--manifest', custom_manifest or manifest_path], success, message)

    check_path = source/manifest['source_files'][0]['path']
    original = check_path.read_bytes()
    before = snapshot(source)
    verify('snapshot-exact-source', True, 'source files match')
    check_path.write_bytes(original+b'\nfixture unexpected source edit\n')
    verify('snapshot-altered-source-refused', False, 'changed source file')
    check_path.write_bytes(original)
    check_path.unlink()
    verify('snapshot-missing-source-refused', False, 'missing source file')
    check_path.write_bytes(original)
    extra = source/'fixture-unknown.cpp'
    extra.write_text('// unknown source is not approved\n')
    verify('snapshot-extra-source-refused', False, 'unexpected source file')
    extra.unlink()
    if snapshot(source) != before:
        raise AssertionError('Source verifier fixture was not restored')
    fixture = work/'manifests'
    fixture.mkdir()
    bad_manifest = json.loads(json.dumps(manifest))
    bad_manifest['source_files'][0]['path'] = '../outside'
    unsafe_path = fixture/'unsafe-source-path.json'
    unsafe_path.write_text(json.dumps(bad_manifest))
    verify('snapshot-unsafe-manifest-refused', False, 'unsafe or duplicated', unsafe_path)
    bad_manifest = json.loads(json.dumps(manifest))
    bad_manifest['source_files'].append(bad_manifest['source_files'][0])
    duplicate_path = fixture/'duplicate-source-path.json'
    duplicate_path.write_text(json.dumps(bad_manifest))
    verify('snapshot-duplicate-manifest-refused', False, 'unsafe or duplicated', duplicate_path)

    def delta(name, success, message, custom_manifest=None, check_only=False):
        args = [pwsh, '-NoProfile', '-File', package/'scripts/apply-text-patch.ps1',
                '-SourceDir', previous, '-Manifest', custom_manifest or extension_path]
        if check_only:
            args.append('-CheckOnly')
        return check(name, args, success, message)

    deleted = extension.get('deleted_files', [])
    allowed = {'fonts/Interstate-Bold.otf', 'fonts/InterstateCompressed-Bold.otf'}
    if {x['path'] for x in deleted} != allowed or len(deleted) != 2:
        raise AssertionError('Expected exactly two guarded optional asset removals')
    for entry in deleted:
        if (source/entry['path']).exists():
            raise AssertionError('Removed optional font remains in delivered source')
        for m in (manifest, extension):
            patch_data = (package/m['patch']['path']).read_bytes()
            if any(line.startswith(b'diff --git ') and entry['path'].encode() in line for line in patch_data.splitlines()):
                raise AssertionError('Patch contains binary font deletion data')
    results.append({'test': 'optional-font-removal-scope', 'passed': True,
                    'expected': 'exactly two guarded optional fonts absent from source and patch diff headers'})
    previous_snapshot = snapshot(previous)
    delta('delta-exact-previous-dry-run', True, 'No files changed.', check_only=True)
    if snapshot(previous) != previous_snapshot:
        raise AssertionError('Delta dry-run modified source')
    if any(not (previous/x['path']).is_file() for x in deleted):
        raise AssertionError('Delta dry run deleted optional font')
    for index, entry in enumerate(deleted):
        asset = previous/entry['path']
        asset_bytes = asset.read_bytes()
        asset.write_bytes(asset_bytes+b'fixture unexpected font edit')
        altered_snapshot = snapshot(previous)
        delta(f'delta-optional-font-{index+1}-altered-refused', False, 'Optional asset preimage mismatch')
        if snapshot(previous) != altered_snapshot:
            raise AssertionError('Delta altered-font refusal mutated source')
        asset.unlink()
        missing_snapshot = snapshot(previous)
        delta(f'delta-optional-font-{index+1}-missing-refused', False, 'Optional asset preimage mismatch')
        if snapshot(previous) != missing_snapshot:
            raise AssertionError('Delta missing-font refusal mutated source')
        asset.write_bytes(asset_bytes)
    prior_path = previous/extension['source_files'][0]['path']
    prior_original = prior_path.read_bytes()
    prior_path.write_bytes(prior_original+b'\nfixture previous source mutation\n')
    dirty_snapshot = snapshot(previous)
    delta('delta-altered-previous-refused', False, 'Previous fallback source snapshot mismatch')
    if snapshot(previous) != dirty_snapshot:
        raise AssertionError('Delta source rejection modified source')
    prior_path.write_bytes(prior_original)

    tampered = json.loads(json.dumps(extension))
    patch = (package/extension['patch']['path']).read_bytes()
    fixture_patch = fixture/'delta.patch'
    fixture_patch.write_bytes(patch+b'\n# fixture tampering\n')
    tampered['patch']['path'] = 'delta.patch'
    tampered_path = fixture/'tampered-delta.json'
    tampered_path.write_text(json.dumps(tampered))
    delta('delta-tampered-patch-refused', False, 'Text patch SHA256 mismatch', tampered_path)
    if snapshot(previous) != previous_snapshot:
        raise AssertionError('Delta patch-hash rejection modified source')

    fixture_patch.write_bytes(patch)
    for name, path in [('nonallowed', 'README.md'), ('duplicate', deleted[0]['path'])]:
        invalid = json.loads(json.dumps(extension))
        invalid['patch']['path'] = 'delta.patch'
        invalid['deleted_files'][1]['path'] = path
        invalid_path = fixture/(name+'-deletion-manifest.json')
        invalid_path.write_text(json.dumps(invalid))
        delta('delta-'+name+'-optional-deletion-refused', False, 'Unsupported optional asset deletion', invalid_path)
        if snapshot(previous) != previous_snapshot:
            raise AssertionError('Delta deletion allowlist refusal mutated source')

    delta('delta-exact-previous-apply', True, 'complete resulting source snapshot verified')
    expected_result = {entry['path']: entry['sha256'] for entry in extension['result_files']}
    if any((previous/x['path']).exists() for x in deleted):
        raise AssertionError('Delta optional asset removal failed')
    if snapshot(previous) != expected_result:
        raise AssertionError('Delta output differs from sealed combined source')
    delta('delta-already-applied-refused', False, 'Optional asset preimage mismatch')
    if snapshot(previous) != expected_result:
        raise AssertionError('Delta repeated-apply rejection modified result')
    output = {'runtime': 'Python and PowerShell host; isolated archive copies; no Windows/Halo execution',
              'audited_base': manifest['base_commit'], 'combined_patch_sha256': manifest['patch']['sha256'],
              'text_delta_sha256': extension['patch']['sha256'],
              'source_file_count': len(manifest['source_files']), 'guarded_optional_removals': deleted, 'results': results,
              'passed': sum(x['passed'] for x in results), 'total': len(results)}
    (work/'results.json').write_text(json.dumps(output, indent=2)+'\n')
    if not all(x['passed'] for x in results):
        raise SystemExit(1)
    print(f'PASS {len(results)} snapshot/delta guards; original source trees never modified.')


if __name__ == '__main__':
    main()
