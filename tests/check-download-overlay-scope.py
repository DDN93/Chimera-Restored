"""Verify the explicitly allowed map_loading.cpp presentation-only exception.

The downloader engine, security, install/reconnect/cancellation lifecycle and
the rest of map_loading.cpp must remain byte-identical to the task checkpoint.
No game/deployment/network operation is performed.
"""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import collections
import re
import zipfile


def digest(value):
    return hashlib.sha256(value).hexdigest()


def check(value, reason):
    if not value:
        raise ValueError(reason)


def piece(value, start, end):
    first = value.index(start)
    return value[first:value.index(end, first)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--checkpoint', type=Path, required=True)
    parser.add_argument('--expected-checkpoint-sha256', required=True)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    check(not args.output.exists(), 'Choose a NEW proof output; never overwrite evidence')
    checkpoint_data = args.checkpoint.read_bytes()
    check(digest(checkpoint_data) == args.expected_checkpoint_sha256.lower(), 'Checkpoint ZIP SHA mismatch')
    relative = 'source/chimera/src/chimera/map_loading/map_loading.cpp'
    with zipfile.ZipFile(args.checkpoint) as archive:
        matches = [name for name in archive.namelist() if name.endswith(relative)]
        check(len(matches) == 1, 'Checkpoint must have one exact map_loading.cpp source')
        before = archive.read(matches[0])
    after = args.source.read_bytes()
    include = b'#include "download_overlay_layout.hpp"\n'
    check(include not in before and after.count(include) == 1, 'Only the explicit overlay helper include is permitted')
    normalized = after.replace(include, b'', 1)
    function = b'    static void download_frame() {\n'
    following = b'\n    extern "C" int on_map_load_multiplayer('
    old_begin, new_begin = before.index(function), normalized.index(function)
    old_end = before.index(following, old_begin)
    new_end = normalized.index(following, new_begin)
    check(before[:old_begin] == normalized[:new_begin], 'Source before download_frame changed outside the include exception')
    check(before[old_end:] == normalized[new_end:], 'Source after download_frame changed')
    old_function, new_function = before[old_begin:old_end], normalized[new_begin:new_end]
    cancel = b'        if(!map_downloader) { restore_download_overlay(); return; }'
    old_cancel = piece(old_function, cancel, b'\n\n        switch(')
    new_cancel = piece(new_function, cancel, b'\n\n        // Our extra diagnostics')
    check(old_cancel == new_cancel, 'Cancellation/connection guard was changed')
    cases = b'            case MapDownloader::DownloadStage::DOWNLOAD_STAGE_COMPLETE:'
    status_end = b'\n\n        // Draw the progress text'
    old_cases, new_cases = piece(old_function, cases, status_end), piece(new_function, cases, status_end)
    check(old_cases == new_cases, 'Terminal-state classification or original status messages changed')
    lifecycle = b'        if(!download_finished_time && (!map_downloader || map_downloader->is_finished())) {'
    old_tail = old_function[old_function.index(lifecycle):]
    new_tail = new_function[new_function.index(lifecycle):]
    check(old_tail == new_tail, 'Install/cancel/reconnect/cleanup lifecycle changed')
    calls = lambda value: collections.Counter(re.findall(rb'map_downloader->([A-Za-z_][A-Za-z_0-9]*)\s*\(', value))
    check(calls(old_function) == calls(new_function), 'Downloader calls were added, removed or duplicated in the rendering exception')
    result = {
        'scope': 'Presentation-only exception; not a new in-game test',
        'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'checkpoint': str(args.checkpoint.resolve()),
        'checkpoint_sha256': digest(checkpoint_data),
        'checkpoint_entry': matches[0],
        'source': str(args.source.resolve()),
        'before_sha256': digest(before),
        'after_sha256': digest(after),
        'exact_include_exception': include.decode().strip(),
        'prefix_byte_identical_after_include_normalization': True,
        'suffix_byte_identical': True,
        'cancellation_and_connection_guard_byte_identical': True,
        'terminal_states_and_original_status_messages_byte_identical': True,
        'install_reconnect_cleanup_tail_byte_identical': True,
        'downloader_method_call_multiset_unchanged': True,
        'prefix_sha256': digest(before[:old_begin]),
        'suffix_sha256': digest(before[old_end:]),
        'lifecycle_tail_sha256': digest(old_tail),
        'explicit_exception_applies_only_to_download_frame_presentation': True,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('x', encoding='utf-8') as file:
        file.write(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
