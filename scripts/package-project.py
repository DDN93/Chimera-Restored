#!/usr/bin/env python3
"""Package a sealed candidate; never build, install, or run Halo.

Uses only Python's standard library, at development time. Source and final DLL
must still match the reviewed manifests. Output: ZIP beside the project folder.
"""
# SPDX-License-Identifier: GPL-3.0-only
import hashlib
import json
import pathlib
import subprocess
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
NAME = 'Halo_CE_Restored_Chimera_Text_Calibration_0_2_0_Candidate'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def included():
    result = []
    for path in ROOT.rglob('*'):
        relative = path.relative_to(ROOT)
        if relative.parts[0] == 'build' or '.git' in relative.parts or '__pycache__' in relative.parts:
            continue
        if path.is_symlink():
            raise SystemExit('Refusing package symlink: ' + str(relative))
        if path.is_file() and path.suffix != '.pyc':
            result.append(path)
    return sorted(result)


def main():
    subprocess.run([sys.executable, str(ROOT/'scripts/verify-source.py')], check=True)
    subprocess.run([sys.executable, str(ROOT/'tests/check-fallback-preserved.py')], check=True)
    build = json.loads((ROOT/'evidence/text-final-build-report.json').read_text())
    upstream = json.loads((ROOT/'upstream-manifest.json').read_text())
    dll = ROOT/'bin/strings.dll'
    assert digest(dll) == build['artifacts']['strings.dll']['sha256'], 'DLL differs from final build'
    emulation = json.loads((ROOT/'evidence/0.2.0/runtime-emulation.json').read_text())
    assert emulation['status'] == 'PASS' and emulation['dll_sha256'] == digest(dll), 'Runtime emulation evidence differs from delivered DLL'
    index = ROOT/'config/halonet_map_index.json'
    assert digest(index) == upstream['external_index']['sha256'], 'External index differs from reviewed source'
    assert not (ROOT/'source/chimera/fonts/Interstate-Bold.otf').exists()
    assert not (ROOT/'source/chimera/fonts/InterstateCompressed-Bold.otf').exists()
    files = [p for p in included() if p.name not in ('PACKAGE_MANIFEST.json', 'SHA256SUMS.txt')]
    manifest = {
        'schema_version': 1,
        'package': 'Halo Custom Edition Restored — Text Calibration + Map Fallback',
        'version': '0.2.0-text-candidate',
        'architecture': 'B: modular source integration into Windows x86 strings.dll',
        'dll': build['artifacts']['strings.dll'],
        'base_chimera_sha': upstream['repositories'][0]['selected_base'],
        'runtime': 'Native in-process; no Python, launcher, local service or background helper',
        'game_runtime_tested': False,
        'windows_runtime_tested': False,
        'automatic_calibration': 'Runtime widget identity and live geometry for plain single-line textbox/spinner paths; eight r220 UI fingerprints; complex controls remain partial; Windows/Halo acceptance pending',
        'runtime_bridge_emulation': 'PASS: actual DLL wrappers with original CE dispatcher/textbox and hit-test code; synthetic engine memory, no Windows/Halo process',
        'mandatory_inputs': upstream['mandatory_inputs'],
        'entry_document': 'README_IT.md',
        'test_report': 'docs/TEST_REPORT.md',
        'requirements': 'docs/REQUIREMENTS_MATRIX.md',
        'previous_package_preserved': True,
        'installation': {
            'bin/strings.dll': 'Beside haloce.exe, after backing up client DLL; not mods or Dedicated Server',
            'config/text_calibration.ini': 'Chimera get_path()/text_calibration.ini; keep existing profile',
            'config/map_fallback.ini': 'Chimera get_path()/map_fallback.ini; keep existing settings',
            'config/halonet_map_index.json': 'Chimera get_path()/halonet_map_index.json',
        },
        'files': [{'path': p.relative_to(ROOT).as_posix(), 'bytes': p.stat().st_size, 'sha256': digest(p)} for p in files],
    }
    (ROOT/'PACKAGE_MANIFEST.json').write_text(json.dumps(manifest, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')
    check_files = [p for p in included() if p.name != 'SHA256SUMS.txt']
    (ROOT/'SHA256SUMS.txt').write_text(''.join(digest(p)+'  '+p.relative_to(ROOT).as_posix()+'\n' for p in check_files), encoding='utf-8')
    output = ROOT.parent/(NAME+'.zip')
    files = included()
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in files:
            archive.write(path, NAME+'/'+path.relative_to(ROOT).as_posix())
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None
        for entry in manifest['files']:
            data = archive.read(NAME+'/'+entry['path'])
            assert len(data) == entry['bytes'] and hashlib.sha256(data).hexdigest() == entry['sha256']
        assert all('/build/' not in n and '/__pycache__/' not in n for n in archive.namelist())
    print(json.dumps({'zip': str(output), 'bytes': output.stat().st_size, 'sha256': digest(output), 'entries': len(files)}, indent=2))


if __name__ == '__main__':
    main()
