// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import { generateKeyPairSync, sign } from 'node:crypto';
import test from 'node:test';
import {authenticate, discover, mergeReviewed, readEditorialJson} from '../scripts/discover-map-collections.mjs';

const {privateKey, publicKey} = generateKeyPairSync('ed25519');
const rawKey = publicKey.export({format:'der',type:'spki'}).subarray(-32).toString('hex');
const serial = 1793481174;
function row(name, version, symbol, ...sources) {
    return [name + '.map',version,'600000','262144',symbol.repeat(40),'blake2b:'+symbol.repeat(64),'share:'+symbol.repeat(64),...sources].join('\t');
}
const doc=Buffer.from([
    '# halo map torrents v1', '# serial '+serial,
    row('part1','00000001','1','halomaps:222','halonet:series.zip'),
    row('part2','00000002','2','halomaps:222','halonet:series.zip'),
    row('part1','00000003','3','halomaps:222','halomaps:333'),
    row('firefight-alone','00000004','4','halomaps:135'),
    row('ui','00000005','5','halomaps:222'),
    row('unknown','00000006','6','halomaps:865')
].join('\n'));
const signature=(doc,prefix='fractum-halo-map-index 1\n')=>sign(null,Buffer.concat([Buffer.from(prefix),doc]),privateKey).toString('hex');
const index=authenticate(doc,signature(doc),rawKey);
const empty={schema_version:1,collections:[]};
const original={schema_version:1,collections:[{id:'archive-fixture',kind:'multiplayer',title:'Original titles',
    maps:[{name:'legacy',blake2b:'7'.repeat(64)}]}]};
const reviewed={collections:[{id:'series',title:'A series',kind:'campaign',readme:'https://example.org/readme.txt',
    order_evidence:'The author lists the second file as a prequel and names the revised first file for the finale.',
    maps:[{name:'part2',source:'halonet:Series.zip',title:'Prequel'},
          {name:'Part1',source:'halomaps:333',title:'Finale'}]}]};

test('Only exact bytes signed with the release context and expected key are trusted',()=>{
    assert.equal(index.serial,serial);
    assert.equal(index.files[0].blake2b,'1'.repeat(64));
    assert.throws(()=>authenticate(Buffer.concat([doc,Buffer.from('\n')]),signature(doc),rawKey),/signature failed/);
    assert.throws(()=>authenticate(doc,signature(doc,''),rawKey),/signature failed/);
    assert.throws(()=>authenticate(doc,signature(doc)),/signature failed/);
    assert.throws(()=>authenticate(doc,signature(doc),rawKey,serial+1),/stale/);
    assert.throws(()=>authenticate(doc,'a',rawKey),/detached signature/);
    const duplicate=Buffer.concat([doc,Buffer.from('\n'+row('PART1','00000001','f','halomaps:222'))]);
    assert.throws(()=>authenticate(duplicate,signature(duplicate),rawKey),/Duplicate map version/);
});

test('Candidates use all archive aliases, family patterns and single Firefight hints; UI maps and alternate versions alone do not create groups',()=>{
    const candidates=discover(index);
    assert.equal(candidates.signed_records,6);
    assert.equal(candidates.shared_source.length,2);
    assert.deepEqual(candidates.shared_source.map(s=>s.key),['halomaps:222','halonet:series.zip']);
    assert.deepEqual(candidates.shared_source[0].maps.map(s=>s.name),['part1','part2','part1']);
    assert.equal(candidates.similar_names.length,1);
    assert.deepEqual(candidates.keyword_matches.map(r=>r.name),['firefight-alone']);
});

test('Append only confirmed members, preserve author order and previous catalogs; repeat is identical',()=>{
    const result=mergeReviewed(index,[empty,original],reviewed);
    assert.deepEqual(result.collections[0],original.collections[0]);
    assert.deepEqual(result.collections.map(g=>g.id),['archive-fixture','series']);
    assert.deepEqual(result.collections[1].maps.map(m=>[m.name,m.checksum]),[['part2','00000002'],['part1','00000003']]);
    assert.equal(result.collections[1].maps[1].blake2b,'3'.repeat(64));
    assert.deepEqual(mergeReviewed(index,[original,result],reviewed),result);
    assert.deepEqual(mergeReviewed(index,[original],{collections:[]}),original);
    const conflict=structuredClone(reviewed);
    conflict.collections[0].maps.reverse();
    assert.throws(()=>mergeReviewed(index,[result],conflict),/ID conflict/);
});

test('Missing or ambiguous exact versions, undeclared provenance and absent readme evidence cannot be promoted',()=>{
    const edited=structuredClone(reviewed), group=edited.collections[0], map=group.maps[1];
    map.source='halomaps:222';
    assert.throws(()=>mergeReviewed(index,[empty],edited),/found 2/);
    map.blake2b='3'.repeat(64);
    assert.equal(mergeReviewed(index,[empty],edited).collections[0].maps[1].checksum,'00000003');
    map.blake2b='f'.repeat(64);
    assert.throws(()=>mergeReviewed(index,[empty],edited),/found 0/);
    delete map.blake2b;
    map.source='halomaps:865';
    assert.throws(()=>mergeReviewed(index,[empty],edited),/found 0/);
    map.source='halomaps:333';
    group.readme='';
    assert.throws(()=>mergeReviewed(index,[empty],edited));
    group.readme=reviewed.collections[0].readme;
    group.order_evidence=' ';
    assert.throws(()=>mergeReviewed(index,[empty],edited),/evidence/);
    group.order_evidence='Reviewed';
    group.maps[1].name='../part1';
    assert.throws(()=>mergeReviewed(index,[empty],edited),/reviewed member/);
    group.maps=[{name:'ui',source:'halomaps:222'}];
    assert.throws(()=>mergeReviewed(index,[empty],edited),/reviewed member/);
    const bad=structuredClone(original);
    bad.collections[0].maps.push({...bad.collections[0].maps[0]});
    assert.throws(()=>mergeReviewed(index,[bad],{collections:[]}),/Duplicate map/);
});

test('Existing manifests retain independent fields and reject shadowed keys like the game parser',()=>{
    const raw='{"maps":[{"name":"map1"},{"name":"map2"}],"other":"a:[{ }]" }';
    assert.deepEqual(readEditorialJson(raw),JSON.parse(raw));
    assert.throws(()=>readEditorialJson('{"maps":[],"m\\u0061ps":[1]}'),/Duplicate JSON field/);
});
