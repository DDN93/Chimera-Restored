// SPDX-License-Identifier: GPL-3.0-only
// Project the reviewed download catalog onto Halo's local campaign/Firefight browser.
// Usage: node scripts/build-local-collections.mjs config/map_collections.json config/custom_content.json
import {readFile, writeFile, rename, rm} from 'node:fs/promises';
import {randomUUID} from 'node:crypto';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {readEditorialJson} from './discover-map-collections.mjs';

export function localCatalog(catalog) {
    if (catalog.schema_version !== 1 || !Array.isArray(catalog.collections))
        throw new Error('Expected a version 1 map_collections.json');
    const groups = [];
    const groupIds = new Set(), missionIds = new Set();
    function claim(value, seen) {
        if (typeof value !== 'string' || !/^[a-zA-Z0-9_-]{1,31}$/.test(value) || seen.has(value.toLowerCase()))
            throw new Error('Invalid or ambiguous local code: ' + value);
        seen.add(value.toLowerCase());
        return value;
    }
    for (const group of catalog.collections) {
        if (group.kind === 'multiplayer') continue;
        if (!['campaign','firefight'].includes(group.kind) || group.id?.toLowerCase() === 'halo-original' ||
            !Array.isArray(group.maps) || !group.maps.length) throw new Error('Unsupported local group: ' + group.id);
        const id = claim(group.id, groupIds);
        const missions = group.maps.map(member => ({
            code: claim(member.name, missionIds), title: member.title ?? member.name,
        }));
        const labels = [group.title, ...missions.map(m => m.title)];
        if (!labels.every(text => typeof text === 'string' && text.length && Buffer.byteLength(text) <= 160 &&
                !/[\x00-\x1f\x7f]/.test(text))) throw new Error('Invalid local title in ' + id);
        groups.push({id, title:group.title, kind:group.kind, missions});
    }
    if (groups.length > 128 || missionIds.size > 512) throw new Error('Local browser group/mission budget exceeded');
    return {schema_version:1, groups};
}

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
    const [input, output, ...extra] = process.argv.slice(2);
    if (!input || !output || extra.length || resolve(input) === resolve(output)) {
        throw new Error('Usage: build-local-collections.mjs MAP_COLLECTIONS.json CUSTOM_CONTENT.json');
    }
    const catalog = localCatalog(readEditorialJson(await readFile(input, 'utf8')));
    const data = JSON.stringify(catalog, null, 2) + '\n';
    if (Buffer.byteLength(data) > 1024 * 1024) throw new Error('Local catalog exceeds 1 MiB');
    const tmp = output + '.' + randomUUID() + '.tmp';
    try {
        await writeFile(tmp, data, {flag:'wx'});
        await rename(tmp, output);
    } finally {
        await rm(tmp, {force:true});
    }
    console.log(catalog.groups.length + ' local groups, ' +
        catalog.groups.reduce((count, group) => count + group.missions.length, 0) + ' missions: ' + output);
}
