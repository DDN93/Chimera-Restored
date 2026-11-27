"""Author a small geometric14-segment alphabet; no native pixel/font inputs.

Requires Pillow only for polygon antialiasing. Zstandard is the existing
toolchain command supplied explicitly. Captions/rectangles are scalar metadata.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import unicodedata
from PIL import Image, ImageDraw

# Independently authored segment skeleton, x0..1,y0..2, with split middle bar.
SEGMENTS={
    'a':((0,0),(1,0)), 'b':((1,0),(1,1)), 'c':((1,1),(1,2)),
    'd':((0,2),(1,2)), 'e':((0,1),(0,2)), 'f':((0,0),(0,1)),
    'g':((0,1),(.5,1)), 'n':((.5,1),(1,1)),
    'h':((0,0),(.5,1)), 'i':((.5,0),(.5,1)),
    'j':((1,0),(.5,1)), 'k':((.5,1),(1,2)),
    'l':((.5,1),(.5,2)), 'm':((.5,1),(0,2)),
}
GLYPHS={
    'A':'abcefg n','B':'abcdefgn','C':'adef','D':'abcdef',
    'E':'adefgn','F':'aefgn','G':'acdefn','H':'bcefgn',
    'I':'ef','J':'bcde','K':'efjk','L':'def','M':'bcefhj',
    'N':'bcefhk','O':'abcdef','P':'abefgn','R':'abefgnk',
    'S':'acdfgn','T':'ail','U':'bcdef','V':'bfmk','Z':'adjm',
}
LANGUAGES=('de','en','es','fr','it','jp','kr','tw')
def sha(data):return hashlib.sha256(data).hexdigest()
def bar(first,second,width=.19):
    dx,dy=second[0]-first[0],second[1]-first[1];length=math.hypot(dx,dy)
    ux,uy=dx/length,dy/length;nx,ny=-uy,ux;gap=.035
    a=(first[0]+ux*gap,first[1]+uy*gap)
    b=(second[0]-ux*gap,second[1]-uy*gap);half=width/2
    bevel=half*.5
    return [(a[0]+nx*bevel,a[1]+ny*bevel),
            (a[0]+ux*bevel+nx*half,a[1]+uy*bevel+ny*half),
            (b[0]-ux*bevel+nx*half,b[1]-uy*bevel+ny*half),
            (b[0]+nx*bevel,b[1]+ny*bevel),
            (b[0]-nx*bevel,b[1]-ny*bevel),
            (b[0]-ux*bevel-nx*half,b[1]-uy*bevel-ny*half),
            (a[0]+ux*bevel-nx*half,a[1]+uy*bevel-ny*half),
            (a[0]-nx*bevel,a[1]-ny*bevel)]
def lettering(text):
    polygons=[];offset=0.
    for character in text:
        if character==' ':offset+=.45;continue
        normalized=unicodedata.normalize('NFD',character);base=normalized[0]
        if character==':':
            glyph=[[(.35,y),(.49,y),(.49,y+.15),(.35,y+.15)] for y in (.72,1.7)]
            advance=.65
        else:
            if base not in GLYPHS:raise ValueError('Unsupported digital glyph '+character)
            glyph=[bar(*SEGMENTS[s]) for s in GLYPHS[base].replace(' ','')]
            if base=='V':glyph=[bar((0,0),(.5,2)),bar((.5,2),(1,0))]
            if '\u0301' in normalized:glyph.append(bar((.25,-.38),(.75,-.65),.13))
            advance=.6 if base=='I' else 1.38
        # Whole glyph/acute shares the original-style forward italic shear.
        polygons += [[(x+offset+.5*(2-y),y) for x,y in polygon] for polygon in glyph]
        offset+=advance
    return polygons
def render(asset):
    width,height=asset['target_width'],asset['target_height'];ss=4
    mask=Image.new('L',(width*ss,height*ss));draw=ImageDraw.Draw(mask)
    for line in asset['lines']:
        polygons=lettering(line['caption']);points=[p for polygon in polygons for p in polygon]
        left=min(x for x,y in points);top=min(y for x,y in points)
        right=max(x for x,y in points);bottom=max(y for x,y in points)
        x0,y0,x1,y1=[v*2 for v in line['core_bbox']]
        for polygon in polygons:
            fitted=[((x0+(x-left)*(x1-x0)/(right-left))*ss,(y0+(y-top)*(y1-y0)/(bottom-top))*ss) for x,y in polygon]
            draw.polygon(fitted,fill=255)
    mask=mask.resize((width,height),Image.Resampling.LANCZOS)
    # Native HUD A8Y8 uses matching luminance/alpha on antialiased edges.
    return Image.merge('RGBA',(mask,mask,mask,mask)).tobytes('raw','BGRA')
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--catalog',type=Path,required=True)
    parser.add_argument('--work',type=Path,required=True)
    parser.add_argument('--zstd',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args();catalog=json.loads(args.catalog.read_text(encoding='utf-8'))
    records={a['language']:a for a in catalog['assets']}
    if set(records)!=set(LANGUAGES):raise ValueError('Expected8 localized references')
    args.work.mkdir(parents=True,exist_ok=True);payload=bytearray();table=[];provenance=[]
    for lang in LANGUAGES:
        asset=records[lang];raw=render(asset)
        source=args.work/(lang+'-digital.argb');packed=source.with_suffix('.zst')
        source.write_bytes(raw)
        subprocess.run([str(args.zstd),'-q','-19','-f',str(source),'-o',str(packed)],check=True)
        compressed=packed.read_bytes()
        table.append((int(asset['reference'],16),len(payload),len(compressed)))
        payload.extend(compressed)
        provenance.append({**asset,'own_rgba_sha256':sha(raw),'own_compressed_sha256':sha(compressed),'compressed_bytes':len(compressed)})
    lines=['// SPDX-License-Identifier: GPL-3.0-only','// OUR independently authored14-segment vector letters only.','static constexpr DigitalAsset digital_assets[] = {']
    lines += [f'    {{UINT64_C(0x{reference:016x}),{offset}U,{size}U}},' for reference,offset,size in table]
    lines += ['};','static constexpr unsigned char digital_data[] = {']
    for i in range(0,len(payload),24):lines.append('    '+','.join(f'0x{v:02x}' for v in payload[i:i+24])+',')
    lines += ['};'];output=('\n'.join(lines)+'\n').encode('ascii');args.output.write_bytes(output)
    metadata={'origin':'Own geometric14-segment vector alphabet, chamfered strokes and italic shear; no native bitmap or proprietary font pixels',
              'assets':8,'payload_bytes':len(payload),'payload_sha256':sha(payload),'include_sha256':sha(output),
              'scalar_catalog_sha256':sha(args.catalog.read_bytes()),'frames':provenance}
    args.output.with_suffix('.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:metadata[k] for k in ('assets','payload_bytes','include_sha256')}))
if __name__=='__main__':main()
