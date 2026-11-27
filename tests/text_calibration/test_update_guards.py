#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Linux/offline patch + complete snapshot guards; does not execute PowerShell or install anything."""
import argparse,hashlib,json,shutil,subprocess,sys
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--upstream',required=True);p.add_argument('--previous-source',required=True);p.add_argument('--work',required=True);p.add_argument('--output',required=True);a=p.parse_args()
root=Path(__file__).resolve().parents[2];work=Path(a.work).resolve();assert not work.exists(),'Use a new fixture directory';work.mkdir()
manifest=json.loads((root/'compatibility-manifest.json').read_text());results=[]
def run(cmd,cwd=None):return subprocess.run(list(map(str,cmd)),cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
def must(cmd,cwd=None):
 r=run(cmd,cwd);assert r.returncode==0,r.stdout;return r.stdout
def verify(source,ok,name,man=None,section='source_files'):
 cmd=[sys.executable,root/'scripts/verify-source.py','--source',source,'--manifest',man or root/'compatibility-manifest.json','--section',section]
 r=run(cmd);assert (r.returncode==0)==ok,(name,r.stdout);results.append({'test':name,'passed':True});print('PASS',name)
repo=work/'official';must(['git','clone','--no-hardlinks','--no-checkout',Path(a.upstream).resolve(),repo]);must(['git','checkout','--detach',manifest['base_commit']],repo)
for entry in manifest['deleted_files']:
 f=repo/entry['path'];assert hashlib.sha256(f.read_bytes()).hexdigest()==entry['sha256'];f.unlink()
must(['git','apply','--check',root/'patches/chimera-map-fallback.patch'],repo);must(['git','apply',root/'patches/chimera-map-fallback.patch'],repo)
verify(repo,True,'official stable patch reproduces exact 740-file source snapshot')
delta=work/'previous';shutil.copytree(a.previous_source,delta)
verify(delta,True,'required 0.1.0 input matches exact delta preimage',root/'text-extension-manifest.json')
must(['git','apply','--check',root/'patches/chimera-text-calibration.patch'],delta);must(['git','apply',root/'patches/chimera-text-calibration.patch'],delta)
verify(delta,True,'0.1.0 delta reproduces exact 0.2.0 source')
# No malformed source snapshot is allowed into the build entry point.
f=delta/'src/chimera/text_calibration/widget_bridge.cpp';original=f.read_bytes();f.write_bytes(original+b'\n// altered\n')
verify(delta,False,'modified runtime adapter rejected');f.write_bytes(original)
f.unlink();verify(delta,False,'missing runtime adapter rejected');f.write_bytes(original)
extra=delta/'unreviewed.cpp';extra.write_text('int unreviewed;\n');verify(delta,False,'unexpected new source rejected');extra.unlink()
corrupt=json.loads(json.dumps(manifest));corrupt['source_files'].append(corrupt['source_files'][0]);mp=work/'duplicate.json';mp.write_text(json.dumps(corrupt));verify(delta,False,'duplicate manifest entry rejected',mp)
corrupt['source_files'][-1]={'path':'../escape','sha256':'0'*64};mp.write_text(json.dumps(corrupt));verify(delta,False,'unsafe manifest path rejected',mp)
assert run(['git','apply','--check',root/'patches/chimera-text-calibration.patch'],delta).returncode!=0
results.append({'test':'already-applied delta refused','passed':True})
Path(a.output).write_text(json.dumps({'status':'PASS','tests':results,'powershell_executed':False},indent=2)+'\n')
print('PASS',len(results),'patch/snapshot checks; no DLL installed')
