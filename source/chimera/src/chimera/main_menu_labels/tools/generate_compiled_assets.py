"""Generate the embedded OUR-vector artwork table, never original Halo pixels.

The scalar metadata can be redistributed. To recreate the RGBA inputs without
the game, run vector_asset_tool --regenerate references.tsv <rgba-directory>
with the four licensed fonts in the current directory. Then compress those
RGBA files with compress_benchmark and run this script. Local original map
fixtures are optional inputs only to vector_asset_tool --export.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path

LANGUAGES=("de","en","es","fr","it","jp","kr","tw")
CATALOG=Path(__file__).with_name("native_titles_catalog.json")

def sha(data): return hashlib.sha256(data).hexdigest()

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--metadata",type=Path,required=True)
    ap.add_argument("--rgba",type=Path,required=True)
    ap.add_argument("--compressed",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    a=ap.parse_args()
    catalog=json.loads(CATALOG.read_text(encoding="utf-8"))
    labels=catalog["labels"]
    style_path=Path(__file__).with_name("native_halo_styles.json")
    shadow_provenance=json.loads((a.rgba/"navy_halo_provenance.json").read_text(encoding="utf-8"))
    if shadow_provenance["frames"]!=424 or shadow_provenance["style_sha256"]!=sha(style_path.read_bytes()):
        raise ValueError("Own navy-shadow stage is missing or does not match scalar styles")
    own_provenance={(r["language"],r["label"],r["frame"]):r for r in shadow_provenance["records"]}
    records={}
    for line in a.metadata.read_text(encoding="utf-8").splitlines():
        f=line.split()
        if len(f) not in (14,19): raise ValueError("Invalid reference metadata")
        lang,label,frame=f[0],int(f[1]),int(f[2])
        if lang not in LANGUAGES or not 0<=label<len(labels) or not 0<=frame<labels[label]["frame_count"]: raise ValueError("Unknown asset")
        key=(lang,label,frame)
        if key in records: raise ValueError("Duplicate asset")
        records[key]={"native_fingerprint":int(f[3],16),"peak_alpha":int(f[4]),"blue":int(f[5]),"core":list(map(int,f[6:10])),"full":list(map(int,f[10:14])),
                      "native_width":int(f[14]) if len(f)==19 else 256,"native_height":int(f[15]) if len(f)==19 else 64,
                      "width":int(f[16]) if len(f)==19 else 1024,"height":int(f[17]) if len(f)==19 else 256,
                      "selected":bool(int(f[18])) if len(f)==19 else bool(frame)}
    if len(records)!=424: raise ValueError("Expected exactly424 reviewed references")
    payload=bytearray(); entries=[]; provenance=[]
    for lang in LANGUAGES:
        for label,definition in enumerate(labels):
            for frame in range(definition["frame_count"]):
                ref=records[(lang,label,frame)]
                stem=f"{lang}-{definition['path'].split(chr(92))[-1]}-{frame}-gdi"
                raw=(a.rgba/(stem+".argb")).read_bytes()
                if sha(raw)!=own_provenance[(lang,label,frame)]["output_sha256"]:
                    raise ValueError("Own body/shadow provenance mismatch: "+stem)
                compressed=(a.compressed/(stem+".zst")).read_bytes()
                if len(raw)!=ref["width"]*ref["height"]*4 or not compressed or len(compressed)>len(raw): raise ValueError(stem)
                if ref["width"]!=ref["native_width"]*4 or ref["height"]!=ref["native_height"]*4: raise ValueError("Unexpected pure-title scale")
                entries.append((ref["native_fingerprint"],len(payload),len(compressed),ref["native_width"],ref["native_height"],ref["width"],ref["height"],stem))
                payload.extend(compressed)
                provenance.append({"language":lang,"label":label,"frame":frame,**ref,"rgba_sha256":sha(raw),"compressed_sha256":sha(compressed),"compressed_bytes":len(compressed)})
    lines=["// SPDX-License-Identifier: GPL-3.0-only","// Generated from OUR vector lettering; no original Halo bitmap pixels.","static constexpr CompiledAsset compiled_assets[] = {"]
    lines.extend(f'    {{UINT64_C(0x{h:016x}), {offset}U, {size}U, {nw}U, {nh}U, {w}U, {height}U}}, // {name}' for h,offset,size,nw,nh,w,height,name in entries)
    lines.extend(("};","static constexpr unsigned char compiled_data[] = {"))
    for start in range(0,len(payload),24):
        lines.append("    "+",".join(f"0x{b:02x}" for b in payload[start:start+24])+",")
    lines.append("};")
    output=("\n".join(lines)+"\n").encode("ascii")
    a.output.write_bytes(output)
    manifest={
        "artwork_origin":"GDI vector redraw from Chupathingy Titles / Source Han Sans K / Source Han Sans TC; Taiwanese menu headers use Noto Sans Mono CJK TC Regular, with own spread/Gaussian shadow from scalar original style, not native Halo glyph pixels",
        "format":"424 variable-size straight-alpha ARGB images at4x native title dimensions, Zstandard level19",
        "catalog_sha256":sha(CATALOG.read_bytes()),"halo_style_sha256":sha(style_path.read_bytes()),
        "halo_generator_sha256":sha(Path(__file__).with_name("restore_navy_halo.py").read_bytes()),
        "halo_provenance_sha256":sha(json.dumps(shadow_provenance,sort_keys=True,separators=(",",":"),ensure_ascii=True).encode("ascii")),
        "halo_provenance_encoding":"canonical-json-sort-keys-compact-ascii-no-newline",
        "halo_provenance":shadow_provenance,"halo_frames":shadow_provenance["halo_frames"],
        "tw_header_font":{"family":"Noto Sans Mono CJK TC","file":"fonts/NotoSansMonoCJKtc-Regular.otf","weight":400,"sha256":"82a040aed900bba51b5990bc158a86b264c8ad5071a2d8911e8696350e0794b3"},
        "payload_bytes":len(payload),"payload_sha256":sha(payload),"include_sha256":sha(output),
        "reference_metadata_sha256":sha(a.metadata.read_bytes()),"frames":provenance}
    a.output.with_suffix(".json").write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({"frames":424,"payload_bytes":len(payload),"source_include_bytes":len(output),"include_sha256":sha(output)}))

if __name__=="__main__": main()
