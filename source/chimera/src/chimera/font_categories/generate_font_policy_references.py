"""Regenerate scalar-only references. No Halo files, maps or images are needed."""
from pathlib import Path
import json

def main():
    folder=Path(__file__).resolve().parent
    data=json.loads((folder/'font_policy_references.json').read_text(encoding='utf8'))
    rows=data['records']
    if data.get('schema_version')!=1 or len(rows)!=data['reference_records']:
        raise ValueError('Invalid scalar-reference schema')
    lines=['// SPDX-License-Identifier: GPL-3.0-only',
           '// Scalar identity only. No original tag data, glyphs or pixels.',
           'constexpr FontCategories::FontPolicy::Reference font_policy_references[] = {']
    for row in rows:
        if any(len(row[field])!=64 or any(c not in '0123456789abcdef' for c in row[field])
               for field in ('header_sha256','tag_sha256')):
            raise ValueError('Expected SHA-256 scalar')
        if not row['name'] or len(row['name'])>31 or any(c not in 'abcdefghijklmnopqrstuvwxyz0123456789_-' for c in row['name']):
            raise ValueError('Invalid map identifier')
        if not 2048<=row['tag_offset']<=0xffffffff or not 0<row['tag_size']<=64*1024*1024:
            raise ValueError('Unbounded reference region')
        lines.append('    {"'+row['header_sha256']+'","'+row['tag_sha256']+'","'+row['name']+'",'+str(row['tag_offset'])+'U,'+str(row['tag_size'])+'U},')
    lines+=['};','']
    target=folder/'font_policy_references.inc'
    target.write_bytes('\n'.join(lines).encode('utf8'))
    print('Generated',len(rows),'scalar references')

if __name__=='__main__':main()
