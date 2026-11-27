"""Pack only authored HUD word overlays; original atlas pixels are never inputs."""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path

LANGUAGES = ('de','en','es','fr','it','jp','kr','tw')
SLOTS = ((44,0),(45,1),(45,2),(45,3),(46,0),(46,1))
def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()
def records(path: Path):
    catalog = json.loads(path.read_text(encoding='utf-8'))
    keyed = {(a['language'],a['label'],a['frame']):a for a in catalog['assets']}
    if len(keyed)!=48:
        raise ValueError('Expected48 reviewed atlas references')
    return [keyed[(language,label,frame)] for language in LANGUAGES for label,frame in SLOTS]
def stem(asset, index):
    return f"{asset['language']}-{asset['label']}-{asset['frame']}-{index:02d}"
def dimensions(overlay):
    x,y,right,bottom = overlay['erase_roi']
    left,top,r,b = overlay['core_bbox']
    if not (0<=x<=left<r<=right and 0<=y<=top<b<=bottom):
        raise ValueError('Invalid isolated word rectangle')
    return x,y,(right-x)*2,(bottom-y)*2,(left-x)*2,(top-y)*2,(r-x)*2,(b-y)*2
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--catalog',type=Path,required=True)
    parser.add_argument('--manifest-out',type=Path)
    parser.add_argument('--rendered',type=Path)
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    assets=records(args.catalog)
    if args.manifest_out:
        rows=[]
        for asset in assets:
            for index,overlay in enumerate(asset['overlays']):
                x,y,w,h,l,t,r,b=dimensions(overlay)
                expansion = overlay.get('stroke_expansion_percent', 0)
                if type(expansion) is not int or not 0 <= expansion <= 100:
                    raise ValueError('Stroke expansion must be an integer percent')
                caption = json.dumps(overlay['caption'], ensure_ascii=False)
                rows.append(f"{stem(asset,index)} {w} {h} {overlay['weight']} {l} {t} {r} {b} {caption} {expansion}")
        args.manifest_out.write_text('\n'.join(rows)+'\n',encoding='utf-8')
        print('ATLAS_MANIFEST_PASS overlays='+str(len(rows)))
    if not args.output:
        return
    if not args.rendered:
        raise ValueError('--rendered is required for packing')
    payload=bytearray();table=[];overlays=[];provenance=[]
    for asset in assets:
        first=len(overlays)
        for index,overlay in enumerate(asset['overlays']):
            name=stem(asset,index);x,y,w,h,*_=dimensions(overlay)
            raw=(args.rendered/(name+'.argb')).read_bytes()
            compressed=(args.rendered/(name+'.zst')).read_bytes()
            if len(raw)!=w*h*4 or not compressed or len(compressed)>len(raw):
                raise ValueError('Invalid own overlay '+name)
            overlays.append((x,y,w,h,len(payload),len(compressed)))
            payload.extend(compressed)
            provenance.append({'asset':name,'language':asset['language'],'label':asset['label'],'frame':asset['frame'],
                               'caption':overlay['caption'],'width':w,'height':h,'weight':overlay['weight'],
                               'erase_roi':overlay['erase_roi'],'core_bbox':overlay['core_bbox'],
                               'own_rgba_sha256':sha(raw),'own_compressed_sha256':sha(compressed),'compressed_bytes':len(compressed)})
            if expansion := overlay.get('stroke_expansion_percent'):
                provenance[-1]['stroke_expansion_percent'] = expansion
        table.append((LANGUAGES.index(asset['language']),asset['label'],asset['frame'],asset['native_width'],asset['native_height'],first,len(asset['overlays']),int(asset['reference'],16)))
    if len(overlays)!=296:
        raise ValueError('Expected296 reviewed word-line overlays')
    lines=['// SPDX-License-Identifier: GPL-3.0-only','// OUR Arimo vector words only; original HUD/weapon/controller art is not embedded.','static constexpr AtlasAsset atlas_assets[] = {']
    lines += [f'    {{{language}U,{label}U,{frame}U,{nw}U,{nh}U,{first}U,{count}U,UINT64_C(0x{reference:016x})}},' for language,label,frame,nw,nh,first,count,reference in table]
    lines += ['};','static constexpr AtlasOverlay atlas_overlays[] = {']
    lines += ['    {'+','.join(str(n)+'U' for n in row)+'},' for row in overlays]
    lines += ['};','static constexpr unsigned char atlas_data[] = {']
    for i in range(0,len(payload),24):
        lines.append('    '+','.join(f'0x{n:02x}' for n in payload[i:i+24])+',')
    lines += ['};']
    output=('\n'.join(lines)+'\n').encode('ascii')
    args.output.write_bytes(output)
    frame_provenance=[{'language':asset['language'],'label':asset['label'],'frame':asset['frame'],
                       'native_width':asset['native_width'],'native_height':asset['native_height'],
                       'target_width':asset['native_width']*2,'target_height':asset['native_height']*2,
                       'reference':asset['reference'],'overlays':len(asset['overlays'])} for asset in assets]
    info={'origin':'OUR Arimo regular/bold vector word overlays,2x native source geometry,A8Y8-compatible edge luminance/alpha; no original atlas pixels',
          'assets':48,'overlays':len(overlays),'payload_bytes':len(payload),'payload_sha256':sha(payload),
          'include_sha256':sha(output),'scalar_catalog_sha256':sha(args.catalog.read_bytes()),'frames':frame_provenance,'overlays_metadata':provenance}
    args.output.with_suffix('.json').write_text(json.dumps(info,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({key:info[key] for key in ('assets','overlays','payload_bytes','include_sha256')}))
if __name__=='__main__':
    main()
