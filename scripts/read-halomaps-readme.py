#!/usr/bin/env python3
"""Inspect a HaloMaps ZIP by numeric release ID, using bounded HTTP ranges.

Print JSON with the member names of maps, text-document hashes and the release
title. --include-text also emits the decoded text for local editorial review.
Never extract files to disk, execute package contents or install maps. The
per-release range budget is 2 MiB. A server that ignores Range is rejected.
"""
# SPDX-License-Identifier: GPL-3.0-only
import argparse
import hashlib
import http.cookiejar
import io
import json
import re
import sys
import urllib.parse
import urllib.request
import zipfile
from html.parser import HTMLParser
from pathlib import PurePosixPath

ENDPOINT = 'https://www.halomaps.org/hce/detail.cfm'
MAX_TEXT = 128 * 1024
MAX_RANGE = 512 * 1024
MAX_TOTAL = 2 * 1024 * 1024


class ReleasePage(HTMLParser):
    def __init__(self):
        super().__init__()
        self.in_title = False
        self.title = ''
        self.token = ''

    def handle_starttag(self, tag, attrs):
        fields = dict(attrs)
        if tag == 'input' and fields.get('name') == 'hash':
            self.token = fields.get('value', '')
        if tag == 'h1':
            self.in_title = True

    def handle_data(self, data):
        if self.in_title:
            self.title += data

    def handle_endtag(self, tag):
        if tag == 'h1':
            self.in_title = False


class RemoteZip(io.RawIOBase):
    def __init__(self, fid):
        self.page_url = f'{ENDPOINT}?fid={fid}'
        self.opener = urllib.request.build_opener(
            urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))
        self.opener.addheaders = [('User-Agent', 'ChimeraRestored-CollectionReview/1')]
        with self.opener.open(self.page_url, timeout=15) as response:
            body = response.read(MAX_RANGE + 1)
        if len(body) > MAX_RANGE:
            raise ValueError('release page exceeds size limit')
        page = ReleasePage()
        page.feed(body.decode('utf-8', 'replace'))
        if not re.fullmatch('[a-fA-F0-9]{16,128}', page.token):
            raise ValueError('missing HaloMaps download form')
        self.title = ' '.join(page.title.split())
        self.payload = urllib.parse.urlencode({
            'fid': fid, 'action': 'dl', 'hash': page.token, 'submit': 'download'}).encode()
        self.length = 0
        self.pos = 0
        self.received = 0
        self.cache = []
        # Some releases ignore a single-byte probe but honor a normal block.
        self._fetch(0, 4095)
        self._fetch(max(0, self.length - 8192), self.length - 1)

    def _fetch(self, start, end):
        size = end - start + 1
        if size <= 0 or size > MAX_RANGE or self.received + size > MAX_TOTAL or len(self.cache) >= 80:
            raise ValueError('ZIP metadata/readme transfer budget exceeded')
        request = urllib.request.Request(ENDPOINT, self.payload, headers={
            'Referer': self.page_url, 'Range': f'bytes={start}-{end}', 'Accept-Encoding': 'identity'})
        with self.opener.open(request, timeout=18) as response:
            field = response.headers.get('Content-Range', '')
            match = re.fullmatch(r'bytes (\d+)-(\d+)/(\d+)', field)
            if response.status != 206 or not match:
                raise ValueError('server did not honor the requested range')
            total = int(match[3])
            actual_end = min(end, total - 1)
            if (int(match[1]), int(match[2])) != (start, actual_end) or actual_end < start:
                raise ValueError('server returned a different range')
            size = actual_end - start + 1
            if self.length and self.length != total:
                raise ValueError('inconsistent archive length')
            data = response.read(size + 1)
        if len(data) != size:
            raise ValueError('unexpected response length')
        self.length = total
        self.received += size
        self.cache.append((start, data))

    def seek(self, offset, whence=0):
        base = (0, self.pos, self.length)[whence]
        if base + offset < 0:
            raise OSError('negative position')
        self.pos = base + offset
        return self.pos

    def tell(self):
        return self.pos

    def read(self, size=-1):
        count = self.length - self.pos if size < 0 else min(size, self.length - self.pos)
        if count <= 0:
            return b''
        for start, data in self.cache:
            if start <= self.pos and self.pos + count <= start + len(data):
                offset = self.pos - start
                self.pos += count
                return data[offset:offset + count]
        self._fetch(self.pos, min(self.length, self.pos + max(count, 1024)) - 1)
        return self.read(count)


def decode_text(data):
    if data.startswith((b'\xff\xfe', b'\xfe\xff')):
        return data.decode('utf-16')
    try:
        return data.decode('utf-8-sig')
    except UnicodeDecodeError:
        return data.decode('cp1252', 'replace')


def inspect(fid, include_text=False):
    remote = RemoteZip(fid)
    maps, documents = [], []
    with zipfile.ZipFile(remote) as archive:
        for member in archive.infolist():
            name = member.filename.replace('\\', '/')
            if member.is_dir():
                continue
            extension = PurePosixPath(name).suffix.lower()
            if extension == '.map':
                maps.append(name)
            if extension not in ('.txt', '.md', '.rtf', '.htm', '.html'):
                continue
            if member.file_size > MAX_TEXT or member.compress_size > MAX_RANGE:
                continue
            with archive.open(member) as source:
                data = source.read(MAX_TEXT + 1)
            if len(data) != member.file_size:
                raise ValueError('invalid text member size')
            document = {'member': name, 'bytes': len(data), 'crc32': f'{member.CRC:08x}',
                        'sha256': hashlib.sha256(data).hexdigest()}
            if include_text:
                document['text'] = decode_text(data)
            documents.append(document)
    return {'fid': fid, 'page': remote.page_url, 'title': remote.title, 'package_bytes': remote.length,
            'maps': maps, 'readmes': documents, 'archive_payload_bytes_read': remote.received}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('fid', type=int, nargs='+')
    parser.add_argument('--include-text', action='store_true')
    args = parser.parse_args()
    if len(args.fid) > 12 or any(fid < 1 or fid > 999999 for fid in args.fid):
        parser.error('supply between one and twelve positive HaloMaps IDs up to 999999')
    rows = []
    for fid in args.fid:
        try:
            rows.append(inspect(fid, args.include_text))
        except (OSError, ValueError, RuntimeError, zipfile.BadZipFile, EOFError) as error:
            rows.append({'fid': fid, 'error': str(error)})
    print(json.dumps(rows, ensure_ascii=True, indent=2))
    return int(any('error' in row for row in rows))


if __name__ == '__main__':
    sys.exit(main())
