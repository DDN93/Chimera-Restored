// SPDX-License-Identifier: GPL-3.0-only
// Ed25519 release tooling for Collections. No network traffic or game files.
import {createPrivateKey, createPublicKey, randomUUID, sign, verify} from 'node:crypto';
import {open, rename, rm, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {isDeepStrictEqual, parseArgs} from 'node:util';
import {readEditorialJson, validateManifest} from './discover-map-collections.mjs';
import {localCatalog} from './build-local-collections.mjs';

const context = Buffer.from('chimera-restored-collections 1\n');
const manifestLimit = 1024 * 1024;
const envelopeLimit = context.length + 128 + 1 + 16 + 1 + manifestLimit;
const decoder = new TextDecoder('utf-8', {fatal:true, ignoreBOM:true});
const usage = [
    'node scripts/publish-collections.mjs sign --catalog FILE --local FILE --serial N --key PRIVATE_PEM --out FILE [--previous PUBLISHED_FILE]',
    'node scripts/publish-collections.mjs verify --feed FILE --public-key RAW_HEX',
    'node scripts/publish-collections.mjs public --key PRIVATE_PEM',
].join('\n');

function requireValue(value, message) {
    if (!value) throw new Error(message);
}

function serialNumber(text) {
    requireValue(typeof text === 'string' && /^[1-9][0-9]{0,15}$/.test(text) &&
        Number.isSafeInteger(Number(text)), 'Expected canonical serial in 1..9007199254740991');
    return Number(text);
}

function rawPublicKey(key) {
    const pub = key.type === 'public' ? key : createPublicKey(key);
    requireValue(pub.asymmetricKeyType === 'ed25519', 'Expected an Ed25519 key');
    return Buffer.from(pub.export({format:'jwk'}).x, 'base64url').toString('hex');
}

function publicFromHex(raw) {
    requireValue(typeof raw === 'string' && /^[0-9a-fA-F]{64}$/.test(raw), 'Expected 32-byte raw Ed25519 public key in hex');
    return createPublicKey({key:{kty:'OKP', crv:'Ed25519', x:Buffer.from(raw, 'hex').toString('base64url')}, format:'jwk'});
}

function catalogSummary(document) {
    requireValue(document.length > 0 && document.length <= manifestLimit, 'Invalid collection payload length');
    const catalog = readEditorialJson(decoder.decode(document));
    validateManifest(catalog);
    return {local:localCatalog(catalog), groups:catalog.collections.length,
        maps:catalog.collections.reduce((sum, group) => sum + group.maps.length, 0)};
}

export function makeFeed(serial, document, companion, privateKey) {
    serialNumber(serial);
    requireValue(privateKey.type === 'private' && privateKey.asymmetricKeyType === 'ed25519', 'Expected Ed25519 private key');
    const summary = catalogSummary(document);
    requireValue(isDeepStrictEqual(summary.local, readEditorialJson(decoder.decode(companion))),
        'Local catalog differs from the campaign/Firefight projection of map_collections.json');
    const body = Buffer.concat([Buffer.from(serial + '\n'), document]);
    const signature = sign(null, Buffer.concat([context, body]), privateKey);
    return Buffer.concat([context, Buffer.from(signature.toString('hex') + '\n'), body]);
}

export function verifyFeed(feed, publicKey) {
    requireValue(publicKey.type === 'public' && publicKey.asymmetricKeyType === 'ed25519', 'Expected Ed25519 public key');
    requireValue(feed.length <= envelopeLimit && feed.subarray(0,context.length).equals(context), 'Invalid collection feed header');
    const signatureEnd = context.length + 128;
    const signatureText = feed.toString('latin1', context.length, signatureEnd);
    requireValue(feed[signatureEnd] === 10 && /^[a-f0-9]{128}$/.test(signatureText), 'Invalid signature framing');
    const body = feed.subarray(signatureEnd + 1);
    const newline = body.indexOf(10);
    requireValue(newline > 0 && newline <= 16, 'Invalid serial framing');
    const serial = serialNumber(body.toString('latin1', 0, newline));
    const signature = Buffer.from(signatureText, 'hex');
    requireValue(verify(null, Buffer.concat([context, body]), publicKey, signature), 'Collection signature failed');
    const document = body.subarray(newline + 1);
    const {groups, maps} = catalogSummary(document);
    return {serial, groups, maps};
}

async function boundedRead(path, limit) {
    const file = await open(path, 'r');
    try {
        const stat = await file.stat();
        requireValue(stat.isFile() && stat.size > 0 && stat.size <= limit, 'Invalid file length or type: ' + path);
        const result = Buffer.alloc(stat.size + 1);
        let used = 0;
        while (used < result.length) {
            const {bytesRead} = await file.read(result, used, result.length - used);
            if (!bytesRead) break;
            used += bytesRead;
        }
        requireValue(used === stat.size, 'File changed while being read: ' + path);
        return result.subarray(0,used);
    } finally {
        await file.close();
    }
}

async function checkPrevious(path, feed, serial, publicKey, optional) {
    let bytes;
    try { bytes = await boundedRead(path, envelopeLimit); }
    catch (error) { if (optional && error.code === 'ENOENT') return false; throw error; }
    const previous = verifyFeed(bytes, publicKey);
    requireValue(previous.serial <= serial, 'Publication would decrease the serial');
    if (previous.serial === serial) {
        requireValue(bytes.equals(feed), 'Serial already belongs to different signed bytes');
        return true;
    }
    return false;
}

async function publish(files) {
    const paths = [files.catalog, files.local, files.key, files.out].map(p => resolve(p).toLowerCase());
    requireValue(new Set(paths).size === paths.length, 'Choose distinct input, key and output files');
    const [doc, local, pem] = await Promise.all([boundedRead(files.catalog,manifestLimit),
        boundedRead(files.local,manifestLimit), boundedRead(files.key,16384)]);
    const key = createPrivateKey(pem);
    const pub = createPublicKey(key);
    const feed = makeFeed(files.serial, doc, local, key);
    const result = verifyFeed(feed, pub);
    // Lock the output so competing publishers cannot write two meanings for one serial.
    const lock = await open(files.out + '.lock', 'wx');
    const tmp = files.out + '.' + randomUUID() + '.tmp';
    try {
        if (files.previous) await checkPrevious(files.previous, feed, result.serial, pub, false);
        if (!await checkPrevious(files.out, feed, result.serial, pub, true)) {
            await writeFile(tmp, feed, {flag:'wx'});
            await rename(tmp, files.out);
        }
    } finally {
        await lock.close();
        await rm(files.out + '.lock');
        await rm(tmp, {force:true});
    }
    return result;
}

async function main() {
    const [action, ...args] = process.argv.slice(2);
    if (!action || action === '--help') { console.log(usage); return; }
    const required = {sign:['catalog','local','serial','key','out'], verify:['feed','public-key'], public:['key']}[action];
    requireValue(Array.isArray(required), usage);
    const fields = action === 'sign' ? [...required, 'previous'] : required;
    const {values:v} = parseArgs({args, options:Object.fromEntries(fields.map(f => [f,{type:'string'}]))});
    requireValue(required.every(f => v[f]), usage);
    if (action === 'public') {
        console.log(rawPublicKey(createPrivateKey(await boundedRead(v.key,16384))));
        return;
    }
    const result = action === 'sign' ? await publish(v) :
        verifyFeed(await boundedRead(v.feed,envelopeLimit), publicFromHex(v['public-key']));
    console.log('Verified serial ' + result.serial + ', ' + result.groups + ' collections, ' + result.maps + ' ordered maps');
}

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
    main().catch(e => { console.error(e.message); process.exitCode = 1; });
}
