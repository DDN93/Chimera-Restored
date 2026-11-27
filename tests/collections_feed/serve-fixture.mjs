// SPDX-License-Identifier: GPL-3.0-only
// Serves exactly one loopback HTTPS resource. Replace the fixture file between
// requests to exercise migration, offline recovery and signature rejection.
import {createServer} from 'node:https';
import {readFile, writeFile} from 'node:fs/promises';

const [certificate, privateKey, feed, ready] = process.argv.slice(2);
if (process.argv.length !== 6) {
    throw new Error('Expected CERT.pem KEY.pem FEED_FILE READY_FILE');
}
const server = createServer({
    cert: await readFile(certificate),
    key: await readFile(privateKey),
}, async (request, response) => {
    if (request.method !== 'GET' || request.url !== '/collections-v1.signed') {
        response.writeHead(404).end();
        return;
    }
    try {
        const bytes = await readFile(feed);
        response.writeHead(200, {'Content-Type': 'application/octet-stream', 'Content-Length': bytes.length});
        response.end(bytes);
        console.log(new Date().toISOString(), '200', bytes.length);
    } catch {
        response.writeHead(503).end();
        console.log(new Date().toISOString(), '503');
    }
});
server.listen(0, '127.0.0.1', async () => {
    await writeFile(ready, 'https://127.0.0.1:' + server.address().port + '/collections-v1.signed\n', {flag:'wx'});
});
