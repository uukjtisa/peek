// The text and code editor: CodeMirror, with Peek's colours, a suggestion after the caret, and only what the viewers use.
import { EditorState, Compartment, Text, Prec } from '@codemirror/state';
import { EditorView, ViewPlugin, Decoration, WidgetType, keymap, lineNumbers, highlightActiveLine, highlightActiveLineGutter, drawSelection, dropCursor, rectangularSelection, crosshairCursor } from '@codemirror/view';
import { history, historyKeymap, defaultKeymap, indentWithTab, undo, redo, undoDepth, redoDepth, toggleComment, selectAll } from '@codemirror/commands';
import { StreamLanguage, syntaxHighlighting, HighlightStyle, bracketMatching, foldGutter, foldKeymap, indentOnInput, indentUnit } from '@codemirror/language';
import { search, SearchQuery, setSearchQuery, getSearchQuery, findNext, findPrevious, replaceNext, replaceAll, openSearchPanel, highlightSelectionMatches } from '@codemirror/search';
import { closeBrackets, closeBracketsKeymap } from '@codemirror/autocomplete';
import { tags as t, highlightTree, classHighlighter } from '@lezer/highlight';
import { javascript } from '@codemirror/lang-javascript';
import { python } from '@codemirror/lang-python';
import { html } from '@codemirror/lang-html';
import { css } from '@codemirror/lang-css';
import { json } from '@codemirror/lang-json';
import { markdown, markdownLanguage } from '@codemirror/lang-markdown';
import { xml } from '@codemirror/lang-xml';
import { cpp } from '@codemirror/lang-cpp';
import { java } from '@codemirror/lang-java';
import { rust } from '@codemirror/lang-rust';
import { go } from '@codemirror/lang-go';
import { php } from '@codemirror/lang-php';
import { sql } from '@codemirror/lang-sql';
import { yaml } from '@codemirror/lang-yaml';
import { lua } from '@codemirror/legacy-modes/mode/lua';
import { shell } from '@codemirror/legacy-modes/mode/shell';
import { powerShell } from '@codemirror/legacy-modes/mode/powershell';
import { toml } from '@codemirror/legacy-modes/mode/toml';
import { properties } from '@codemirror/legacy-modes/mode/properties';
import { csharp, kotlin, dart } from '@codemirror/legacy-modes/mode/clike';
import { ruby } from '@codemirror/legacy-modes/mode/ruby';
import { swift } from '@codemirror/legacy-modes/mode/swift';
import { cmake } from '@codemirror/legacy-modes/mode/cmake';
import { diff } from '@codemirror/legacy-modes/mode/diff';
import { dockerFile } from '@codemirror/legacy-modes/mode/dockerfile';

const old = m => () => StreamLanguage.define(m);
const LANGS = {
  JavaScript: ['js mjs cjs jsx', () => javascript({ jsx: true })], TypeScript: ['ts tsx mts', () => javascript({ jsx: true, typescript: true })], Python: ['py pyw', python], HTML: ['html htm xhtml', html], CSS: ['css scss less', css], JSON: ['json jsonc map webmanifest', json],
  Markdown: ['md markdown mdx', () => markdown({ base: markdownLanguage, codeLanguages: n => { const f = find(n); return f ? load(f).language : null; } })], XML: ['xml svg xaml plist rss', xml], 'C++': ['c h cpp hpp cc cxx hh ino', cpp], Java: ['java', java], Rust: ['rs', rust], Go: ['go', go], PHP: ['php', php], SQL: ['sql', sql], YAML: ['yml yaml', yaml],
  Lua: ['lua', old(lua)], Shell: ['sh bash zsh', old(shell)], PowerShell: ['ps1 psm1 psd1', old(powerShell)], TOML: ['toml', old(toml)], Settings: ['ini cfg conf properties env gitignore gitattributes editorconfig', old(properties)], 'C#': ['cs', old(csharp)], Kotlin: ['kt kts gradle', old(kotlin)], Dart: ['dart', old(dart)], Ruby: ['rb', old(ruby)], Swift: ['swift', old(swift)], CMake: ['cmake', old(cmake)], Diff: ['diff patch', old(diff)], Dockerfile: ['dockerfile', old(dockerFile)],
};
const ALIAS = { javascript: 'js', typescript: 'ts', python: 'py', shell: 'sh', console: 'sh', csharp: 'cs', 'c++': 'cpp', 'c#': 'cs', kotlin: 'kt', ruby: 'rb', rust: 'rs', markdown: 'md', powershell: 'ps1', golang: 'go' };
const made = {};
const find = name => { name = String(name || '').toLowerCase().trim(); name = ALIAS[name] || name; return Object.keys(LANGS).find(k => LANGS[k][0].split(' ').includes(name)); };
const load = k => made[k] ??= LANGS[k][1]();

const colours = HighlightStyle.define([
  { tag: [t.keyword, t.modifier, t.operatorKeyword, t.controlKeyword, t.definitionKeyword, t.moduleKeyword, t.tagName, t.angleBracket], color: 'var(--kw)', fontWeight: '700' }, { tag: t.heading, color: 'var(--kw)', fontWeight: '700' },
  { tag: [t.string, t.number, t.bool, t.null, t.attributeValue, t.regexp, t.special(t.string), t.url], color: 'var(--str)' }, { tag: [t.attributeName, t.annotation, t.meta, t.labelName, t.propertyName], color: 'var(--attr)' }, { tag: [t.comment, t.quote], color: 'var(--fg3)', fontStyle: 'italic' },
  { tag: [t.function(t.variableName), t.function(t.propertyName), t.className, t.typeName, t.namespace], color: 'var(--fn)' }, { tag: t.link, color: 'var(--accent)' }, { tag: t.strong, fontWeight: '700' }, { tag: t.emphasis, fontStyle: 'italic' }, { tag: t.strikethrough, textDecoration: 'line-through' }, { tag: t.invalid, color: 'var(--bad)' }, { tag: t.monospace, color: 'var(--str)' }, { tag: t.processingInstruction, color: 'var(--fg3)' },
]);
const look = EditorView.theme({
  '&': { height: '100%', color: 'var(--fg)', backgroundColor: 'var(--bg)', fontSize: 'calc(13.5px * var(--zoom,1))' }, '&.cm-focused': { outline: 'none' }, '.cm-scroller': { fontFamily: '"Cascadia Code","Cascadia Mono",Consolas,monospace', lineHeight: '1.6', overflow: 'auto' }, '.cm-content': { caretColor: 'var(--accent)', padding: '8px 0 40vh' }, '.cm-line': { padding: '0 14px 0 8px' },
  '.cm-gutters': { backgroundColor: 'var(--bg)', color: 'var(--fg3)', border: 'none', borderRight: '1px solid color-mix(in srgb,var(--fg3) 25%,transparent)' }, '.cm-lineNumbers .cm-gutterElement': { minWidth: '44px', padding: '0 8px 0 10px' }, '.cm-foldGutter .cm-gutterElement': { cursor: 'default', width: '14px' }, '.cm-activeLine': { backgroundColor: 'var(--cur)' }, '.cm-activeLineGutter': { backgroundColor: 'var(--cur)', color: 'var(--accent)' },
  '.cm-cursor,.cm-dropCursor': { borderLeftColor: 'var(--accent)', borderLeftWidth: '2px' }, '&.cm-focused>.cm-scroller>.cm-selectionLayer .cm-selectionBackground,.cm-selectionBackground': { background: 'var(--sel)' }, '.cm-selectionMatch': { backgroundColor: 'color-mix(in srgb,var(--accent) 14%,transparent)' }, '.cm-searchMatch': { backgroundColor: 'color-mix(in srgb,var(--accent) 28%,transparent)', borderRadius: '2px' }, '.cm-searchMatch-selected': { backgroundColor: 'color-mix(in srgb,var(--accent) 60%,transparent)' },
  '&.cm-focused .cm-matchingBracket': { backgroundColor: 'color-mix(in srgb,var(--accent) 24%,transparent)', outline: 'none' }, '.cm-foldPlaceholder': { background: 'var(--high)', border: 'none', color: 'var(--fg2)', padding: '0 6px' }, '.cm-ghost': { color: 'var(--fg3)' }, '.cm-panels': { display: 'none' },
});

// One faint suggestion at the end of the line: the word used most in this file that starts the way the word being typed does. Tab takes it.
class Ghost extends WidgetType { constructor(x) { super(); this.x = x; } eq(o) { return o.x === this.x; } toDOM() { const s = document.createElement('span'); s.className = 'cm-ghost'; s.textContent = this.x; return s; } }
const suggest = on => ViewPlugin.fromClass(class {
  constructor() { this.deco = Decoration.none; this.words = null; this.at = -1; this.rest = ''; }
  update(u) {
    if (u.docChanged) { this.stale = (this.stale || 0) + 1; if (this.stale > 40) this.words = null; } if (!u.docChanged && !u.selectionSet) return; this.deco = Decoration.none; this.rest = '';
    const typed = u.transactions.some(r => r.isUserEvent('input.type')); if (!on() || !typed || u.state.doc.length > 2e6) return; const s = u.state.selection.main; if (!s.empty) return; const line = u.state.doc.lineAt(s.head); if (line.to !== s.head) return;
    const m = /[\p{L}_$][\p{L}\p{N}_$]{2,}$/u.exec(line.text); if (!m) return; if (!this.words) { this.words = new Map; this.stale = 0; for (const w of u.state.sliceDoc(0, 4e5).match(/[\p{L}_$][\p{L}\p{N}_$]{4,40}/gu) || []) this.words.set(w, (this.words.get(w) || 0) + 1); }
    let best = '', n = 0; for (const [w, c] of this.words) if (w.length > m[0].length && w.startsWith(m[0]) && (c > n || c === n && w.length < best.length)) { best = w; n = c; } if (!best) return; this.rest = best.slice(m[0].length); this.at = s.head; this.deco = Decoration.set([Decoration.widget({ widget: new Ghost(this.rest), side: 1 }).range(s.head)]);
  }
}, { decorations: v => v.deco });

export function make({ parent, text, ext, wrap, words, change, move }) {
  const lang = new Compartment, wrapping = new Compartment, ghost = suggest(words), key = find(ext), rows = Text.of(text.split('\n'));
  const take = v => { const g = v.plugin(ghost); if (!g || !g.rest || g.at !== v.state.selection.main.head) return false; const x = g.rest; v.dispatch({ changes: { from: g.at, insert: x }, selection: { anchor: g.at + x.length }, userEvent: 'input.complete' }); return true; };
  const v = new EditorView({ parent, state: EditorState.create({ doc: rows, extensions: [Prec.high(keymap.of([{ key: 'Tab', run: take }])), lineNumbers(), foldGutter({ openText: '⌄', closedText: '›' }), highlightActiveLine(), highlightActiveLineGutter(), history(), drawSelection(), dropCursor(), EditorState.allowMultipleSelections.of(true), rectangularSelection(), crosshairCursor(), indentOnInput(), indentUnit.of(/^\t/m.test(text) ? '\t' : ' '.repeat(tabOf(text))), EditorState.tabSize.of(4), bracketMatching(), closeBrackets(), highlightSelectionMatches(), search({ createPanel: () => ({ dom: document.createElement('i') }) }), syntaxHighlighting(colours), look, ghost, lang.of(key ? load(key) : []), wrapping.of(wrap ? EditorView.lineWrapping : []), keymap.of([...closeBracketsKeymap, ...defaultKeymap.filter(k => k.key !== 'Mod-/'), { key: 'Mod-/', run: toggleComment }, ...historyKeymap, ...foldKeymap, indentWithTab]), EditorView.updateListener.of(u => { if (u.docChanged) change(u); if (u.docChanged || u.selectionSet) move(u.state); })] }) });
  return {
    view: v, language: key || 'Plain text', text: () => v.state.doc.toString(), doc: () => v.state.doc, same: d => v.state.doc.eq(d), canUndo: () => undoDepth(v.state) > 0, canRedo: () => redoDepth(v.state) > 0, undo: () => undo(v), redo: () => redo(v), wrap: on => v.dispatch({ effects: wrapping.reconfigure(on ? EditorView.lineWrapping : []) }),
    set: x => v.dispatch({ changes: { from: 0, to: v.state.doc.length, insert: x } }), focus: () => v.focus(), all: () => selectAll(v), comment: () => toggleComment(v), indent: () => { const u = v.state.facet(indentUnit); return u === '\t' ? 'Tabs' : 'Spaces: ' + u.length; },
    top: () => v.state.doc.lineAt(v.lineBlockAtHeight(v.scrollDOM.scrollTop).from).number, toLine: (n, sel) => { const l = v.state.doc.line(Math.max(1, Math.min(v.state.doc.lines, n))); v.dispatch({ ...(sel && { selection: { anchor: l.from } }), effects: EditorView.scrollIntoView(l.from, { y: sel ? 'center' : 'start' }) }); },
    query: o => { openSearchPanel(v); const q = new SearchQuery(o); v.dispatch({ effects: setSearchQuery.of(q) }); return q.valid; }, next: () => findNext(v), prev: () => findPrevious(v), replace: () => replaceNext(v), replaceAll: () => replaceAll(v),
    count: () => { const q = getSearchQuery(v.state); if (!q.search || !q.valid) return [0, 0]; let n = 0, at = 0; const h = v.state.selection.main.from; for (const c = q.getCursor(v.state); !c.next().done && n < 10000;) { n++; if (c.value.from === h) at = n; } return [at, n]; },
    picked: () => { const s = v.state.selection.main; return v.state.sliceDoc(s.from, s.to); }, put: (x, a, b) => { const s = v.state.selection.main; v.dispatch({ changes: { from: s.from, to: s.to, insert: x }, selection: { anchor: s.from + (a ?? x.length), head: s.from + (b ?? a ?? x.length) }, userEvent: 'input.paste' }); v.focus(); },
  };
}
function tabOf(x) { const n = { 2: 0, 4: 0, 8: 0 }; let was = 0; for (const l of x.slice(0, 60000).split('\n')) { const k = /^ */.exec(l)[0].length; if (l.trim()) { const d = Math.abs(k - was); if (n[d] !== undefined) n[d]++; was = k; } } return n[2] > n[4] ? 2 : 4; }
const esc = s => s.replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
// Colours for a block of code on a page.
export function paint(code, name) { const k = find(name); if (!k || code.length > 200000) return esc(code); const l = load(k).language || load(k); let out = '', at = 0; highlightTree(l.parser.parse(code), classHighlighter, (a, b, c) => { out += esc(code.slice(at, a)) + '<span class="' + c + '">' + esc(code.slice(a, b)) + '</span>'; at = b; }); return out + esc(code.slice(at)); }
export const knows = ext => !!find(ext);
