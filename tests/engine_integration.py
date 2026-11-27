#!/usr/bin/env python3
"""Development test harness only. No Python/local server is used by the delivered DLL."""
import concurrent.futures, contextlib, http.server, json, pathlib, socket, ssl, struct, subprocess, sys, tempfile, threading, time, zipfile, io, os, platform
runner=sys.argv[1] if len(sys.argv)>1 else '/tmp/chimera-engine-runner'
evidence=pathlib.Path(os.environ.get('CMF_TEST_EVIDENCE','evidence'));evidence.mkdir(parents=True,exist_ok=True)
archive_payloads={}
if os.environ.get('CMF_ARCHIVE_FIXTURES'):
 for fmt in ['rar4','rar5','7z']:
  archive_payloads['/'+fmt]=(pathlib.Path(os.environ['CMF_ARCHIVE_FIXTURES'])/(fmt+'_valid.archive')).read_bytes()
  archive_payloads['/'+fmt+'_bad']=(pathlib.Path(os.environ['CMF_ARCHIVE_FIXTURES'])/(fmt+'_crc_corruption.archive')).read_bytes()
if os.environ.get('CMF_ENCRYPTED_FIXTURES'):
 for i,p in enumerate(sorted(pathlib.Path(os.environ['CMF_ENCRYPTED_FIXTURES']).iterdir())):archive_payloads['/encrypted_'+str(i)]=p.read_bytes()
b=bytearray(0x2000)
def p32(p,n):struct.pack_into('<I',b,p,n)
for p,n in [(0,0x68656164),(4,0x261),(8,len(b)),(0x10,0x800),(0x14,0x1000),(0x7fc,0x666f6f74),(0x800,0x40440040),(0x80c,1),(0x814,0x1900),(0x820,0x100),(0x824,0x74616773),(0x840,0x73636e72),(0x854,0x40440100),(0xea4,1),(0xea8,0x40440700),(0xf00,0x1800),(0xf04,0x100)]:p32(p,n)
b[0x20:0x28]=b'Test_Map';struct.pack_into('<H',b,0x60,1)
for i in range(0x1800,len(b)):b[i]=(i*131+(i>>8)*97)%251
valid=bytes(b);bad=bytearray(b);bad[0x20]=ord('x');bad=bytes(bad)
z=io.BytesIO()
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as f:f.writestr('maps/TEST_MAP.MAP',valid);f.writestr('unrelated.exe',b'MZ not executable test')
zipdata=z.getvalue()
counts={};requests=[];lock=threading.Lock()
class Handler(http.server.BaseHTTPRequestHandler):
 protocol_version='HTTP/1.1'
 def log_message(self,*args):pass
 def handle(self):
  try:super().handle()
  except (ConnectionResetError,ConnectionAbortedError,BrokenPipeError):pass # Expected during cancellation/resume fixtures.
 def do_GET(self):
  with lock:
   counts[self.path]=counts.get(self.path,0)+1;n=counts[self.path];requests.append({'path':self.path,'range':self.headers.get('Range'),'if_range':self.headers.get('If-Range')})
  payload=archive_payloads.get(self.path,zipdata if self.path=='/zip' else bad if self.path=='/wrong' else valid)
  try:
   if self.path=='/missing':self.send_error(404);return
   if self.path=='/html':payload=b'<html>server maintenance</html>'
   if self.path=='/redirect':self.send_response(302);self.send_header('Location','/valid');self.send_header('Content-Length','0');self.end_headers();return
   if self.path=='/trailers':
    self.send_response(200);self.send_header('Transfer-Encoding','chunked');self.send_header('Trailer','ETag');self.end_headers();self.wfile.write(f'{len(valid):x}\r\n'.encode()+valid+b'\r\n0\r\nETag: "trailer-value"\r\n\r\n');self.wfile.flush();return
   if self.path=='/slow':
    self.send_response(200);self.send_header('Content-Length',str(len(valid)));self.end_headers();self.wfile.write(valid[:4096]);self.wfile.flush();time.sleep(4);self.wfile.write(valid[4096:]);return
   if self.path=='/stall':time.sleep(4)
   if self.path.startswith('/resume') or self.path in ['/restart','/bad-range','/changed-etag','/last-modified']:
    if n==1:
     self.send_response(200);self.send_header('Content-Length',str(len(valid)));self.send_header('Accept-Ranges','bytes');self.send_header('Last-Modified','Sun, 01 Nov 2026 00:00:00 GMT')
     if self.path!='/last-modified':self.send_header('ETag','"fixture-v1"')
     self.end_headers();self.wfile.write(valid[:4096]);self.wfile.flush();self.connection.shutdown(socket.SHUT_RDWR);self.close_connection=True;return
    if self.headers.get('Range') and self.path!='/restart':
     offset=int(self.headers['Range'].split('=')[1].split('-')[0]);self.send_response(206);self.send_header('Content-Range',f'bytes {offset+1 if self.path=="/bad-range" else offset}-{len(valid)-1}/{len(valid)}');self.send_header('ETag','"fixture-v2"' if self.path=='/changed-etag' else '"fixture-v1"');self.send_header('Last-Modified','Sun, 01 Nov 2026 00:00:00 GMT');payload=valid[offset:]
    else:self.send_response(200)
   else:self.send_response(200)
   self.send_header('Content-Length',str(len(payload)));self.send_header('Content-Type','text/html' if self.path=='/html' else 'application/octet-stream');self.end_headers();self.wfile.write(payload)
  except (BrokenPipeError,ConnectionResetError,OSError):pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler);server.daemon_threads=True
threading.Thread(target=server.serve_forever,daemon=True).start();base=f'http://127.0.0.1:{server.server_port}'
results=[]
with tempfile.TemporaryDirectory(prefix='cmf-engine-tests-') as tmp:
 root=pathlib.Path(tmp)
 def run(name,paths,success,cancel=-1,present=False,config='',mapname='test_map'):
  d=root/name;d.mkdir();(d/'map_fallback.ini').write_text('[fallback]\nenabled=0\nlogging=1\nconnect_timeout_seconds=1\nstall_timeout_seconds=1\ntransfer_timeout_seconds=5\nrequest_timeout_seconds=10\nretries=1\n'+config)
  target=d/'result.map'
  if present:target.write_bytes(b'preserve me')
  t=time.monotonic();r=subprocess.run([runner,str(d),str(target),mapname,str(cancel)]+[base+p for p in paths],capture_output=True,text=True,timeout=15);elapsed=time.monotonic()-t
  out=evidence/name;out.mkdir(exist_ok=True)
  (out/'result.txt').write_text(r.stdout+'\n'+r.stderr,encoding='utf-8')
  if (d/'map_fallback.log').exists():(out/'map_fallback.log').write_bytes((d/'map_fallback.log').read_bytes())
  assert (r.returncode==0)==success,(name,r.stdout,r.stderr)
  if success:assert target.read_bytes()==valid,name
  elif present:assert target.read_bytes()==b'preserve me',name
  else:assert not target.exists(),name
  assert not list(d.glob('*.transfer-*')),name
  if cancel>=0:assert elapsed<2,(name,elapsed)
  results.append({'name':name,'passed':True,'seconds':round(elapsed,3),'result':r.stdout.strip()})
 run('raw',['/valid'],True)
 run('mixed_case',['/valid'],True,mapname='TeSt_MaP')
 run('zip',['/zip'],True)
 for path in archive_payloads:run(path[1:],[path],not ('bad' in path or 'encrypted' in path))
 run('missing_then_mirror',['/missing','/valid'],True)
 run('invalid_identity_then_mirror',['/wrong','/valid'],True)
 run('html_then_mirror',['/html','/valid'],True)
 run('redirect',['/redirect'],True)
 run('chunked_trailers',['/trailers'],True)
 run('all_missing',['/missing'],False)
 run('existing_output_preserved',['/valid'],False,present=True)
 run('unsafe_name',['/valid'],False,mapname='../test_map')
 run('cancel_during_stall',['/stall'],False,cancel=200)
 run('cancel_mid_transfer',['/slow'],False,cancel=200)
 run('stall_timeout',['/stall'],False)
 run('resume',['/resume'],True)
 run('range_ignored_restarts',['/restart'],True)
 run('wrong_range_rejected',['/bad-range'],False)
 run('changed_etag_rejected',['/changed-etag'],False)
 run('last_modified_resume',['/last-modified'],True)
 run('http_disabled',['/valid'],False,config='allow_http=0\n')
 with concurrent.futures.ThreadPoolExecutor(max_workers=4) as ex:list(ex.map(lambda i:run(f'concurrent_{i}',['/zip'],True),range(4)))
 d=root/'same_output';d.mkdir();(d/'map_fallback.ini').write_text('enabled=0\nretries=0\n');target=d/'result.map'
 def same(i):return subprocess.run([runner,str(d),str(target),'test_map','-1',base+'/zip'],capture_output=True,text=True,timeout=10)
 with concurrent.futures.ThreadPoolExecutor(max_workers=4) as ex:rs=list(ex.map(same,range(4)))
 assert sum(r.returncode==0 for r in rs)==1,[r.stdout for r in rs]
 assert target.read_bytes()==valid and not list(d.glob('*.transfer-*'))
 results.append({'name':'same_output_concurrent_no_overwrite','passed':True,'processes':4,'successful_writers':1})
 # An unused local port tests an actual TCP connection refusal, not global Internet state.
 sock=socket.socket();sock.bind(('127.0.0.1',0));port=sock.getsockname()[1];sock.close()
 d=root/'connection_refused';d.mkdir();(d/'map_fallback.ini').write_text('enabled=0\nretries=0\n');target=d/'result.map'
 r=subprocess.run([runner,str(d),str(target),'test_map','-1',f'http://127.0.0.1:{port}/valid'],capture_output=True,text=True,timeout=5)
 assert r.returncode==1 and not target.exists() and not list(d.glob('*.transfer-*'))
 results.append({'name':'tcp_connection_refused','passed':True,'result':r.stdout.strip()})
 d=root/'tls_untrusted';d.mkdir();(d/'map_fallback.ini').write_text('enabled=0\nretries=0\n');target=d/'result.map'
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(d/'key.pem'),'-out',str(d/'cert.pem'),'-days','1','-subj','/CN=localhost'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 tls=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler);tls.daemon_threads=True
 ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(d/'cert.pem',d/'key.pem');tls.socket=ctx.wrap_socket(tls.socket,server_side=True)
 threading.Thread(target=tls.serve_forever,daemon=True).start()
 r=subprocess.run([runner,str(d),str(target),'test_map','-1',f'https://localhost:{tls.server_port}/valid'],capture_output=True,text=True,timeout=10)
 tls.shutdown();tls.server_close()
 assert r.returncode==1 and not target.exists() and not list(d.glob('*.transfer-*'))
 log=(d/'map_fallback.log').read_text();assert 'SSL' in log or 'certificate' in log.lower(),log
 results.append({'name':'untrusted_https_certificate_rejected','passed':True,'result':r.stdout.strip()})
 for d in root.iterdir():
  if d.is_dir() and (d/'map_fallback.log').exists():
   out=evidence/d.name;out.mkdir(exist_ok=True);(out/'map_fallback.log').write_bytes((d/'map_fallback.log').read_bytes())
 for name,needle in [('all_missing','outcome=not_found'),('wrong_range_rejected','invalid_content_range'),('changed_etag_rejected','resume_validator_mismatch'),('invalid_identity_then_mirror','PAYLOAD_REJECT'),('untrusted_https_certificate_rejected','')]:
  if name=='untrusted_https_certificate_rejected':name='tls_untrusted'
  content=(evidence/name/'map_fallback.log').read_text(encoding='utf-8')
  assert needle in content,(name,needle,content)
 for path in archive_payloads:
  if 'encrypted' in path:
   content=(evidence/path[1:]/'map_fallback.log').read_text(encoding='utf-8').lower()
   assert 'encrypt' in content or 'passphrase' in content,(path,content)
for p in ['/resume','/restart','/bad-range','/changed-etag','/last-modified']:
 subset=[r for r in requests if r['path']==p];assert len(subset)==2 and subset[-1]['range']=='bytes=4096-' and subset[-1]['if_range'],(p,subset)
server.shutdown()
report={'kind':'native '+platform.system()+' engine HTTP integration; development harness only','tests':results,'requests':requests,'passed':len(results),'failed':0}
(evidence/'engine-integration-results.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':len(results),'failed':0}))
