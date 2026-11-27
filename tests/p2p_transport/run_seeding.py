"""Real opt-in seed service + two concurrent native provider handles, loopback.

Usage: python run_seeding.py provider_probe.exe NEW-output-directory [--profiles]
Synthetic structurally-valid CE data and real test-key catalog signatures only.
"""
import hashlib
import json
from pathlib import Path
import queue
import struct
import subprocess
import sys
import threading
import time

if len(sys.argv) not in (3,4) or (len(sys.argv)==4 and sys.argv[3]!="--profiles"):raise SystemExit(__doc__)
profiles=len(sys.argv)==4
exe=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
if out.exists():raise SystemExit("Use a NEW output directory")
out.mkdir(parents=True)
mib=1024*1024
b=bytearray(12*mib if profiles else 600000)
for p,n in [(0,0x68656164),(4,0x261),(8,len(b)),(0x10,0x800),(0x14,0x1000),(0x64,0x1234abcd),(0x7fc,0x666f6f74),(0x800,0x40440040),(0x80c,1),(0x814,0x1900),(0x820,0x100),(0x824,0x74616773),(0x840,0x73636e72),(0x854,0x40440100),(0xea4,1),(0xea8,0x40440700),(0xf00,0x1800),(0xf04,0x100)]:struct.pack_into("<I",b,p,n)
b[0x20:0x28]=b"Test_Map";struct.pack_into("<H",b,0x60,1)
for i in range(0x1800,len(b)):b[i]=(i*131+(i>>8)*97)%251
data=bytes(b);fixture=out/"synthetic.map";fixture.write_bytes(data)
name=b"test_map.map";pieces=b"".join(hashlib.sha1(data[i:i+262144]).digest() for i in range(0,len(data),262144))
info=b"d6:lengthi"+str(len(data)).encode()+b"e4:name12:"+name+b"12:piece lengthi262144e6:pieces"+str(len(pieces)).encode()+b":"+pieces+b"e"
ih=hashlib.sha1(info).hexdigest();digest=hashlib.blake2b(data,digest_size=32).hexdigest()
common=[str(fixture),ih,digest,"multiplayer"]
guardroot=out/"guards";guardroot.mkdir()
guards=subprocess.run([str(exe),"seed_guards",str(guardroot),*common,"0"],capture_output=True,text=True,timeout=8)
(out/"guards.log").write_text(guards.stdout+guards.stderr,encoding="utf-8")
assert guards.returncode==0,(guards.stdout,guards.stderr)
seedroot=out/"seed";seedroot.mkdir();clientroot=out/"client";clientroot.mkdir()
seed_mode="profiled_seed" if profiles else "service_seed"
seed=subprocess.Popen([str(exe),seed_mode,str(seedroot),*common,"0"],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1)
ready=queue.Queue();lines=[]
def collect():
    for line in seed.stdout:
        lines.append(line)
        if line.startswith("READY "):ready.put(int(line.split()[1]))
reader=threading.Thread(target=collect,daemon=True);reader.start();started=time.monotonic()
try:
    port=ready.get(timeout=5)
    client=subprocess.run([str(exe),"parallel",str(clientroot),*common,str(port)],capture_output=True,text=True,timeout=35)
    (out/"client.log").write_text(client.stdout+client.stderr,encoding="utf-8")
    assert client.returncode==0,(client.stdout,client.stderr)
finally:
    (seedroot/"stop.seed").write_text("stop",encoding="ascii")
    try:seedexit=seed.wait(timeout=4)
    except subprocess.TimeoutExpired:seed.kill();seed.wait();raise AssertionError("Seed service failed clean shutdown")
    reader.join(timeout=1);(out/"seed.log").write_text("".join(lines),encoding="utf-8")
assert seedexit==0,lines
uploaded=int(next(line.split()[1] for line in lines if line.startswith("SEED_UPLOADED ")))
assert uploaded==2*len(data),(uploaded,2*len(data))
for i in (0,1):assert (clientroot/str(i)/name.decode()).read_bytes()==data
report={"kind":"Actual opt-in seed service and two concurrent provider handles; synthetic loopback only","guard_checks":guards.stdout.strip(),"two_downloads":client.stdout.strip(),"seed_uploaded_bytes":uploaded,"expected_uploaded_bytes":2*len(data),"pinned_file_write_blocked":"PINNED_FILE_WRITE_BLOCKED\n" in "".join(lines),"seconds":round(time.monotonic()-started,3),"fixture_sha256":hashlib.sha256(data).hexdigest(),"probe_sha256":hashlib.sha256(exe.read_bytes()).hexdigest(),"public_network":False,"game_test":False}
(out/"seeding-verification.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
if profiles:
    samples=[tuple(map(int,line.split()[1:])) for line in lines if line.startswith("PROFILE_SAMPLE ")]
    # Sample steady-state intervals under continuous load, away from both
    # switches and from the bounded burst allowed on an idle token bucket.
    phases=[("menu",2,5,2),("multiplayer",8,13,1),("menu_again",16,22,2)]
    rates={}
    for phase,begin,end,limit in phases:
        window=[(t,count) for t,count,rate in samples if begin*mib<=count<=end*mib and rate==limit*mib]
        assert len(window)>=4,(phase,"insufficient samples",window)
        first,final=window[0],window[-1]
        measured=(final[1]-first[1])/((final[0]-first[0])/1000)/mib
        rates[phase]=round(measured,3)
        assert limit*0.75<=measured<=limit*1.20,(phase,"MiB/s",rates)
    (out/"profile-rates.json").write_text(json.dumps(rates,indent=2)+"\n",encoding="utf-8")
    print("PASS aggregate upload in MiB/s, two simultaneous native downloads",rates,flush=True)
print("PASS seeding, two simultaneous native downloads, verified upload bytes",uploaded,out,flush=True)
