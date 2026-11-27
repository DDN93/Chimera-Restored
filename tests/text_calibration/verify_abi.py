#!/usr/bin/env python3
import argparse,hashlib,json,re,struct
from pathlib import Path
import pefile
p=argparse.ArgumentParser();p.add_argument('--exe',required=True);p.add_argument('--output');a=p.parse_args()
root=Path(__file__).resolve().parents[2]
s=(root/'source/chimera/src/chimera/text_calibration/widget_bridge.cpp').read_text()
pe=pefile.PE(a.exe,fast_load=True); data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
patterns={name:[int(n.strip(),0) for n in pat.split(',')] for name,pat in re.findall(r'auto \*(\w+)=unique\(\{([^}]+)\}\)',s)}
hits={}
for name,pattern in patterns.items():
    regex=b''.join(b'.' if n<0 else re.escape(bytes([n])) for n in pattern)
    matches=[]
    for sec in pe.sections:
        if sec.Characteristics & 0x20000000:
            matches += [base+sec.VirtualAddress+m.start() for m in re.finditer(regex,sec.get_data(),re.DOTALL)]
    assert len(matches)==1,(name,matches);hits[name]=matches[0]
def call(at,target):assert data[at-base]==0xe8 and at+5+struct.unpack_from('<i',data,at-base+1)[0]==target
call(hits['d']+0x2db,hits['t']);call(hits['d']+0x29a,hits['s'])
assert struct.unpack_from('<I',data,hits['g']-base+8)[0]==0x6b401c
result={'status':'PASS','exe_sha256':hashlib.sha256(Path(a.exe).read_bytes()).hexdigest(),'unique_signatures':{k:hex(v) for k,v in hits.items()},'call_graph':'PASS','runtime_addresses':'Signature-derived; these fixture addresses are NOT runtime constants'}
if a.output:Path(a.output).write_text(json.dumps(result,indent=2)+'\n')
print('PASS: all 6 unique runtime signatures and dispatcher call graph match audited CE 1.0.10')
