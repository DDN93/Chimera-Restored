"""Compile native i686 transport and exchange a deterministic synthetic file.

No public peers, tracker, DHT, firewall, game installation or downloaded map.
Output is retained in a new run folder below build/p2p-transport-tests.
"""
import datetime
import hashlib
import json
import os
from pathlib import Path
import queue
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time

REPO=Path(__file__).resolve().parents[2]
TRANSPORT=REPO/"source/chimera/src/map_downloader/p2p/transport"
RUN=REPO/"build/p2p-transport-tests"/datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
RUN.mkdir(parents=True)
EXE=RUN/"transport_probe.exe"
sources=[TRANSPORT/name for name in ("torrent.c","torrent_peer.c","torrent_tracker.c","torrent_dht.c","torrent_bencode.c","torrent_sha1.c","win32_transport.c")]
env=os.environ.copy()
compiler=shutil.which("gcc")
if not compiler or subprocess.check_output([compiler,"-dumpmachine"],text=True).strip()!="i686-w64-mingw32":
    raise SystemExit("Run with the MINGW32 compiler on PATH")
cmd=[compiler,"-std=c11","-D_WIN32_WINNT=0x0601","-O2","-Wall","-Wextra","-static","-I",str(TRANSPORT),*[str(p) for p in sources],str(REPO/"tests/p2p_transport/transport_probe.c"),"-o",str(EXE),"-lwinpthread","-lws2_32","-lbcrypt"]
compiled=subprocess.run(cmd,capture_output=True,text=True,env=env)
(RUN/"compile.log").write_text(repr(cmd)+"\n"+compiled.stdout+compiled.stderr,encoding="utf-8")
print("RUN",RUN,flush=True)
if compiled.returncode:
    print(compiled.stderr,flush=True)
    raise SystemExit(compiled.returncode)

data=bytes((i*37+i//251)%256 for i in range(600_000))
name="synthetic.bin"
pieces=b"".join(hashlib.sha1(data[i:i+262144]).digest() for i in range(0,len(data),262144))
info=b"d6:lengthi"+str(len(data)).encode()+b"e4:name"+str(len(name)).encode()+b":"+name.encode()+b"12:piece lengthi262144e6:pieces"+str(len(pieces)).encode()+b":"+pieces+b"e"
infohash=hashlib.sha1(info).hexdigest()
seed_file=RUN/"seed.bin";seed_file.write_bytes(data)
download=RUN/"received.bin"
children=[]

def start(mode,path,port):
    args=[str(EXE),mode,str(path),name,str(len(data)),infohash,str(port),"30000"]
    child=subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1,env=env)
    q=queue.Queue();lines=[]
    def read():
        for line in child.stdout:lines.append(line);q.put(line.strip())
    thread=threading.Thread(target=read,daemon=True);thread.start()
    children.append((child,path,thread,lines))
    return child,q,lines

def until(q,prefix,seconds):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        try:line=q.get(timeout=.1)
        except queue.Empty:continue
        if line.startswith(prefix):return line
    raise RuntimeError("Timeout waiting for "+prefix)

global_opt_in="--global-upload" in sys.argv[1:]
result={"kind":"Actual native i686 transport test, synthetic loopback only","infohash":infohash,"expected_sha256":hashlib.sha256(data).hexdigest(),"no_public_peers_or_game":True,"global_upload_opt_in_without_download_file_consent":global_opt_in}
try:
    seed,sq,sl=start("seed",seed_file,0)
    seed_port=int(until(sq,"PORT ",3).split()[1]);until(sq,"READY",3)
    receiver,rq,rl=start("get_global_upload" if global_opt_in else "get",download,seed_port)
    receiver_port=int(until(rq,"PORT ",3).split()[1]);complete=until(rq,"COMPLETE",23)
    assert download.read_bytes()==data
    # A hostile peer requests a map block even while choked. The completed
    # downloader must never emit a BEP3 piece message without upload consent.
    probe=socket.create_connection(("127.0.0.1",receiver_port),timeout=1)
    handshake=b"\x13BitTorrent protocol"+bytes(8)+bytes.fromhex(infohash)+b"-TEST00-"+bytes(12)
    probe.sendall(handshake+struct.pack(">IB",1,2)+struct.pack(">IBIII",13,6,0,0,16384))
    # Observe beyond the upstream 10-second unchoke interval. Repeated requests
    # make this fail if either the consent choke or payload guard regresses.
    probe.settimeout(.25);wire=bytearray();end=time.monotonic()+11.2
    while time.monotonic()<end:
        probe.sendall(struct.pack(">IBIII",13,6,0,0,16384))
        try:
            part=probe.recv(65536)
            if not part:break
            wire.extend(part)
        except socket.timeout:pass
    probe.close();assert len(wire)>=68,"Expected a real peer handshake"
    tail=bytes(wire[68:]);ids=[]
    while len(tail)>=4:
        length=int.from_bytes(tail[:4],"big")
        if len(tail)<4+length:break
        if length:ids.append(tail[4])
        tail=tail[4+length:]
    assert 7 not in ids,"Unconsented map payload escaped"
    assert 1 not in ids,"Downloader unchoked a peer without upload consent"
    result.update(download_complete=complete,actual_sha256=hashlib.sha256(download.read_bytes()).hexdigest(),hostile_request_window_seconds=11.2,hostile_request_messages_received=ids,hostile_request_piece_messages=0,unsolicited_unchoke_messages=0)
    print("PASS actual seed/download600000bytes, SHA256 exact, malicious request gets no piece payload",flush=True)
finally:
    for child,path,thread,lines in children:path.with_name(path.name+".stop").write_text("stop",encoding="ascii")
    for child,path,thread,lines in children:
        try:code=child.wait(timeout=4)
        except subprocess.TimeoutExpired:child.kill();code=child.wait();result["forced_process_stop"]=True
        thread.join(timeout=1);(RUN/(path.stem+".log")).write_text("".join(lines),encoding="utf-8")
        result[path.stem+"_exit"]=code
    result["files"]=[{"path":str(p),"sha256":hashlib.sha256(p.read_bytes()).hexdigest()} for p in sources]
    (RUN/"verification.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
assert result.get("seed_exit")==0 and result.get("received_exit")==0 and not result.get("forced_process_stop"),result
print("PASS clean transport shutdown; proofs",RUN,flush=True)
