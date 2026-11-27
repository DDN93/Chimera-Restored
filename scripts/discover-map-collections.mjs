// SPDX-License-Identifier: GPL-3.0-only
// Offline editorial tool. Only a reviewed readme establishes membership and play order.
// Run with --help. Node 20+; no external packages. Never downloads game content.
import { createHash, createPublicKey, randomUUID, verify } from 'node:crypto';
import { open, readFile, rename, rm, writeFile } from 'node:fs/promises';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';

const bundled = new URL('../source/chimera/src/map_downloader/collections_defaults.inc', import.meta.url);
const endpoint = 'https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt';
const releaseKey = 'c1206ca2beca78e11cb10530dd6e733c4561a6f1762d495db1a66253f35a243e';
const context = Buffer.from('fractum-halo-map-index 1\n', 'ascii');
const catalogLimit = 16 * 1024 * 1024;
const manifestLimit = 1024 * 1024;
const serialFloor = 1793481173;
const help = [
    'node scripts/discover-map-collections.mjs (--index FILE | --fetch) [--discovery FILE]',
    '    [--review REVIEW.json --output map_collections.json] [--base EXISTING.json]',
    '    [--min-serial NUMBER]',
    'Local index requires FILE.sig. --fetch retrieves only the public signed metadata pair.',
    'Discovery lists leads, never play order. Supply an editorial review to promote a group.',
    'Review: {"collections":[{"id":"...","title":"...","kind":"campaign|firefight",',
    '  "readme":"https://...", "order_evidence":"...","maps":[{"name":"...",',
    '  "source":"halomaps:123 or halonet:archive.zip","title":"optional","blake2b":"optional"}]}]}',
    'Outputs retain existing and bundled collections. Changing an existing ID requires separate review.'
].join('\n');

function check(ok, message) {
    if (!ok) throw new Error(message);
}

export function authenticate(document, signature, rawKey = releaseKey, minimumSerial = serialFloor) {
    check(document.length > 0 && document.length <= catalogLimit, 'Index outside native size limit');
    check(signature.length <= 1024 && /^[0-9a-f]{128}$/i.test(signature.trim()), 'Invalid detached signature');
    const publicKey = createPublicKey({ key: Buffer.from('302a300506032b6570032100' + rawKey, 'hex'), format: 'der', type: 'spki' });
    check(verify(null, Buffer.concat([context, document]), publicKey, Buffer.from(signature.trim(), 'hex')), 'Index signature failed');
    const lines = new TextDecoder('utf-8', { fatal: true }).decode(document).split(/\r?\n/);
    check(lines.shift() === '# halo map torrents v1', 'Unsupported signed index');
    let serial;
    const files = [];
    const identities = new Set();
    for (const line of lines) {
        if (!line) continue;
        if (line.startsWith('#')) {
            if (line.startsWith('# serial ')) {
                check(serial === undefined && files.length === 0 && /^# serial \d+$/.test(line), 'Invalid or duplicate serial');
                serial = Number(line.slice(9));
            }
            continue;
        }
        check(Number.isSafeInteger(serial) && serial >= minimumSerial, 'Missing or stale signed index serial');
        const [filename, checksum, size, , infohash, ...tags] = line.split('\t');
        const digests = tags.filter(tag => tag.startsWith('blake2b:'));
        check(/^[^\x00-\x1f\\/:*?"<>|]+\.map$/i.test(filename) && /^[0-9a-f]{8}$/i.test(checksum) &&
            /^[a-f0-9]{40}$/i.test(infohash) && /^\d+$/.test(size) && +size > 0 && +size <= 2**30 &&
            digests.length === 1 && /^blake2b:(?!0{64}$)[0-9a-f]{64}$/i.test(digests[0]), 'Invalid signed map record');
        const name = filename.slice(0, -4).toLowerCase();
        const version = checksum.toLowerCase();
        const key = name + ':' + version;
        check(!identities.has(key) && files.length < 20000, 'Duplicate map version or index exceeds native limits');
        identities.add(key);
        const sources = tags.filter(tag => /^(halonet|halomaps):/.test(tag));
        files.push({ name, checksum: version, blake2b: digests[0].slice('blake2b:'.length).toLowerCase(), sources });
    }
    check(files.length > 0, 'Empty signed index');
    return { serial, sha256: createHash('sha256').update(document).digest('hex'), files };
}

function playable(name) {
    if (typeof name !== 'string' || name.length > 31 || !/^[\x20-\x7e]+$/.test(name) ||
        /[<>:"/\\|?*]/.test(name) || /^[. ]|[. ]$|\.map$/i.test(name)) return false;
    return !/^(?:ui|bitmaps|sounds|loc|custom_bitmaps|custom_sounds|custom_loc)$/i.test(name) &&
        !/^(?:con|prn|aux|nul|conin\$|conout\$|clock\$|com\d|lpt\d) *(?:\.|$)/i.test(name);
}

export function discover(index) {
    const sources = new Map(), families = new Map(), hints = [];
    function add(groups, key, row) {
        if (!groups.has(key)) groups.set(key, []);
        groups.get(key).push(row);
    }
    for (const row of index.files.filter(row => playable(row.name))) {
        for (const source of row.sources) add(sources, source.toLowerCase(), row);
        const match = row.name.match(/^(.+?)[_\s-]*(?:(?:part|level|lvl|mission|ep|p)[_\s-]*)?\d+$/) ||
            row.name.match(/^(.+?)[_-][a-z]$/);
        if (match) add(families, match[1], row);
        if (/fire[\s_-]?fight|(?:^|[_\s-])(?:campaign|episod[eio]|mission|survival|ff)(?:\d|[_\s-]|$)/i.test(row.name))
            hints.push(row);
    }
    const multi = groups => Array.from(groups, ([key, maps]) => ({key, maps}))
        .filter(group => new Set(group.maps.map(row => row.name)).size > 1);
    return { serial: index.serial, sha256: index.sha256, signed_records: index.files.length,
        shared_source: multi(sources), similar_names: multi(families), keyword_matches: hints };
}

function textValue(value, max) {
    return typeof value === 'string' && value.trim().length > 0 && Buffer.byteLength(value) <= max && !/[\x00-\x1f\x7f]/.test(value);
}

function uniqueBy(rows, key, subject) {
    const ids = new Set();
    for (const row of rows) {
        const id = row[key].toLowerCase();
        check(!ids.has(id), 'Duplicate ' + subject + ': ' + id);
        ids.add(id);
    }
}

export function validateManifest(catalog) {
    check(catalog?.schema_version === 1 && Array.isArray(catalog.collections) && catalog.collections.length <= 128, 'Unsupported collections schema or count');
    let total = 0;
    for (const group of catalog.collections) {
        check(typeof group.id === 'string' && /^[a-z0-9_-]{1,31}$/i.test(group.id) && group.id.toLowerCase() !== 'halo-original' &&
            textValue(group.title,160) && ['campaign','firefight','multiplayer'].includes(group.kind), 'Invalid group metadata: ' + group.id);
        check(Array.isArray(group.maps) && group.maps.length > 0 && group.maps.length <= 128, 'Invalid member count: ' + group.id);
        for (const map of group.maps) {
            check(playable(map.name) && /^(?!0{64}$)[a-f0-9]{64}$/i.test(map.blake2b) &&
                (map.title === undefined || textValue(map.title,160)) &&
                (map.checksum === undefined || /^[a-f0-9]{8}$/i.test(map.checksum)), 'Invalid map in ' + group.id);
            check(Object.keys(map).every(key => ['name','title','blake2b','checksum'].includes(key)), 'Unknown member field in ' + group.id);
        }
        check(Object.keys(group).every(key => ['id','title','kind','maps'].includes(key)), 'Unknown collection field: ' + group.id);
        uniqueBy(group.maps, 'name', 'map in ' + group.id);
        total += group.maps.length;
    }
    uniqueBy(catalog.collections, 'id', 'group');
    check(Object.keys(catalog).every(key => ['collections','schema_version'].includes(key)) &&
        total <= 1024 && Buffer.byteLength(format(catalog)) <= manifestLimit, 'Catalog exceeds schema 1 limits');
}

export function mergeReviewed(index, baselines, reviewed) {
    const byId = new Map();
    function add(group) {
        const id = group.id.toLowerCase();
        if (!byId.has(id)) byId.set(id, group);
        else check(isDeepStrictEqual(byId.get(id),group), 'Collection ID conflict: ' + id);
    }
    for (const existing of baselines) {
        validateManifest(existing);
        existing.collections.forEach(add);
    }
    check(Array.isArray(reviewed?.collections), 'Missing reviewed collections');
    for (const group of reviewed.collections) {
        check(['campaign','firefight'].includes(group.kind) && typeof group.readme === 'string' &&
            new URL(group.readme).protocol === 'https:' && textValue(group.order_evidence,2000),
            'Missing readme/order evidence for ' + group.id);
        check(Array.isArray(group.maps) && group.maps.length > 0, 'Missing reviewed map list: ' + group.id);
        const maps = group.maps.map(spec => {
            check(playable(spec.name) && typeof spec.source === 'string' && /^(halomaps|halonet):.+$/.test(spec.source), 'Missing exact reviewed member/source: ' + spec.name);
            const matches = index.files.filter(row => row.name === spec.name.toLowerCase() &&
                row.sources.some(source => source.toLowerCase() === spec.source.toLowerCase()) &&
                (spec.blake2b === undefined || row.blake2b === spec.blake2b.toLowerCase()));
            check(matches.length === 1, 'Expected one signed version for ' + spec.name + ' from ' + spec.source + ', found ' + matches.length);
            const {name, blake2b, checksum} = matches[0];
            return {name, ...(spec.title === undefined ? {} : {title:spec.title}), blake2b, checksum};
        });
        add({id:group.id, title:group.title, kind:group.kind, maps});
    }
    const result = { schema_version: 1, collections: [...byId.values()] };
    validateManifest(result);
    return result;
}

const format = value => JSON.stringify(value,null,2) + '\n';
export function readEditorialJson(raw) {
    check(Buffer.byteLength(raw) <= manifestLimit, 'Collections metadata exceeds 1 MiB');
    const value = JSON.parse(raw);
    // JSON.parse silently discards earlier duplicate properties. Halo rejects
    // them; rewriting an existing catalog must preserve that distinction.
    const stack = [];
    const tokens = /"(?:\\.|[^"\\])*"\s*:|"(?:\\.|[^"\\])*"|[{}[\]]/g;
    for (const [token] of raw.matchAll(tokens)) {
        if (token === '{') stack.push(new Set());
        else if (token === '[') stack.push(null);
        else if (token === '}' || token === ']') stack.pop();
        else if (token.endsWith(':')) {
            const key = JSON.parse(token.slice(0,-1));
            const object = stack.at(-1);
            check(!object.has(key), 'Duplicate JSON field: ' + key);
            object.add(key);
        }
    }
    return value;
}
async function optionalRead(path) {
    try {return await readFile(path, 'utf8');}
    catch (e) {if (e.code === 'ENOENT') return undefined; throw e;}
}
async function publish(path, value) {
    const bytes = format(value);
    if (await optionalRead(path) === bytes) return;
    const tmp = path + '.' + randomUUID() + '.tmp';
    try {await writeFile(tmp,bytes,{flag:'wx'}); await rename(tmp,path);}
    finally {await rm(tmp,{force:true});}
}
async function fetchBounded(url, limit) {
    const response = await fetch(url,{redirect:'error',signal:AbortSignal.timeout(25000)});
    check(response.ok, 'Metadata request failed: HTTP ' + response.status);
    const chunks = []; let length = 0;
    for await (const chunk of response.body) {
        length += chunk.length;
        check(length <= limit,'Metadata response too large');
        chunks.push(chunk);
    }
    return Buffer.concat(chunks);
}

async function main() {
    const {values:v} = parseArgs({options:{
        index:{type:'string'},fetch:{type:'boolean'}, discovery:{type:'string'},review:{type:'string'},
        output:{type:'string'},base:{type:'string'},'min-serial':{type:'string'},help:{type:'boolean'}
    }});
    if (v.help) {console.log(help); return;}
    check(Boolean(v.index) !== Boolean(v.fetch) && Boolean(v.review) === Boolean(v.output) && (v.discovery || v.output) &&
        (!v.base || v.output),help);
    const targetPaths = [v.discovery,v.output].filter(Boolean).map(path => resolve(path).toLowerCase());
    const inputPaths = [v.review,v.base,v.index,v.index && v.index+'.sig'].filter(Boolean).map(path => resolve(path).toLowerCase());
    check(new Set(targetPaths).size === targetPaths.length && targetPaths.every(path => !inputPaths.includes(path)), 'Use distinct input and output files');
    const floor = Number(v['min-serial'] ?? serialFloor);
    check(Number.isSafeInteger(floor) && floor >= serialFloor, 'Invalid minimum catalog serial');
    const [bytes, sig] = v.fetch ? await Promise.all([fetchBounded(endpoint,catalogLimit),fetchBounded(endpoint+'.sig',1024)]) :
        await Promise.all([readFile(v.index),readFile(v.index+'.sig')]);
    const index = authenticate(bytes,sig.toString('utf8'),releaseKey,floor);
    if (v.discovery) await publish(v.discovery, discover(index));
    if (v.output) {
        const defaults = (await readFile(bundled,'utf8')).match(/R"collections\(([\s\S]+)\)collections"/);
        check(defaults, 'Cannot read bundled collections');
        const reviews = readEditorialJson(await readFile(v.review,'utf8'));
        const lockPath=v.output+'.lock', lock=await open(lockPath,'wx');
        try {
            const existing = await optionalRead(v.output);
            const bases = [readEditorialJson(defaults[1])];
            if(v.base) bases.push(readEditorialJson(await readFile(v.base,'utf8')));
            if(existing !== undefined) bases.push(readEditorialJson(existing));
            const result = mergeReviewed(index, bases, reviews);
            await publish(v.output,result);
            console.log(result.collections.length + ' collections, ' + result.collections.reduce((n,g)=>n+g.maps.length,0)+' ordered members: '+v.output);
        } finally {await lock.close(); await rm(lockPath);}
    }
    console.log('Verified signed index ' + index.serial + ', ' + index.files.length + ' records, SHA-256 ' + index.sha256);
}

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href)
    main().catch(e => {console.error(e.message); process.exitCode=1;});
