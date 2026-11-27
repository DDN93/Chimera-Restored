#!/usr/bin/env python3
"""Development-only patch guard regression test. Creates only isolated fixture clones."""
# SPDX-License-Identifier: GPL-3.0-only
import argparse, hashlib, json, pathlib, shutil, subprocess

def run(args, cwd=None):
    return subprocess.run([str(x) for x in args], cwd=cwd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--pwsh',default='pwsh')
    ap.add_argument('--package',type=pathlib.Path,default=pathlib.Path(__file__).resolve().parent.parent)
    ap.add_argument('--upstream',help='Local clone path or public Git URL')
    ap.add_argument('--work-dir',type=pathlib.Path,help='New isolated test directory')
    ns=ap.parse_args(); root=ns.package.resolve(); pwsh=str(pathlib.Path(ns.pwsh).resolve()) if '/' in ns.pwsh else ns.pwsh
    upstream=ns.upstream or (str(root/'upstream/chimera') if (root/'upstream/chimera/.git').exists() else 'https://github.com/SnowyMouse/chimera.git')
    base=json.loads((root/'compatibility-manifest.json').read_text())
    work=(ns.work_dir or root/'build/patch-guard-tests').resolve()
    if work.exists():raise SystemExit('Fixture directory already exists; use --work-dir with a new path or remove only this generated fixture directory after inspection.')
    work.mkdir(parents=True); repo=work/'isolated-chimera'; results=[]
    result=run(['git','clone','--no-hardlinks','--no-checkout',upstream,repo]); (work/'clone.log').write_text(result.stdout)
    if result.returncode:raise SystemExit(result.stdout)
    def git(*args):
        p=run(['git','-C',repo,*args])
        if p.returncode:raise RuntimeError(p.stdout)
        return p.stdout.strip()
    def clean():
        git('reset','--hard');git('clean','-ffd');git('checkout','--detach',base['base_commit'])
    def check(name,expected,manifest=None,check_only=False,expected_text=''):
        cmd=[pwsh,'-NoProfile','-File',root/'scripts/apply-patches.ps1','-SourceDir',repo,'-Manifest',manifest or root/'compatibility-manifest.json']
        if check_only:cmd.append('-CheckOnly')
        r=run(cmd);(work/(name+'.log')).write_text(r.stdout+'\nExit code: '+str(r.returncode)+'\n')
        ok=(r.returncode==0) if expected=='success' else (r.returncode!=0)
        ok=ok and (expected_text in r.stdout)
        results.append({'test':name,'passed':ok,'exit_code':r.returncode,'expected':expected,'expected_message':expected_text})
        print(('PASS ' if ok else 'FAIL ')+name)
        if not ok:print(r.stdout)
        return ok
    clean()
    deleted=base.get('deleted_files',[])
    allowed={'fonts/Interstate-Bold.otf','fonts/InterstateCompressed-Bold.otf'}
    if {x['path'] for x in deleted}!=allowed or len(deleted)!=2:raise AssertionError('Expected exactly the two audited optional font removals')
    patch_bytes=(root/base['patch']['path']).read_bytes()
    for entry in deleted:
        path=repo/entry['path']
        if hashlib.sha256(path.read_bytes()).hexdigest()!=entry['sha256']:raise AssertionError('Unexpected optional asset preimage')
        if any(line.startswith(b'diff --git ') and entry['path'].encode() in line for line in patch_bytes.splitlines()):raise AssertionError('Patch embeds optional font deletion data')
    results.append({'test':'optional-font-removal-scope','passed':True,'expected':'exact two paths; hashes match; no binary font diff headers'})
    check('exact-base-dry-run','success',check_only=True,expected_text='No files changed.')
    if git('status','--porcelain'):raise AssertionError('Dry-run mutated source')
    if any(not (repo/x['path']).is_file() for x in deleted):raise AssertionError('Dry-run deleted optional asset')
    check('exact-base-apply','success',expected_text='all resulting source hashes verified')
    for entry in base['patched_files']:
        if hashlib.sha256((repo/entry['path']).read_bytes()).hexdigest()!=entry['sha256']:raise AssertionError(entry['path'])
    if any((repo/x['path']).exists() for x in deleted):raise AssertionError('Optional assets remain after apply')
    clean()
    for index,entry in enumerate(deleted):
        path=repo/entry['path']; original_asset=path.read_bytes()
        git('update-index','--assume-unchanged',entry['path'])
        path.write_bytes(original_asset+b'fixture unexpected font edit')
        check(f'optional-font-{index+1}-altered-preimage-refused','failure',expected_text='Optional asset preimage mismatch')
        if path.read_bytes()!=original_asset+b'fixture unexpected font edit':raise AssertionError('Altered-asset refusal mutated file')
        path.unlink()
        check(f'optional-font-{index+1}-missing-preimage-refused','failure',expected_text='Optional asset preimage mismatch')
        if path.exists():raise AssertionError('Missing-asset refusal restored or mutated file')
        path.write_bytes(original_asset)
        git('update-index','--no-assume-unchanged',entry['path']);clean()
    unknown_base=git('rev-parse',base['base_commit']+'^')
    if unknown_base==base['base_commit']:raise AssertionError('Unknown-revision fixture must differ from audited base')
    git('checkout','--detach',unknown_base)
    check('unknown-base-refused','failure',expected_text='Unsupported source SHA')
    if git('status','--porcelain'):raise AssertionError('Unknown-base rejection mutated source')
    clean()
    with (repo/'README.md').open('a') as out:out.write('\nfixture dirty change\n')
    before=(repo/'README.md').read_bytes()
    check('dirty-tree-refused','failure',expected_text='Working tree must be completely clean')
    if (repo/'README.md').read_bytes()!=before:raise AssertionError('Dirty-tree rejection mutated source')
    clean()
    guarded=base['base_files'][0]['path']; original=(repo/guarded).read_bytes()
    git('update-index','--assume-unchanged',guarded)
    (repo/guarded).write_bytes(original+b'\n# fixture bypasses git status, not source hashes\n')
    if git('status','--porcelain'):raise AssertionError('Expected hidden dirty fixture')
    check('altered-preimage-refused','failure',expected_text='Upstream file changed')
    (repo/guarded).write_bytes(original);git('update-index','--no-assume-unchanged',guarded);clean()
    fixture=work/'manifest-fixtures';fixture.mkdir()
    patch=(root/base['patch']['path']).read_bytes(); fixture_patch=fixture/'fixture.patch';fixture_patch.write_bytes(patch+b'\n# tampered\n')
    m=json.loads(json.dumps(base));m['patch']['path']='fixture.patch';mf=fixture/'tampered-patch-manifest.json';mf.write_text(json.dumps(m,indent=2))
    check('altered-patch-refused','failure',manifest=mf,expected_text='Patch SHA256 mismatch')
    if git('status','--porcelain'):raise AssertionError('Patch hash rejection mutated source')
    bad_patch=b'not a valid source patch\n';fixture_patch.write_bytes(bad_patch);m['patch']['sha256']=hashlib.sha256(bad_patch).hexdigest();mf=fixture/'invalid-patch-manifest.json';mf.write_text(json.dumps(m,indent=2))
    check('invalid-diff-refused','failure',manifest=mf,expected_text='git failed')
    if git('status','--porcelain'):raise AssertionError('Invalid-diff rejection mutated source')
    fixture_patch.write_bytes(patch)
    for name,path in [('nonallowed','README.md'),('duplicate',deleted[0]['path'])]:
        m=json.loads(json.dumps(base));m['patch']['path']='fixture.patch';m['deleted_files'][1]['path']=path
        mf=fixture/(name+'-deletion-manifest.json');mf.write_text(json.dumps(m,indent=2))
        check(name+'-optional-deletion-refused','failure',manifest=mf,expected_text='Unsupported optional asset deletion')
        if git('status','--porcelain'):raise AssertionError('Deletion allowlist rejection mutated source')
    m=json.loads(json.dumps(base));m['patch']['path']='fixture.patch';m['patched_files'][0]['sha256']='0'*64;mf=fixture/'wrong-postimage-manifest.json';mf.write_text(json.dumps(m,indent=2))
    check('wrong-postimage-refused','failure',manifest=mf,expected_text='Post-apply verification failed')
    clean()
    out=work/'results.json';out.write_text(json.dumps({'runtime':'PowerShell host; no Windows/Halo execution','audited_base':base['base_commit'],'unknown_revision_fixture':unknown_base,'patch_sha256':base['patch']['sha256'],'source_file_count':len(base['source_files']),'guarded_optional_removals':deleted,'results':results,'passed':sum(x['passed'] for x in results),'total':len(results)},indent=2)+'\n')
    if not all(x['passed'] for x in results):raise SystemExit(1)
    print(f'PASS {len(results)} patch guard checks; source clone restored clean')
if __name__=='__main__':main()
