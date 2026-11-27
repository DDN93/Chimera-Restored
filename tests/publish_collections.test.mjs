// SPDX-License-Identifier: GPL-3.0-only
import test from 'node:test';
import assert from 'node:assert/strict';
import {generateKeyPairSync, sign, verify} from 'node:crypto';
import {spawnSync} from 'node:child_process';
import {mkdtemp, readFile, rm, writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {fileURLToPath} from 'node:url';
import {localCatalog} from '../scripts/build-local-collections.mjs';
import {makeFeed, verifyFeed} from '../scripts/publish-collections.mjs';

const {privateKey, publicKey} = generateKeyPairSync('ed25519');
const payload = {schema_version:1, collections:[{id:'series-a', title:'Series A', kind:'campaign',
    maps:[{name:'episode_1', title:'Épisode 1', blake2b:'b'.repeat(64)}]}]};
const data = Buffer.from(JSON.stringify(payload) + '\r\n');
const companion = Buffer.from(JSON.stringify(localCatalog(payload)));
const header = Buffer.from('chimera-restored-collections 1\n');
const signCatalog = serial => makeFeed(serial,data,companion,privateKey);

test('Wire representation signs the exact catalog bytes with domain separation and canonical serial', () => {
    const feed = signCatalog('9007199254740991');
    const body = Buffer.concat([Buffer.from('9007199254740991\n'), data]);
    const message = Buffer.concat([header, body]);
    const signature = sign(null, message, privateKey);
    assert.deepEqual(feed, Buffer.concat([header, Buffer.from(signature.toString('hex') + '\n'), body]));
    assert.equal(verify(null, message, publicKey, signature), true);
    assert.equal(verify(null, body, publicKey, signature), false);
    assert.deepEqual(verifyFeed(feed,publicKey), {serial:Number.MAX_SAFE_INTEGER,groups:1,maps:1});
});

test('Reject wrong key, changed bytes, signature framing and changing the version counter', () => {
    const valid = signCatalog('12');
    assert.throws(() => verifyFeed(valid,generateKeyPairSync('ed25519').publicKey), /signature failed/);
    for (const offset of [0,header.length,header.length+128,header.length+129,valid.length-1]) {
        const modified = Buffer.from(valid);
        modified[offset] ^= 1;
        assert.throws(() => verifyFeed(modified, publicKey));
    }
    for (const bad of ['0','01','+1','2.0','3e3','9007199254740992','1\n2']) {
        assert.throws(() => signCatalog(bad), /canonical serial/);
    }
    const upper = Buffer.from(valid);
    upper.write('AF',header.length);
    assert.throws(() => verifyFeed(upper,publicKey), /signature framing/);
});

test('Require reviewed schemas, strict UTF-8, unique properties and matching Local projection', () => {
    const wrong = structuredClone(payload);
    wrong.collections[0].maps[0].blake2b = '0'.repeat(64);
    assert.throws(() => makeFeed('1', Buffer.from(JSON.stringify(wrong)), companion, privateKey));
    const duplicates = Buffer.from(data.toString().replace('"schema_version":1', '"schema_version":0,"schema_version":1'));
    assert.throws(() => makeFeed('1', duplicates, companion, privateKey), /Duplicate JSON field/);
    assert.throws(() => makeFeed('1', Buffer.from([0xff]), companion, privateKey));
    assert.throws(() => makeFeed('1', data, Buffer.from('{"schema_version":1,"groups":[]}'), privateKey), /differs/);
    assert.throws(() => verifyFeed(Buffer.alloc(1048576 + 256), publicKey), /header/);
});

test('Publisher CLI accepts identical reruns and refuses rollback and same-serial changes', async t => {
    const dir = await mkdtemp(join(tmpdir(),'chimera-publisher-'));
    t.after(() => rm(dir,{recursive:true,force:true}));
    const paths = Object.fromEntries(['catalog','local','key','out','old','copy'].map(p => [p,join(dir,p)]));
    await Promise.all([
        writeFile(paths.catalog,data), writeFile(paths.local,companion),
        writeFile(paths.key,privateKey.export({type:'pkcs8',format:'pem'}),{mode:0o600}),
    ]);
    const script = fileURLToPath(new URL('../scripts/publish-collections.mjs',import.meta.url));
    const run = (action, args) => spawnSync(process.execPath,[script,action,...args],{encoding:'utf8'});
    const publish = (serial, path=paths.out, previous) => run('sign', [
        '--serial',serial,'--catalog',paths.catalog,'--local',paths.local,'--key',paths.key,'--out',path,
        ...(previous ? ['--previous',previous] : []),
    ]);
    assert.equal(publish('2').status,0);
    const bytes = await readFile(paths.out);
    assert.equal(publish('2').status,0);
    assert.notEqual(publish('1').status,0);
    await writeFile(paths.catalog,Buffer.concat([data,Buffer.from(' ')]));
    assert.notEqual(publish('2').status,0);
    assert.deepEqual(await readFile(paths.out),bytes);
    await writeFile(paths.old,bytes);
    assert.notEqual(publish('1',paths.copy,paths.old).status,0);
    assert.equal(publish('3',paths.copy,paths.old).status,0);
    const raw = run('public',['--key',paths.key]);
    assert.match(raw.stdout.trim(),/^[0-9a-f]{64}$/);
    assert.equal(run('verify',['--public-key',raw.stdout.trim(),'--feed',paths.copy]).status,0);
});
