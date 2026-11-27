"""Development-only integrated P2P provider test; synthetic CE data, loopback.

Usage: python run_provider.py /path/to/cmf_p2p_provider_probe.exe [new-output-dir]
The executable must be built from provider_probe.cpp and the real provider,
authenticated catalog, payload validator, transport and their normal libraries.
No Python component is used by the delivered DLL. No public peers/trackers/DHT.
"""
import concurrent.futures
import datetime
import hashlib
import json
from pathlib import Path
import queue
import struct
import subprocess
import sys
import threading
import time

if len(sys.argv) not in (2,3):raise SystemExit(__doc__)
EXE=Path(sys.argv[1]).resolve()
REPO=Path(__file__).resolve().parents[2]
OUT=Path(sys.argv[2]).resolve() if len(sys.argv)==3 else REPO/"build/p2p-provider-evidence"/datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
if OUT.exists():raise SystemExit("Use a NEW evidence directory; existing paths are never replaced")
OUT.mkdir(parents=True)
if not EXE.is_file():raise SystemExit("Build the native provider probe before running this harness")

# Same structural pointer chains as tests/engine_integration.py, enlarged to
# three pieces so resume can be proved by the seed's actual uploaded byte count.
b=bytearray(600_000)
for p,n in [(0,0x68656164),(4,0x261),(8,len(b)),(0x10,0x800),(0x14,0x1000),(0x64,0x1234abcd),(0x7fc,0x666f6f74),(0x800,0x40440040),(0x80c,1),(0x814,0x1900),(0x820,0x100),(0x824,0x74616773),(0x840,0x73636e72),(0x854,0x40440100),(0xea4,1),(0xea8,0x40440700),(0xf00,0x1800),(0xf04,0x100)]:struct.pack_into("<I",b,p,n)
b[0x20:0x28]=b"Test_Map";struct.pack_into("<H",b,0x60,1)
for i in range(0x1800,len(b)):b[i]=(i*131+(i>>8)*97)%251
DATA=bytes(b);NAME=b"test_map.map";PIECE=262144
pieces=b"".join(hashlib.sha1(DATA[i:i+PIECE]).digest() for i in range(0,len(DATA),PIECE))
info=b"d6:lengthi"+str(len(DATA)).encode()+b"e4:name"+str(len(NAME)).encode()+b":"+NAME+b"12:piece lengthi262144e6:pieces"+str(len(pieces)).encode()+b":"+pieces+b"e"
INFOHASH=hashlib.sha1(info).hexdigest();DIGEST=hashlib.blake2b(DATA,digest_size=32).hexdigest()
FIXTURE=OUT/"synthetic_seed.map";FIXTURE.write_bytes(DATA)

def run_case(mode):
    folder=OUT/mode;folder.mkdir();seed_root=folder/"seed";seed_root.mkdir();client_root=folder/"client";client_root.mkdir()
    common=[str(FIXTURE),INFOHASH,DIGEST,"multiplayer"]
    seed_cmd=[str(EXE),"seed",str(seed_root),*common,"0"]
    seed=subprocess.Popen(seed_cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1)
    lines=[];ready=queue.Queue()
    def collect():
        for line in seed.stdout:
            lines.append(line)
            if line.startswith("READY "):ready.put(int(line.split()[1]))
    reader=threading.Thread(target=collect,daemon=True);reader.start();started=time.monotonic();client=None
    try:
        port=ready.get(timeout=5)
        client_cmd=[str(EXE),mode,str(client_root),*common,str(port)]
        client=subprocess.run(client_cmd,capture_output=True,text=True,timeout=30)
        (folder/"client.log").write_text(client.stdout+client.stderr,encoding="utf-8")
        assert client.returncode==0,(mode,client.stdout,client.stderr)
        assert "SIGNED_CATALOG_VERIFIED" in client.stdout and "STAGING_CLEAN" in client.stdout
        target=client_root/NAME.decode()
        if mode=="bad_digest":assert not target.exists() and "BAD_DIGEST_REJECTED" in client.stdout
        else:assert target.read_bytes()==DATA and hashlib.blake2b(target.read_bytes(),digest_size=32).hexdigest()==DIGEST
    finally:
        (seed_root/"stop.seed").write_text("stop",encoding="ascii")
        try:seed_exit=seed.wait(timeout=3)
        except subprocess.TimeoutExpired:seed.kill();seed.wait();raise AssertionError("Native loopback seed failed clean shutdown")
        reader.join(timeout=1);(folder/"seed.log").write_text("".join(lines),encoding="utf-8")
    assert seed_exit==0,lines
    sent=int(next(line.split()[1] for line in lines if line.startswith("SEED_UPLOADED ")))
    expected=len(DATA)-PIECE if mode=="resume" else len(DATA)
    assert sent==expected,(mode,"Unexpected map payload bytes sent",sent,expected)
    assert not list((client_root/"resume").glob("*.part")) and not list((client_root/"resume").glob("*.lock"))
    result={"case":mode,"passed":True,"seconds":round(time.monotonic()-started,3),"seed_uploaded_bytes":sent,"expected_uploaded_bytes":expected,"signed_catalog_verified":True,"staging_clean":True,"installed":mode!="bad_digest","sha256":hashlib.sha256(DATA).hexdigest() if mode!="bad_digest" else None}
    (folder/"verification.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
    print("PASS",mode,"seed payload",sent,flush=True);return result

print("Evidence",OUT,flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:results=list(pool.map(run_case,["success","bad_digest","resume"]))
report={"kind":"Actual native integrated provider; synthetic signed CE map, loopback only","probe":str(EXE),"probe_sha256":hashlib.sha256(EXE.read_bytes()).hexdigest(),"fixture_sha256":hashlib.sha256(DATA).hexdigest(),"fixture_blake2b256":DIGEST,"infohash":INFOHASH,"tests":results,"passed":len(results),"no_public_network_or_game":True,"resume_preexisting_verified_bytes":PIECE,"signature_key":"Deterministic development-only Ed25519 key; production trust anchors unchanged"}
(OUT/"provider-verification.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
print("PASS integrated provider3cases",flush=True)
