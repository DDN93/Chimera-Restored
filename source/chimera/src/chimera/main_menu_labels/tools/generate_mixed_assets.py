"""Regenerate owned title strips from scalar geometry and licensed vector fonts.

Run renderer from a directory containing the release fonts/ folder. Original
Halo pixels are neither needed nor accepted by this generator.
"""
from pathlib import Path
from PIL import Image, ImageFilter
import argparse, hashlib, json, struct, subprocess
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--references',type=Path,required=True)
    ap.add_argument('--renderer',type=Path,required=True)
    ap.add_argument('--work',type=Path,required=True)
    ap.add_argument('--zstd',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args(); work=a.work.resolve(); work.mkdir(exist_ok=True,parents=True)
    records=json.loads(a.references.read_text(encoding='utf8'))
    assert len(records)==16
    text=[]
    for r in records:
        text.append(' '.join(map(str,[r['language'],r['label'],r['clear_rows'],r['blue'],r['peak_alpha'],*r['core']]))+' '+json.dumps(r['caption'],ensure_ascii=False))
    tsv=work/'mixed-references.tsv';tsv.write_text('\n'.join(text)+'\n',encoding='utf8')
    subprocess.run([str(a.renderer.resolve()),str(tsv),str(work)],check=True,cwd=work)
    blob=bytearray(); table=[]; hashes=[]
    for r in records:
        raw=(work/f"{r['language']}-{r['label']}.argb").read_bytes()
        width,height=2048,r['clear_rows']*2
        assert len(raw)==width*height*4
        image=Image.frombytes('RGBA',(width,height),raw,'raw','BGRA')
        alpha=image.getchannel('A'); shadow=alpha.filter(ImageFilter.GaussianBlur(20)).point(lambda x:min(225,x*2))
        # Generate the same navy shadow family as the original lettering,
        # using only the newly generated vector mask as input.
        back=Image.new('RGBA',image.size,(1,25,48,0));back.putalpha(shadow)
        rendered=Image.alpha_composite(back,image)
        raw=rendered.tobytes('raw','BGRA')
        path=work/f"{r['language']}-{r['label']}-owned.argb";path.write_bytes(raw)
        compressed=path.with_suffix('.zst')
        subprocess.run([str(a.zstd.resolve()),'-q','-f','-19',str(path),'-o',str(compressed)],check=True)
        data=compressed.read_bytes(); table.append(f"{{UINT64_C({r['fingerprint']}),{r['clear_rows']},{len(blob)},{len(data)}}}")
        blob.extend(data)
        hashes.append({'language':r['language'],'label':r['label'],'sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw),'compressed':len(data)})
        rendered.save(work/f"{r['language']}-{r['label']}-owned.png")
    lines=['// Generated from owned vector lettering; contains no Halo pixels.','constexpr unsigned char mixed_data[]={']
    lines.extend(','.join(f'0x{x:02x}' for x in blob[i:i+24])+',' for i in range(0,len(blob),24))
    lines+=['};','constexpr MixedAsset mixed_assets[]={',',\n'.join(table),'};']
    a.output.write_text('\n'.join(lines)+'\n',encoding='ascii')
    a.output.with_suffix('.json').write_text(json.dumps({'frames':hashes,'compressed_bytes':len(blob),'source':'owned vector letters and own shadow; scalar references only'},indent=2),encoding='utf8')
    print(json.dumps({'mixed_frames':len(hashes),'compressed_bytes':len(blob)}))
if __name__=='__main__': main()
