"""Restore evidenced navy shadows from OUR vector masks and scalar style only.

No native texture pixels are read. Body geometry, high-coverage colours/alpha,
and the approved main-six/selected images remain unchanged. Requires the same
Pillow authoring environment as other UI generators, plus NumPy for arithmetic.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import numpy as np
from PIL import Image, ImageFilter

def apply_halo(raw: bytes, width: int, height: int, style: dict) -> bytes:
    if not style.get('active'):
        return raw
    if len(raw)!=width*height*4:
        raise ValueError('Invalid own-body image')
    scale=width/style['native_width']
    if scale not in (2,4) or height!=style['native_height']*scale:
        raise ValueError('Invalid output scale')
    image=Image.frombytes('RGBA',(width,height),raw,'raw','BGRA')
    source=np.asarray(image).astype(np.float32)
    coverage=np.clip(source[:,:,3]/style['body_peak_alpha'],0,1)
    mask=Image.fromarray(np.rint(coverage*255).astype('uint8'))
    radius=round(style['spread']*scale)
    if radius:
        mask=mask.filter(ImageFilter.MaxFilter(radius*2+1))
    blur=mask.filter(ImageFilter.GaussianBlur(tuple(s*scale for s in style['sigma'])))
    moved=Image.new('L',image.size)
    moved.paste(blur,tuple(round(s*scale) for s in style['offset']))
    halo=np.asarray(moved).astype(np.float32)
    maximum=float(halo.max())
    if maximum<=0:
        raise ValueError('Empty own shadow')
    # Explicit normalization is essential: a wide blur lowers the raw peak.
    halo*=style['peak_alpha']/maximum
    left,top,right,bottom=[round(v*scale) for v in style['halo_bounds']]
    if not(0<=left<right<=width and 0<=top<bottom<=height):
        raise ValueError('Invalid scalar shadow extent')
    valid=np.zeros((height,width),dtype=bool);valid[top:bottom,left:right]=True
    halo[~valid]=0
    halo=np.minimum(halo,style['peak_alpha'])*(1-coverage)
    alpha=source[:,:,3]+halo
    numerator=source[:,:,:3]*source[:,:,3,None]+halo[:,:,None]*np.asarray(style['colour'],dtype=np.float32)
    rgb=np.zeros_like(numerator)
    np.divide(numerator,alpha[:,:,None],out=rgb,where=alpha[:,:,None]>0)
    result=np.concatenate((rgb,alpha[:,:,None]),axis=2)
    result=np.rint(result).clip(0,255).astype('uint8')
    result[coverage>=.999]=source[coverage>=.999].astype('uint8')
    return Image.fromarray(result,'RGBA').tobytes('raw','BGRA')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--catalog',type=Path,required=True)
    parser.add_argument('--styles',type=Path,required=True)
    parser.add_argument('--input',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args();catalog=json.loads(args.catalog.read_text(encoding='utf-8'))
    styles=json.loads(args.styles.read_text(encoding='utf-8'))['styles']
    lookup={(s['language'],s['label'],s['frame']):s for s in styles}
    if len(lookup)!=424:
        raise ValueError('Expected424 scalar pure-title styles')
    args.output.mkdir(parents=True,exist_ok=True);records=[]
    for language in catalog['languages']:
        for label in catalog['labels']:
            for frame in range(label['frame_count']):
                style=lookup[(language,label['id'],frame)]
                stem=f"{language}-{label['path'].split(chr(92))[-1]}-{frame}-gdi.argb"
                raw=(args.input/stem).read_bytes()
                rendered=apply_halo(raw,style['native_width']*4,style['native_height']*4,style)
                (args.output/stem).write_bytes(rendered)
                records.append({'language':language,'label':label['id'],'frame':frame,'halo':bool(style['active']),
                                'body_sha256':hashlib.sha256(raw).hexdigest(),'output_sha256':hashlib.sha256(rendered).hexdigest()})
    shutil.copyfile(args.input/'references.tsv',args.output/'references.tsv')
    metadata={'frames':424,'halo_frames':sum(s['halo'] for s in records),'origin':'OUR vector glyph mask only, own spread/Gaussian navy shadow using scalar native colour/opacity/extent; no original bitmap pixels',
              'style_sha256':hashlib.sha256(args.styles.read_bytes()).hexdigest(),'records':records}
    (args.output/'navy_halo_provenance.json').write_text(json.dumps(metadata,indent=2)+'\n',encoding='utf-8')
    print(f"NAVY_HALO_OWN_PASS frames=424 halo_frames={metadata['halo_frames']}")
if __name__=='__main__':main()
