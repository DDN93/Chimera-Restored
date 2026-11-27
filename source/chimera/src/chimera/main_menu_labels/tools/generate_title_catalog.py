"""Generate scalar title/caption metadata; never reads original game pixels."""
from __future__ import annotations
import argparse
import json
from pathlib import Path

def literal(value: str, wide: bool = False) -> str:
    return ('L' if wide else '') + json.dumps(value, ensure_ascii=True)

def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--catalog', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    data = json.loads(args.catalog.read_text(encoding='utf-8'))
    labels, languages = data['labels'], data['languages']
    if len(labels) != 42 or len(languages) != 8:
        raise ValueError('Expected42 reviewed pure bitmap labels and8 languages')
    offsets, offset = [], 0
    for index, label in enumerate(labels):
        if label['id'] != index or label['frame_count'] not in (1, 2):
            raise ValueError('Noncanonical label order or frame count')
        if len(set(label['captions'])) != 8:
            raise ValueError('Missing caption language')
        for language in languages:
            captions = label['captions'][language]
            if len(captions) != label['frame_count'] or any(not c or len(c) > 96 for c in captions):
                raise ValueError('Invalid caption')
        offsets.append(offset)
        offset += label['frame_count']
    if offset != 53:
        raise ValueError('Expected53 frames per language')
    lines = ['// SPDX-License-Identifier: GPL-3.0-only',
             '// Generated scalar captions/paths only; no original glyph pixels.',
             'static constexpr const char *title_paths[] = {']
    lines += ['    ' + literal(label['path']) + ',' for label in labels]
    lines += ['};', 'static constexpr unsigned title_frame_counts[] = {',
              '    ' + ', '.join(str(label['frame_count']) for label in labels), '};',
              'static constexpr unsigned title_frame_offsets[] = {',
              '    ' + ', '.join(map(str, offsets)), '};',
              'static constexpr bool title_selected_states[] = {',
              '    ' + ', '.join('true' if label['selected_second_frame'] else 'false' for label in labels), '};',
              'static constexpr const wchar_t *title_captions[8][42][2] = {']
    for language in languages:
        lines.append('    { // ' + language)
        for label in labels:
            captions = [literal(c, True) for c in label['captions'][language]]
            captions += ['nullptr'] * (2 - len(captions))
            lines.append('        {' + ', '.join(captions) + '},')
        lines.append('    },')
    lines += ['};', 'static constexpr unsigned title_frames_per_language = 53;']
    args.output.write_text('\n'.join(lines) + '\n', encoding='ascii')
    print('TITLE_CATALOG_PASS labels42 frames424 languages8')

if __name__ == '__main__':
    main()
