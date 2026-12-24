// What Peek's games share: sound (made beside the game by sound.js), keys, mouse, saving, the pause menu, and steps of time.
'use strict';
const K = (() => {
const $ = (s, e = document) => e.querySelector(s), clamp = (x, a, b) => Math.min(b, Math.max(a, x)), lerp = (a, b, t) => a + (b - a) * t, rnd = (a = 1, b) => b === undefined ? Math.random() * a : a + Math.random() * (b - a), pick = a => a[Math.random() * a.length | 0], TAU = Math.PI * 2;
const store = (k, v) => { try { if (v === undefined) return JSON.parse(localStorage['game:' + k] || 'null'); localStorage['game:' + k] = JSON.stringify(v); } catch { return null; } };
const opt = Object.assign({ sound: .8, blood: false, shake: 1, sens: 1 }, store('opt') || {}), keep = () => store('opt', opt);
// A helper that works beside the game, made of one or more of its files
const worker = async (...files) => { const t = await Promise.all(files.map(async f => { const r = await fetch(f); if (!r.ok) throw Error(f + ' ' + r.status); return r.text(); })); const w = new Worker(URL.createObjectURL(new Blob([t.join('\n')], { type: 'text/javascript' }))); w.onerror = e => console.error('helper', files.join(), e.message, e.lineno); return w; };
// ---- sound ----
// Each sound is made a few times over, each a little different, then played with another pitch, place and distance every time.
let ac = null, out = null, wet = null, dry = null, hall = null, place = 'hall', maker = null; const bank = {}, asked = {}, late = {}, loops = {}, rooms = {}, SR = 44100;
maker = worker('sound.js').then(w => { w.onmessage = e => { const { k, loop, room, a, bad } = e.data; if (bad) return console.error('sound', k || room, bad); if (room) { rooms[room] = a; return setRoom(); } if (loop) { loops[k] = a[0]; for (const f of late['~' + k] || []) f(); delete late['~' + k]; return; } (bank[k] ||= []).push(a[0]); const l = late[k]; if (l && performance.now() - l[0] < 170) play(k, l[1]); delete late[k]; }; return w; });
const ask = m => maker.then(w => w.postMessage(m)), order = (k, n = 1) => { const a = asked[k] || 0; for (let i = a; i < n; i++) ask({ k }); asked[k] = Math.max(a, n); };
const buf = x => { const b = ac.createBuffer(1, x.length, SR); b.copyToChannel(x, 0); return b; };
function setRoom() { if (!ac) return; const r = rooms[place]; if (!r) { if (!asked['@' + place]) { asked['@' + place] = 1; ask({ room: place }); } return; } if (hall.is == place) return; const b = ac.createBuffer(2, r[0].length, SR); r.forEach((d, i) => b.copyToChannel(d, i)); hall.buffer = b; hall.is = place; }
function wake() {
  if (ac) { if (ac.state == 'suspended' && !document.hidden) ac.resume(); return; }
  ac = new AudioContext({ sampleRate: SR }); const c = ac.createDynamicsCompressor(); c.threshold.value = -14; c.ratio.value = 5; c.attack.value = .002; c.release.value = .16; out = ac.createGain(); out.gain.value = opt.sound; out.connect(c).connect(ac.destination); dry = ac.createGain(); dry.connect(out); hall = ac.createConvolver(); wet = ac.createGain(); wet.gain.value = .26; wet.connect(hall).connect(out); setRoom();
}
// play('boom', { v: loudness, p: pitch, x: -1..1 left to right, d: 0 near..1 far, at: [right, up, back] in metres for headphones })
let live = 0; function play(k, o = {}) {
  const { v = 1, p = 1, x = 0, d = 0, room = 1, at = null } = o; if (!ac || opt.sound <= 0 || v < .015 || live > 44) return; const b = bank[k]; if (!b || !b.length) { late[k] = [performance.now(), o]; order(k, 1); return; } if ((asked[k] || 0) < 3 && b.length >= asked[k]) order(k, asked[k] + 1);
  const i = Math.random() * b.length | 0; if (b[i] instanceof Float32Array) b[i] = buf(b[i]); const s = ac.createBufferSource(), g = ac.createGain(), f = ac.createBiquadFilter(); s.buffer = b[i]; s.playbackRate.value = p * rnd(.93, 1.07); g.gain.value = v * (1 - d * .75); f.type = 'lowpass'; f.frequency.value = lerp(18000, 650, Math.sqrt(clamp(d, 0, 1)));
  let n; if (at) { n = ac.createPanner(); n.panningModel = 'HRTF'; n.distanceModel = 'linear'; n.rolloffFactor = 0; n.positionX.value = at[0]; n.positionY.value = at[1]; n.positionZ.value = at[2]; } else { n = ac.createStereoPanner(); n.pan.value = clamp(x, -1, 1) * .85; }
  s.connect(f).connect(g).connect(n); n.connect(dry); if (room) { if (room == 1) n.connect(wet); else { const q = ac.createGain(); q.gain.value = room; n.connect(q).connect(wet); } } live++; s.onended = () => { live--; n.disconnect(); }; s.start();
}
// A sound that goes on: .v(loudness, pitch) and .stop()
function loop(k, v = 0) {
  let g = null, s = null, dead = false, was = [v, 1]; const go = () => { if (dead || !ac) return; s = ac.createBufferSource(); g = ac.createGain(); s.buffer = loops[k] instanceof Float32Array ? loops[k] = buf(loops[k]) : loops[k]; s.loop = true; g.gain.value = was[0]; s.playbackRate.value = was[1]; s.connect(g).connect(dry); s.start(); };
  if (loops[k]) go(); else { (late['~' + k] ||= []).push(go); if (!asked['~' + k]) { asked['~' + k] = 1; ask({ k, loop: 1 }); } }
  return { v: (x, p = 1) => { was = [x, p]; if (!g) return; g.gain.setTargetAtTime(x, ac.currentTime, .12); s.playbackRate.setTargetAtTime(p, ac.currentTime, .15); }, stop: () => { dead = true; if (!g) return; g.gain.setTargetAtTime(0, ac.currentTime, .1); s.stop(ac.currentTime + .6); } };
}
const ready = (...names) => names.forEach(n => order(n, 2)), room = (k, w = .26) => { place = k; if (wet) { wet.gain.setTargetAtTime(w, ac.currentTime, .3); setRoom(); } };
// ---- the frame: fixed steps of time for the rules, as many pictures as the screen shows ----
function run(step, draw, hz = 60) { let last = 0, acc = 0, on = true, slow = 1, idle = 0; const dt = 1 / hz, f = t => { if (!on) return; requestAnimationFrame(f); const d = Math.min(.1, (t - last) / 1000 || 0); last = t; if (!paused) { acc += d * slow; let n = 0; while (acc >= dt && n++ < 5 * hz / 60) { step(dt); acc -= dt; } if (acc > dt * 2) acc = 0; } else if (menu && idle++ & 3) return; draw(d, acc / dt); }; requestAnimationFrame(f); return { stop: () => on = false, slow: x => slow = x }; }
let paused = false, menu = null; const key = {}; addEventListener('keydown', e => { if (!e.repeat) key[e.code] = true; }); addEventListener('keyup', e => key[e.code] = false); addEventListener('blur', () => { for (const k in key) key[k] = false; }); for (const e of ['pointerdown', 'keydown']) addEventListener(e, wake, { capture: true });
// A hidden page is quiet and its game waits
document.addEventListener('visibilitychange', () => { if (document.hidden) { dispatchEvent(new Event('wait-please')); ac?.suspend(); } else if (ac) ac.resume(); });
const SLIDE = (k, n, a, b, s) => '<label>' + n + '<input type="range" min="' + a + '" max="' + b + '" step="' + s + '" value="' + opt[k] + '" data-o="' + k + '"></label>';
// The pause box. `acts`: its buttons. `on`: what a [data-do] inside does. `tabs`: { name: [sign, title, () => html, after] }, with the settings as one of them
function pause(on, o = {}) {
  paused = on; menu?.remove(); menu = null; if (!on) return o.back?.(); const m = menu = document.createElement('div'), acts = o.acts || [['Go on', () => pause(false, o)]]; m.className = 'pause';
  const sets = SLIDE('sound', 'Sound', 0, 1, .05) + (o.three ? SLIDE('sens', 'Mouse speed', .3, 2.5, .1) + SLIDE('shake', 'Screen shake', 0, 1.5, .1) : '') + (o.gore ? '<label>Blood<input type="checkbox" ' + (opt.blood ? 'checked' : '') + ' data-o="blood"></label>' : ''), btns = acts.length ? '<div class="acts">' + acts.map((a, i) => '<button' + (i ? '' : ' class="main"') + ' data-i="' + i + '">' + a[0] + '</button>').join('') + '</div>' : '';
  const all = o.tabs && { ...o.tabs, set: ['E713', 'Settings', () => '<div class="sets">' + sets + '</div>'] }; let tab = o.tab || (all && Object.keys(all)[0]);
  const draw = () => { m.innerHTML = all ? '<div class="box tabbed"><div class="head"><h2>' + (o.title || 'Paused') + '</h2><span class="dim">' + (o.sub || '') + '</span></div><div class="tabs" role="tablist">' + Object.entries(all).map(([k, t]) => '<button role="tab" aria-selected="' + (k == tab) + '" data-tab="' + k + '" title="' + t[1] + '" aria-label="' + t[1] + '"><span class="ic">&#x' + t[0] + ';</span><span>' + t[1] + '</span></button>').join('') + '</div><div class="in">' + (tab == Object.keys(all)[0] ? btns : '') + all[tab][2]() + '</div></div>' : '<div class="box' + (o.wide ? ' wide' : '') + '"><h2>' + (o.title || 'Paused') + '</h2>' + (o.html || '') + btns + sets + '</div>'; all?.[tab][3]?.(m); };
  draw(); document.body.append(m); all?.[tab][3]?.(m);
  m.onclick = e => { const b = e.target.closest('button'); if (!b) return; const d = b.dataset; if (d.i != null || d.do || d.tab) play('click', { v: .4, room: 0 }); if (d.tab) { tab = d.tab; draw(); m.querySelector('[aria-selected=true]').focus(); } else if (d.i != null) acts[d.i][1](); else if (d.do) o.on?.[d.do]?.(d.v, draw); };
  m.oninput = e => { const k = e.target.dataset.o; if (!k) return; opt[k] = e.target.type == 'checkbox' ? e.target.checked : +e.target.value; keep(); if (k == 'sound' && out) out.gain.value = opt.sound; }; m.onchange = e => { const d = e.target.dataset; if (d.set) o.on?.[d.set]?.(d.v, e.target.checked); }; m.querySelector('.main')?.focus();
}
return { $, clamp, lerp, rnd, pick, TAU, store, opt, keep, play, loop, ready, room, wake, run, worker, key, pause, get paused() { return paused; }, SR, get ac() { return ac; } };
})();
