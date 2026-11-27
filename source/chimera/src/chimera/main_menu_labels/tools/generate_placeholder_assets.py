"""Regenerate twelve legacy map-name labels using our vector words only."""
from pathlib import Path
from PIL import Image
import argparse,json,subprocess,hashlib
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--references',type=Path,required=True);p.add_argument('--renderer',type=Path,required=True)
    p.add_argument('--font',type=Path,required=True);p.add_argument('--work',type=Path,required=True)
    p.add_argument('--zstd',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();work=a.work.resolve();work.mkdir(exist_ok=True,parents=True)
    refs=json.loads(a.references.read_text(encoding='utf8'));assert len(refs)==12
    manifest=[]
    for r in refs:
        for i,line in enumerate(r['lines']):
            manifest.append(f"p{r['label']}-{i} 512 512 700 "+' '.join(str(x*4) for x in line['bounds'])+' '+json.dumps(line['caption']))
    tsv=work/'words.tsv';tsv.write_text('\n'.join(manifest)+'\n',encoding='utf8')
    subprocess.run([str(a.renderer.resolve()),str(tsv),str(work),str(a.font.resolve())],check=True)
    data=bytearray();table=[];info=[]
    for r in refs:
        own=Image.new('RGB',(512,512),'black')
        for i,line in enumerate(r['lines']):
            layer=Image.frombytes('RGBA',(512,512),(work/f"p{r['label']}-{i}.argb").read_bytes(),'raw','BGRA').convert('RGB')
            # Each vector line occupies its own scalar rectangle; union the
            # luminance masks over our constant black plate.
            from PIL import ImageChops
            own=ImageChops.lighter(own,layer)
        rgba=own.convert('RGBA');raw=rgba.tobytes('raw','BGRA')
        file=work/f"p{r['label']}-owned.argb";file.write_bytes(raw)
        packed=file.with_suffix('.zst');subprocess.run([str(a.zstd.resolve()),'-q','-f','-19',str(file),'-o',str(packed)],check=True)
        blob=packed.read_bytes()
        table.append('{'+json.dumps(r['path'])+f",UINT64_C({r['fingerprint']}),{len(data)},{len(blob)}"+'}')
        data.extend(blob);info.append({'label':r['label'],'path':r['path'],'sha256':hashlib.sha256(raw).hexdigest(),'compressed_bytes':len(blob)})
        rgba.save(work/f"p{r['label']}-owned.png")
    lines=['// Own vector labels, no original Halo picture pixels.','constexpr unsigned char placeholder_data[]={']
    lines.extend(','.join(f'0x{v:02x}' for v in data[i:i+24])+',' for i in range(0,len(data),24))
    lines+=['};','constexpr PlaceholderAsset placeholder_assets[]={',',\n'.join(table),'};']
    a.output.write_text('\n'.join(lines)+'\n',encoding='ascii')
    a.output.with_suffix('.json').write_text(json.dumps({'origin':'Own Arimo Bold vector words on constant black; twelve identical original references across eight languages','payload_bytes':len(data),'frames':info,'include_sha256':hashlib.sha256(a.output.read_bytes()).hexdigest(),'reference_metadata_sha256':hashlib.sha256(a.references.read_bytes()).hexdigest(),'font_sha256':hashlib.sha256(a.font.read_bytes()).hexdigest(),'language_aliases':['de','en','es','fr','it','jp','kr','tw']},indent=2),encoding='utf8')
    print(json.dumps({'own_assets':len(info),'payload_bytes':len(data)}))
if __name__=='__main__':main()
