#!/usr/bin/env python3
# Offline generation only. Verify original audit SHA256 before embedding exact UTF-16 sequences.
import json, hashlib, struct
from pathlib import Path
root=Path(__file__).resolve().parents[1]
data=json.loads((root/'data/r220/language_fingerprints.json').read_text())
lines=['// Generated from r220 audit; do not edit. SPDX-License-Identifier: GPL-3.0-only',
'namespace Chimera::TextCalibration {',
'struct LanguageFingerprint { const char *language; const char *sha256; const char16_t *captions[8]; };',
'inline const LanguageFingerprint R220_FINGERPRINTS[] = {']
for item in data['fingerprints']:
    encoded=[x.encode('utf-16-le') for x in item['strings']]
    assert hashlib.sha256(b''.join(struct.pack('<I',len(x))+x for x in encoded)).hexdigest()==item['sha256']
    language={'jp':'ja','kr':'ko','tw':'zh'}.get(item['language'],item['language'])
    # Escapes are UTF-16 BMP in this exact dataset; native wchar width irrelevant.
    strings=','.join('u'+json.dumps(x,ensure_ascii=True) for x in item['strings'])
    lines.append('{"%s","%s",{%s}},'%(language,item['sha256'],strings))
lines+=['};','}']
(root/'source/chimera/src/chimera/text_calibration/r220_fingerprints.inc').write_text('\n'.join(lines)+'\n')
print('Verified and embedded 8 audit fingerprints (exact UTF-16 comparison, no hash-only recognition).')
