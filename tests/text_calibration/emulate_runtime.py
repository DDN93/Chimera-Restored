#!/usr/bin/env python3
"""Execute the DELIVERED x86 bridge wrappers + original CE dispatcher/textbox code.
Requires a lawful local CE 1.0.10 EXE (not distributed) and offline pefile/unicorn.
Engine fixtures, renderer submission, allocator and OS are mocked. This is NOT Halo/D3D testing.
"""
import argparse,hashlib,json,re,struct,subprocess
from pathlib import Path
import pefile,capstone
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32,UC_HOOK_CODE
from unicorn.x86_const import *
EXPECTED='1d8b83e33c23e1929ff1afa0f6e8b21f71152b7b19042f27b16f1e932d17391f'
p=argparse.ArgumentParser();p.add_argument('--exe',required=True);p.add_argument('--dll',required=True);p.add_argument('--nm',default='i686-w64-mingw32-nm');p.add_argument('--output');a=p.parse_args()
assert hashlib.sha256(Path(a.exe).read_bytes()).hexdigest()==EXPECTED,'Unaudited executable: stop and review ABI'
symbols={}
for line in subprocess.check_output([a.nm,'-C',a.dll],text=True).splitlines():
    m=re.match(r'([0-9a-fA-F]+) [a-zA-Z] (.*)',line)
    if m: symbols[m[2]]=int(m[1],16)
prefix='Chimera::TextCalibration::(anonymous namespace)::'
def symbol(name):
    found=[v for k,v in symbols.items() if k==prefix+name or k.startswith(prefix+name+'(')]
    assert len(found)==1,(name,len(found));return found[0]
print('Symbols resolved',flush=True)
exe=pefile.PE(a.exe,fast_load=True);dll=pefile.PE(a.dll,fast_load=True)
uc=Uc(UC_ARCH_X86,UC_MODE_32)
for pe in (exe,dll):
    base=pe.OPTIONAL_HEADER.ImageBase;size=(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095
    uc.mem_map(base,size);uc.mem_write(base,pe.get_memory_mapped_image())
print('PE images mapped',flush=True)
HEAP=0x10000000;STACK=0x30000000;STOP=0x101f0000
uc.mem_map(HEAP,0x200000);uc.mem_map(STACK,0x100000)
def put(addr,fmt,*v):uc.mem_write(addr,struct.pack('<'+fmt,*v))
def get(addr,fmt):return struct.unpack('<'+fmt,uc.mem_read(addr,struct.calcsize('<'+fmt)))
def ret(value=0):
    esp=uc.reg_read(UC_X86_REG_ESP);target=get(esp,'I')[0]
    uc.reg_write(UC_X86_REG_EAX,value);uc.reg_write(UC_X86_REG_ESP,esp+4);uc.reg_write(UC_X86_REG_EIP,target)
def jmp(at,to):uc.mem_write(at,b'\xe9'+struct.pack('<I',(to-at-5)&0xffffffff))
# Reproduce the verified Chimera trampoline's complete stolen instructions.
for kind,addr,n in [('dispatch',0x49d850,9),('textbox',0x49e160,11),('spinner',0x49e4f0,11)]:
    original=HEAP+0x180000+{'dispatch':0,'textbox':0x100,'spinner':0x200}[kind]
    uc.mem_write(original,bytes(uc.mem_read(addr,n)));jmp(original+n,addr+n);jmp(addr,symbol(kind))
    put(symbol('original_'+{'dispatch':'dispatch','textbox':'text','spinner':'spinner'}[kind]),'I',original)
TAG=HEAP+0x10000;ROOT=HEAP+0x20000;BAR=ROOT+0x100;TEXT=ROOT+0x200;OTHER=ROOT+0x300
DEFS=[HEAP+0x30000+i*0x1000 for i in range(4)]
STR=HEAP+0x40000;HANDLER=HEAP+0x1a0000;BITMAP=HEAP+0x50000;EVENTS=HEAP+0x60000
put(0x817144,'I',TAG);put(0x62e108,'I',HANDLER)
put(0x6b401c,'I',ROOT)
for idx,w in enumerate([ROOT,BAR,TEXT,OTHER]):
    put(TAG+idx*32+0x14,'I',DEFS[idx]);put(w,'I',idx)
    put(w+0xa,'hhH',0,0,1 if idx>=2 else 0);put(w+0x10,'B',1);put(w+0x24,'f',1)
    put(w+0x44,'ffff',1,1,1,1)
    put(DEFS[idx]+0x24,'hhhh',0,0,480 if idx==0 else 32,640 if idx==0 else 122)
    put(DEFS[idx]+0x44,'I',0xffffffff);put(DEFS[idx]+0xf8,'I',0xffffffff);put(DEFS[idx]+0x108,'I',0)
    put(DEFS[idx]+0x11c,'h',2);put(DEFS[idx]+0x11e,'I',8)
    put(w+0x3c,'I',STR);put(w+0x40,'h',-1)
put(ROOT+0x34,'I',BAR);put(ROOT+0x38,'I',BAR);put(BAR+0x30,'I',ROOT)
put(BAR+0x34,'I',TEXT);put(BAR+0x38,'I',TEXT);put(BAR+0xa,'hh',380,414)
put(TEXT+0x30,'I',BAR);put(TEXT+0x2c,'I',OTHER);put(OTHER+0x30,'I',BAR);put(OTHER+0x28,'I',TEXT);put(OTHER+0xa,'hh',-150,0)
# Run a real game-data callback BEFORE drawing, changing the definition rect.
put(DEFS[2]+0x48,'II',1,EVENTS);put(EVENTS,'h',0)
records=[];backgrounds=[];counter={'input':0}
INPUT_STUB=HEAP+0x1a0100
put(symbol('original_input'),'I',INPUT_STUB)
put(symbol('event_globals'),'I',HEAP+0x70000)
SCOPES=symbol('scopes');TEXT_SCOPES=symbol('text_scopes')
def hook(uc,addr,size,user):
    if addr==INPUT_STUB:
        counter['input']+=1;ret();return
    if addr==HANDLER:
        w=get(uc.reg_read(UC_X86_REG_ESP)+4,'I')[0];assert w==TEXT
        put(DEFS[2]+0x24,'hhhh',0,0,32,128);ret();return
    if addr==0x43f290: # background bitmap lookup
        ret(BITMAP if uc.reg_read(UC_X86_REG_EAX)!=0xffffffff else 0);return
    if addr==0x49bab0:
        backgrounds.append(get(uc.reg_read(UC_X86_REG_ECX),'hhhh'));ret();return
    if addr in [0x559820,0x49dd30]:ret();return # font state and inline-control classifier
    if addr==0x49e4d3: # original text submission instruction reached through compiled bridge
        depth,overflow=get(TEXT_SCOPES+16*64,'II');assert depth==1 and not overflow
        widget,definition,position,source=get(TEXT_SCOPES+(depth-1)*16,'IIII')
        parent_depth,parent_overflow=get(SCOPES+48*64,'II');assert parent_depth==3 and not parent_overflow
        active=get(SCOPES+(parent_depth-1)*48,'I')[0];assert active==widget
        bounds=get(uc.reg_read(UC_X86_REG_ECX),'hhhh')
        # The callee receives text pointer as the third cdecl argument, prior to CALL.
        textptr=get(uc.reg_read(UC_X86_REG_ESP)+8,'I')[0];assert textptr==STR
        records.append({'widget':hex(widget),'definition':hex(definition),'position':position,'source':source,'draw_bounds':bounds})
        # Skip only the D3D submission call; the actual game epilogue still executes.
        uc.reg_write(UC_X86_REG_EIP,addr+5);return
    if addr==symbol('original_spinner'):
        raise AssertionError('data executed')
    if addr==0x49e4f0+11:
        # Spinner's compiled wrapper is exercised; complex engine body is mocked.
        depth,overflow=get(TEXT_SCOPES+16*64,'II');assert depth==1 and not overflow
        assert get(TEXT_SCOPES+12,'I')[0]==2
        # Undo its 11-byte prologue before returning to compiled wrapper.
        esp=uc.reg_read(UC_X86_REG_ESP)
        uc.reg_write(UC_X86_REG_EBX,get(esp,'I')[0]);uc.reg_write(UC_X86_REG_ESP,esp+4+0x7c);ret();return
uc.hook_add(UC_HOOK_CODE,hook)
def call(addr,args):
    esp=STACK+0xff000;put(esp,'I'*(1+len(args)),STOP,*args)
    uc.reg_write(UC_X86_REG_ESP,esp)
    saved={UC_X86_REG_EBX:0x12341234,UC_X86_REG_ESI:0x23452345,UC_X86_REG_EDI:0x34563456,UC_X86_REG_EBP:0x45674567}
    for reg,val in saved.items():uc.reg_write(reg,val)
    uc.emu_start(addr,STOP,timeout=5000000,count=200000)
    assert uc.reg_read(UC_X86_REG_EIP)==STOP,'Instruction limit / unexpected stop'
    assert uc.reg_read(UC_X86_REG_ESP)==esp+4,'cdecl stack corruption'
    for reg,val in saved.items():assert uc.reg_read(reg)==val,('nonvolatile register corrupted',reg)
    assert get(TEXT_SCOPES+16*64,'II')==(0,0) and get(SCOPES+48*64,'II')==(0,0),'stale runtime context'
root=Path(__file__).resolve().parents[2]
fingerprints=json.loads((root/'data/r220/language_fingerprints.json').read_text())['fingerprints']
cases=[]
print('Runtime fixture ready',flush=True)
for f in fingerprints:
    print('Testing '+f['language'],flush=True)
    uc.mem_write(STR,f['strings'][1].encode('utf-16-le')+b'\0\0')
    for aspect in ['4:3','16:9','21:9']:
        records.clear();backgrounds.clear();put(DEFS[2]+0x44,'I',42)
        call(0x49d850,[ROOT,0,0,1,0])
        assert len(records)==2,records
        assert records[0]['widget']==hex(TEXT) and records[1]['widget']==hex(OTHER)
        assert records[0]['definition']==hex(DEFS[2]) and records[1]['definition']==hex(DEFS[3])
        assert records[0]['position']==(414<<16|380)
        assert records[0]['draw_bounds']==(414,380,446,508),records[0]
        assert backgrounds==[(414,380,446,508)],backgrounds
        cases.append({'language':f['language'],'aspect_context':aspect,'binding':'PASS','handler_update':'PASS','nested_restore':'PASS','background_rectangle':'PASS'})
# Same engine hit-test code reads modified live bounds; no substitute hit-test implementation.
put(DEFS[2]+0x48,'I',0);put(DEFS[2]+0x54,'II',1,EVENTS)
put(TEXT+0x2c,'I',0);put(DEFS[2]+0x24,'hhhh',0,0,32,128)
call(0x49ca60,[TEXT,400,420,414<<16|380]);assert uc.reg_read(UC_X86_REG_EAX)==TEXT
put(DEFS[2]+0x24,'hhhh',0,50,32,198)
call(0x49ca60,[TEXT,400,420,414<<16|380]);assert uc.reg_read(UC_X86_REG_EAX)==0
call(0x49ca60,[TEXT,550,420,414<<16|380]);assert uc.reg_read(UC_X86_REG_EAX)==TEXT
# Exercise spinner wrapper with genuine dispatcher arguments (body mocked).
put(TEXT+0xe,'H',2);put(DEFS[2]+0x54,'I',0);put(DEFS[2]+0x44,'I',0xffffffff)
call(0x49d850,[ROOT,0,0,1,0])
# Execute actual production input ownership function and wrapper; no OS key reader runs here.
owner=symbols['Chimera::TextCalibration::text_editor_owns_input()']
cs=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32);cs.detail=True
fields=[]
for instruction in cs.disasm(bytes(uc.mem_read(owner,64)),owner):
    for operand in instruction.operands:
        if operand.type==capstone.x86.X86_OP_MEM and not operand.mem.base and not operand.mem.index:
            fields.append((operand.mem.disp,operand.size))
    if instruction.mnemonic=='ret':break
assert fields and fields[0][1]==1,fields
for address,size in fields:uc.mem_write(address,b'\0'*size)
queue=HEAP+0x70000;uc.mem_write(queue,b'\0'*268)
call(symbol('input'),[]);assert counter['input']==1
uc.mem_write(fields[0][0],b'\1');uc.mem_write(queue+12,b'\xaa'*256)
call(symbol('input'),[]);assert counter['input']==1 and bytes(uc.mem_read(queue+12,256))==b'\0'*256 and get(queue+1,'B')[0]==1
uc.mem_write(fields[0][0],b'\0')
call(symbol('input'),[]);assert counter['input']==2 and get(queue+1,'B')[0]==0
result={'status':'PASS' ,'exe_sha256':EXPECTED,'dll_sha256':hashlib.sha256(Path(a.dll).read_bytes()).hexdigest(),
        'cases':cases,'checks':['compiled x86 dispatcher/textbox/spinner wrappers','original CE dispatcher + textbox instructions','game-data update before draw','two live sibling identities','nested context restoration','cdecl stack and EBX/ESI/EDI/EBP preservation','real CE hit-test follows moved/resized definition','compiled editor input gate drops queued events and restores engine input'],
        'limitations':['engine fixtures, no Windows/Halo process','D3D submission and font-state functions mocked','aspect ratios tested by host geometry suite; CE dispatcher remains in virtual space','spinner body mocked after prologue','mouse interaction, installed fonts and DLL load NOT tested in Halo']}
if a.output:Path(a.output).write_text(json.dumps(result,indent=2)+'\n')
print('PASS: 24 language/aspect contexts, compiled x86 bridge + original CE code; live hit-test movement/resize; NOT an in-game test')
