//////////////////////////////////////////////////////////////////////
// Serve dist-sites/ locally the way production does. Run `npm run build` first.
//
//   npm run preview:sites            then open e.g.
//   http://midiknob.com.localhost:4180/
//
// Production is nginx serving /var/www/<site>/ by Host, behind Cloudflare. This
// copies the parts that can break a deploy and that `vite dev` hides:
//
//   - the folder is picked by Host, so each domain gets its own stamped
//     <head> (title, description, canonical) from build-sites.mjs;
//   - only the paths Cloudflare's WAF rule lets through are served, and
//     everything else gets a 403, so a new kind of asset (a .woff, a .svg, a
//     second page) fails here instead of only on the live site.
//
// *.localhost resolves to this machine in Chrome and counts as a secure
// context, so Web MIDI works here exactly as it does on https.

import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { dirname, join, normalize, extname } from 'node:path';

import { PROFILES } from '../src/site.js';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', 'dist-sites');
const PORT = Number(process.env.PORT) || 4180;

// Mirrors the Cloudflare WAF custom rule on the live zones.
function allowed_by_waf(path) {
    return path === '/' ||
           path === '/index.html' ||
           path === '/favicon.ico' ||
           /^\/assets\/[^/]+\.(js|css)$/.test(path);
}

const TYPES = {
    '.html': 'text/html; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.ico': 'image/x-icon',
};

const HOSTS = new Set(Object.values(PROFILES).map(p => p.host));

const server = createServer(async (req, res) => {
    const host = (req.headers.host || '').split(':')[0].toLowerCase().replace(/\.localhost$/, '');
    const path = decodeURIComponent(new URL(req.url, 'http://x').pathname);

    const send = (code, body, type = 'text/plain; charset=utf-8') => {
        res.writeHead(code, { 'Content-Type': type, 'Cache-Control': 'no-store' });
        res.end(body);
        console.log(`${code} ${host}${path}`);
    };

    if (!HOSTS.has(host)) {
        const links = [...HOSTS].map(h => `http://${h}.localhost:${PORT}/`).join('\n');
        return send(404, `Unknown site "${host}". Try one of:\n\n${links}\n`);
    }
    if (!allowed_by_waf(path)) {
        return send(403, `403: ${path} would be blocked by the Cloudflare WAF allowlist.\n`);
    }

    const site_root = join(root, host);
    const file = normalize(join(site_root, path === '/' ? 'index.html' : path));
    if (!file.startsWith(site_root)) {
        return send(403, 'bad path\n');
    }
    try {
        await stat(file);
        send(200, await readFile(file), TYPES[extname(file)] || 'application/octet-stream');
    } catch {
        send(404, `404: ${path} is not in dist-sites/${host}/ (did you run npm run build?)\n`);
    }
});

server.listen(PORT, '127.0.0.1', () => {
    console.log(`Serving dist-sites/ as production does:`);
    for (const h of HOSTS) {
        console.log(`  http://${h}.localhost:${PORT}/`);
    }
});
