// Markdown the way GitHub shows it. Whatever the file holds is cleaned before it reaches the page: no scripts, no forms, no styles of its own.
import MarkdownIt from 'markdown-it';
import footnote from 'markdown-it-footnote';
import { full as emoji } from 'markdown-it-emoji';
import DOMPurify from 'dompurify';

const md = MarkdownIt({ html: true, linkify: true }).use(footnote).use(emoji, { shortcuts: {} });
// Math: $…$ in a line, $$…$$ on its own. A price ("$5 and $6") isn't math.
md.inline.ruler.after('escape', 'math', (s, quiet) => {
  if (s.src[s.pos] !== '$') return false; const two = s.src[s.pos + 1] === '$', w = two ? 2 : 1, a = s.pos + w; let e = a; for (;;) { e = s.src.indexOf(two ? '$$' : '$', e); if (e < 0 || e >= s.posMax) return false; if (s.src[e - 1] !== '\\') break; e += w; }
  const x = s.src.slice(a, e); if (!x.trim() || !two && (/^\s|\s$/.test(x) || /\d/.test(s.src[e + 1] || ''))) return false; if (!quiet) { const k = s.push('math', '', 0); k.content = x; k.block = two; } s.pos = e + w; return true; });
md.block.ruler.before('fence', 'mathblock', (s, a, b, quiet) => {
  const line = i => s.src.slice(s.bMarks[i] + s.tShift[i], s.eMarks[i]); if (!line(a).startsWith('$$')) return false; let x = line(a).slice(2), n = a; if (x.trimEnd().endsWith('$$') && x.trim().length > 2) x = x.trimEnd().slice(0, -2); else { for (n = a + 1; n < b && !line(n).trimEnd().endsWith('$$'); n++) x += '\n' + line(n); if (n >= b) return false; x += '\n' + line(n).trimEnd().slice(0, -2); }
  if (quiet) return true; const k = s.push('math', '', 0); k.content = x; k.block = true; k.map = [a, n + 1]; s.line = n + 1; return true; }, { alt: ['paragraph', 'blockquote', 'list'] });
const esc = md.utils.escapeHtml;
md.renderer.rules.math = (t, i) => t[i].block ? '<div class="math" data-block="1"' + at(t[i]) + '>' + esc(t[i].content) + '</div>' : '<span class="math">' + esc(t[i].content) + '</span>';
md.renderer.rules.fence = (t, i) => { const k = t[i], l = k.info.trim().split(/\s+/)[0]; return l.toLowerCase() === 'mermaid' ? '<div class="mermaid"' + at(k) + '>' + esc(k.content) + '</div>' : '<pre data-lang="' + esc(l) + '"' + at(k) + '><code>' + esc(k.content) + '</code></pre>'; };
const at = k => k.map ? ' data-line="' + (k.map[0] + 1) + '"' : '';
md.core.ruler.push('lines', s => { for (const k of s.tokens) if (k.map && k.nesting >= 0 && k.type !== 'inline') k.attrSet('data-line', String(k.map[0] + 1)); });
// - [ ] and - [x]
md.core.ruler.after('inline', 'tasks', s => { const T = s.tokens; for (let i = 2; i < T.length; i++) { if (T[i].type !== 'inline' || T[i - 1].type !== 'paragraph_open' || T[i - 2].type !== 'list_item_open') continue; const c = T[i].children[0], m = c && c.type === 'text' && /^\[([ xX])\]\s/.exec(c.content); if (!m) continue; c.content = c.content.slice(3); const b = new s.Token('html_inline', '', 0); b.content = '<input type="checkbox" disabled' + (m[1] === ' ' ? '' : ' checked') + (T[i].map ? ' data-task="' + (T[i].map[0] + 1) + '"' : '') + '>'; T[i].children.unshift(b); T[i - 2].attrJoin('class', 'task'); } });
// > [!NOTE] and friends
const KINDS = { NOTE: 'Note', TIP: 'Tip', IMPORTANT: 'Important', WARNING: 'Warning', CAUTION: 'Caution' };
md.core.ruler.after('inline', 'alerts', s => { const T = s.tokens; for (let i = 0; i < T.length - 2; i++) { if (T[i].type !== 'blockquote_open' || T[i + 2]?.type !== 'inline') continue; const k = T[i + 2], c = k.children, m = c[0]?.type === 'text' && /^\[!(\w+)\]\s*$/.exec(c[0].content), n = m && KINDS[m[1].toUpperCase()]; if (!n) continue; T[i].attrJoin('class', 'alert ' + n.toLowerCase()); c.splice(0, c[1]?.type === 'softbreak' ? 2 : 1); const b = new s.Token('html_block', '', 0); b.content = '<b class="alert-title">' + n + '</b>'; T.splice(i + 1, 0, b); } });
DOMPurify.addHook('afterSanitizeAttributes', n => { if (n.tagName === 'INPUT' && n.getAttribute('type') !== 'checkbox') n.remove(); });

const slug = (s, seen) => { let k = s.toLowerCase().trim().replace(/[^\p{L}\p{N}\s_-]/gu, '').replace(/\s/g, '-') || 'part'; const n = seen.get(k) || 0; seen.set(k, n + 1); return n ? k + '-' + n : k; };
export function render(text) {
  let front = null; const f = /^---\r?\n([\s\S]*?)\r?\n---[ \t]*(?:\r?\n|$)/.exec(text); let body = text; if (f) { front = f[1].split('\n').map(l => /^([\w .-]+):\s*(.*)$/.exec(l)).filter(Boolean).map(m => [m[1], m[2].replace(/^["']|["']$/g, '')]); body = '\n'.repeat(f[0].split('\n').length - 1) + text.slice(f[0].length); }
  const box = DOMPurify.sanitize(md.render(body), { RETURN_DOM: true, FORBID_TAGS: ['style', 'form', 'button', 'textarea', 'select', 'option', 'iframe', 'object', 'embed', 'video', 'audio', 'dialog', 'svg', 'link', 'base', 'meta'], FORBID_ATTR: ['style', 'srcset', 'background'], ADD_ATTR: ['data-line', 'data-lang', 'data-block', 'data-task', 'align', 'open'], ALLOW_UNKNOWN_PROTOCOLS: false }), seen = new Map, heads = [];
  // Names from the file can't stand in for the viewer's own parts: every id gets a prefix, and links inside the page follow it.
  for (const e of box.querySelectorAll('[id],[name]')) { if (e.id) e.id = 'md-' + e.id; e.removeAttribute('name'); } for (const h of box.querySelectorAll('h1,h2,h3,h4,h5,h6')) { h.id = 'md-' + slug(h.textContent, seen); heads.push({ id: h.id, level: +h.tagName[1], text: h.textContent }); }
  return { box, heads, front };
}
export const clean = (html, o) => DOMPurify.sanitize(html, o);
