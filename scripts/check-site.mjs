import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const site = path.join(root, 'Marketing/site');
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
const ids = [...html.matchAll(/\bid="([^"]+)"/g)].map(match => match[1]);
assert.equal(new Set(ids).size, ids.length, 'Unique HTML ids');
assert(!/<iframe\b/i.test(html), 'Page uses full viewport, not an iframe');
assert(!/KITKAT_2026|KITKAT Recordings|\/Users\/thecore/.test(html), 'No private media or local paths in page');
let links = 0;
for (const match of html.matchAll(/\b(?:href|src|poster)="([^"]+)"/g)) {
  const url = match[1];
  if (/^(https?:|mailto:|data:)/.test(url)) continue;
  if (url.startsWith('#')) {
    if (url.length > 1) assert(ids.includes(url.slice(1)), `Anchor ${url} exists`);
  } else {
    const file = path.resolve(site, url.split(/[?#]/)[0]);
    assert(file.startsWith(site + path.sep), 'Reference stays within site');
    assert(fs.statSync(file).isFile(), `Local asset exists: ${url}`);
  }
  links++;
}
const syntax = spawnSync(process.execPath, ['--check', path.join(site, 'app.js')], { encoding: 'utf8' });
assert.equal(syntax.status, 0, syntax.stderr);
const khanSyntax = spawnSync(process.execPath, ['--check', path.join(site, 'khan.js')], {encoding:'utf8'});
assert.equal(khanSyntax.status, 0, khanSyntax.stderr);
const khan = path.join(site, 'assets/khan');
const film = fs.readFileSync(path.join(khan, 'MEGATUBELAS-Gain-ghis-Khan.mp4'));
assert.equal(film.toString('ascii', 4, 8), 'ftyp');
assert(film.indexOf('moov') > 0 && film.indexOf('moov') < film.indexOf('mdat'), 'Fast start film');
assert.equal((fs.readFileSync(path.join(khan, 'demo.vtt'), 'utf8').match(/-->/g) ?? []).length, 9);
for (const name of ['panel.png', 'classic.png']) {
  const panel = fs.readFileSync(path.join(khan, name));
  assert.equal(panel.readUInt32BE(16), 1320);
  assert.equal(panel.readUInt32BE(20), 880);
}
const clips = ['guitar-dry', 'guitar-diodes', 'guitar-valves', 'guitar-beyond', 'bass-dry', 'bass-valves'];
for (const name of clips) {
  const buffer = fs.readFileSync(path.join(khan, name + '.wav'));
  assert.equal(buffer.toString('ascii',0,4), 'RIFF');
  assert.equal(buffer.readUInt32LE(24), 48000);
  assert.equal(buffer.readUInt16LE(22), 2);
  assert.equal(buffer.readUInt16LE(34), 24);
  const bytes = buffer.readUInt32LE(buffer.indexOf('data')+4);
  assert.equal(bytes / 6, name.startsWith('guitar') ? 86400 : 110400, name+' is aligned');
}
const manifest = JSON.parse(fs.readFileSync(path.join(site, 'downloads.json')));
const version = fs.readFileSync(path.join(root, 'CMakeLists.txt'), 'utf8').match(/project\(MEGATUBULAS VERSION ([0-9.]+)/)[1];
assert.equal(manifest.version, version);
let packages = 0;
for (const platform of ['mac', 'windows', 'source']) {
  const item = manifest.downloads[platform];
  assert(['ready', 'pending'].includes(item.status), 'Explicit package status');
  if (item.status === 'pending') {
    assert.equal(platform, 'windows', 'Only native Windows build may be pending');
    assert(/id="windows-download"[^>]*aria-disabled="true"/.test(html), 'Pending Windows button disabled');
    continue;
  }
  let local = item.url;
  if (item.url.startsWith('https://')) {
    const release = new URL(item.url);
    assert.equal(release.origin, 'https://github.com', 'Release uses GitHub');
    const prefix = `/tomislavrupic/MEGATUBULAS/releases/download/v${manifest.version}/`;
    assert(release.pathname.startsWith(prefix), 'Release URL has the matching repository/version');
    const name = decodeURIComponent(release.pathname.slice(prefix.length));
    assert(name && !name.includes('/'), 'Release asset is a filename');
    local = `downloads/${name}`;
  }
  assert(local.startsWith('downloads/'), 'Package has a local verified counterpart');
  const fallback = [...html.matchAll(/<a\b[^>]*>/g)].find(match => match[0].includes(`data-download="${platform}"`))?.[0];
  assert(fallback?.includes(`href="${item.url}"`), `${platform} static download matches manifest`);
  const file = path.resolve(site, local);
  const bytes = fs.readFileSync(file);
  assert.equal(bytes.length, item.bytes, `${platform} package size matches manifest`);
  assert.equal(crypto.createHash('sha256').update(bytes).digest('hex'), item.sha256, `${platform} checksum matches`);
  packages++;
}
const demos = ['bass-dry.wav', 'bass-warm65.wav', 'bass-tense85.wav', 'bass-memory0.wav', 'bass-memory100.wav', 'bass-coupling0.wav', 'bass-coupling100.wav', 'bass-fm-off.wav', 'bass-fm-ratio1.wav', 'bass-fm-ratio2.wav', 'bass-fm-ratio3.wav'];
for (const name of demos) {
  const buffer = fs.readFileSync(path.join(site, 'assets/audio', name));
  assert.equal(buffer.toString('ascii', 0, 4), 'RIFF', 'Demo is a WAV');
  assert(buffer.length > 100000, 'Demo contains actual audio');
}
console.log(`PASS: ${links} local references, ${packages} checked download packages, ${demos.length} Classic demos, ${clips.length} Khan clips, film, captions, both panel images, JavaScript syntax, anchors and pending-platform safeguards.`);
