// Bundles each library, packs it with gzip and writes it to res/view/lib. The page unpacks it, so peek.exe stays small.
import { build } from 'esbuild';
import { gzipSync } from 'node:zlib';
import { mkdirSync, writeFileSync, readFileSync, readdirSync } from 'node:fs';
const out = '../res/view/lib/'; mkdirSync(out, { recursive: true });
// Only the woff2 fonts: every engine Peek runs on reads them.
const fonts = { name: 'fonts', setup(b) { b.onLoad({ filter: /katex\.min\.css$/ }, a => { const dir = a.path.replace(/[^\\/]*$/, ''); return { loader: 'text', contents: readFileSync(a.path, 'utf8').replace(/src:url\((fonts\/[^)]*\.woff2)\)[^;}]*/g, (_, f) => 'src:url(data:font/woff2;base64,' + readFileSync(dir + f).toString('base64') + ') format("woff2")') }; }); } };
const put = (n, t) => { const z = gzipSync(t, { level: 9, mtime: 0 }); writeFileSync(out + n + '.gz', z); console.log(n, Math.round(t.length / 1024) + ' KB', '->', Math.round(z.length / 1024) + ' KB'); };
for (const n of ['code', 'md', 'math']) { const r = await build({ entryPoints: ['src/' + n + '.js'], bundle: true, minify: true, format: 'esm', target: 'chrome120', write: false, legalComments: 'none', charset: 'utf8', plugins: [fonts] }); put(n + '.js', Buffer.from(r.outputFiles[0].contents)); }
put('mermaid.js', readFileSync('node_modules/mermaid/dist/mermaid.min.js'));
// Every library's licence goes into one file, as they all ask. Same text, one entry.
const { packages } = JSON.parse(readFileSync('package-lock.json', 'utf8')), texts = new Map;
for (const [k, v] of Object.entries(packages)) { if (!k || v.dev) continue; const name = k.replace(/.*node_modules\//, '') + ' ' + v.version, f = readdirSync(k).find(n => /^(licen[cs]e|copying)/i.test(n)), t = f ? readFileSync(k + '/' + f, 'utf8').replace(/\r/g, '').trim() : 'Licence: ' + v.license + '. The package has no licence file of its own.'; texts.set(t, [...(texts.get(t) || []), name]); }
writeFileSync('LICENCES.txt', [...texts].map(([t, n]) => n.sort().join(', ') + '\n\n' + t).join('\n\n' + '='.repeat(72) + '\n\n') + '\n');
