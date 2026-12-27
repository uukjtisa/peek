// How strong your hand is, and what a swing does to whoever hangs from it. Every joint feels the pull of all that lies beyond it, seen from your hand:
// held by a foot the hip carries the whole body, held by the head the neck does. Carrying somebody about is far below what a joint can take.
'use strict';
let gripS = .6; const HAND9 = { x: 0, y: 0, on: null };   // gripS 0 to 1: the middle is a hand that feels the weight, at 1 the held spot is where the pointer is
const grip9 = () => (Math.max(0, gripS - .5) * 2) ** 2.2, soft9 = () => gripS < .5 ? lerp(.22, 1, gripS * 2) : 1;
// where the hand is in this half of a step: the pointer jumps from picture to picture, the hand doesn't
function handAt(last) { if (HAND9.on != held) { HAND9.on = held; const [x, y] = at9(held.g ||= spotOn(held.p.b, held.p.x, held.p.y)); HAND9.x = x; HAND9.y = y; } const f = last || !held.p.b.parts ? 1 : .5, s = held.hit, X = held.x + (s?.dx || 0), Y = Math.min(FLOOR - 3, held.y + (s?.dy || 0)), dx = (X - HAND9.x) * f, dy = (Y - HAND9.y) * f, l = Math.hypot(dx, dy), k = l > 95 ? 95 / l : 1; HAND9.x += dx * k; HAND9.y += dy * k; }
function clutch() { const g = held.g, u = grip9(); if (!g || u <= 0 || held.p.b.off || held.hit) return; const [x, y] = at9(g); shove(g, (HAND9.x - x) * u, (HAND9.y - y) * u, .35); }
// however fast the hand goes, the rest of the body comes along: from the held spot outwards nothing is left further behind than its bones allow
function reach9() { const b = held.p.b; if (!b.parts || grip9() <= 0) return; const L9 = b.parts.filter(k => !k.cut && !k.off && k.s), seen = new Set((held.g || []).map(q => q[0])); if (!seen.size) return; for (let n = 0; n < 8; n++) { let more = false; for (const k of L9) { const a = seen.has(k.p), c = seen.has(k.q); if (a == c) continue; const [f, t] = a ? [k.p, k.q] : [k.q, k.p]; seen.add(t); more = true; if (t.pin) continue; const dx = t.x - f.x, dy = t.y - f.y, d = Math.hypot(dx, dy) || 1, most = k.s.l * 1.06; if (d > most) { const e = (d - most) / d; t.x -= dx * e; t.y -= dy * e; } } if (!more) break; } }
// ---- what the joints feel ----
// how many times its own weight can hang from a joint of this part: neck, chest, belly, upper arm, forearm, thigh, shank, tail
const HOLDS = [7.5, 15, 13, 7, 6.5, 10, 9, 10, 9, 10, 9, 9, 7], joint9 = (b, i) => { const K0 = KINDS[b.kind]; return HOLDS[i] * Math.sqrt(K0.tough || 1) * (b.org.drug.iron > 0 ? 3 : 1) * (b.org.drug.bounce > 0 ? 2.5 : 1) * (b.parts[i].broken ? .8 : 1) * (b.parts[i].frost > .7 ? .5 : 1); };
// everything on the far side of part i, seen from the hand
function beyond(b, i, from) { const seen = new Set(from), L9 = b.parts.filter((k, j) => j != i && !k.cut && !k.off); let n = -1; while (n != seen.size) { n = seen.size; for (const k of L9) { if (seen.has(k.p)) seen.add(k.q); else if (seen.has(k.q)) seen.add(k.p); } } const k = b.parts[i], far = seen.has(k.p) ? k.q : k.p; if (seen.has(k.p) && seen.has(k.q)) return null; const out = new Set([far]); n = -1; while (n != out.size) { n = out.size; for (const k of L9) { if (out.has(k.p)) out.add(k.q); else if (out.has(k.q)) out.add(k.p); } } return [...out]; }
function loads(b, h) {
  const from = held.g.filter(q => q[1] > .15).map(q => q[0]), [hx, hy] = at9(held.g), [ox, oy] = held.was9 || [hx, hy]; held.was9 = [hx, hy]; const vx0 = held.vx9 = lerp(held.vx9 || 0, hx - ox, .25), vy0 = held.vy9 = lerp(held.vy9 || 0, hy - oy, .25), all = b.pts.reduce((s, p) => s + (p.w ? 1 / p.w : 0), 0) || 1, out = [];
  b.parts.forEach((k, i) => { if (k.cut || k.off) return; const L9 = beyond(b, i, from); if (!L9) return; let m = 0, x = 0, y = 0, vx = 0, vy = 0; for (const p of L9) { const w = p.w ? 1 / p.w : 0; m += w; x += p.x * w; y += p.y * w; vx += (p.x - p.px) * w; vy += (p.y - p.py) * w; } if (!m) return; x = x / m - hx; y = y / m - hy; vx = vx / m - vx0; vy = vy / m - vy0; const r2 = Math.max(400, x * x + y * y), w = (x * vy - y * vx) / r2 / h; out.push([i, m / all * w * w * Math.sqrt(r2) / GRAV]); }); return out;
}
function swung(h) {
  const b = held.p.b; if (!b.parts || typeof swing1 != 'undefined' && swing1) return; held.rest9 = (held.rest9 || 0) - h; let i = -1, u = 0;
  for (const [n, f] of loads(b, h)) { const k = b.parts[n], v = f / joint9(b, n); k.pull9 = Math.max(0, (k.pull9 || 0) + (v > 1 ? Math.min(3, v - .75) : -.9) * h); if (v > u) { u = v; i = n; } }
  if (u < .8) return; const k = b.parts[i];   // only the joint that suffers most gives way, and then the others get a moment
  if (T > (b.creak9 || 0)) { b.creak9 = T + .34; say('crack', k.p.x, .16 + Math.min(.3, k.pull9 * .4), .55, 0); if (awake(b)) { b.panic = Math.min(1, (b.panic || 0) + .3); say1(b, 'ouch', .4); } }
  if (held.rest9 > 0) return; if (k.pull9 > .42 && !k.broken) { snap9(b, i); k.pull9 = .1; held.rest9 = .3; }
  else if (k.pull9 > .95 && u > 1.35 && k.broken && i != 1 && gore == 2 && !(b.org.drug.iron > 0)) { sever(b, i); for (const q of b.parts) q.pull9 = 0; say('bone', k.p.x, 1, .8, 0); say('flesh', k.p.x, 1, .7, 0); pause9(.05); shook(.3); find('swung'); const g = held.g = spotOn(b, held.x, held.y); held.rest9 = .8; if (b.parts[g.part ?? 1]?.off) held = null; }
}
function snap9(b, i) { const k = b.parts[i], o = b.org, x = (k.p.x + k.q.x) / 2, y = (k.p.y + k.q.y) / 2; k.broken = 1; k.hp = Math.min(k.hp, .35); k.bruise = Math.min(1, (k.bruise || 0) + .6); say('bone', x, 1, rnd(.85, 1.05), 0); pause9(.03); shook(.14); if (!KINDS[b.kind].dry && !KINDS[b.kind].metal) { o.pain = Math.min(2.2, o.pain + (i > 2 ? .8 : 1.1)); b.hurtT = .6; if (i == 0) { o.ko = Math.max(o.ko, 5); o.brain -= .35; o.why = 'head'; } } if (awake(b)) say1(b, 'scream', .8); redness(b, x, y, 6); }
// ---- turned with A or D, somebody keeps that angle while you hold them, with arms and legs hanging from it ----
function poise(b) {
  if (held.turn8) { held.a9 = null; return; } const ang = Math.atan2(b.n.y - b.s.y, b.n.x - b.s.x), T9 = [b.h, b.n, b.c, b.s], [x, y] = at9(held.g); if (b.parts[2].cut || b.parts[1].off) return; if (held.a9 == null) held.a9 = ang; const e = wrap(held.a9 - ang), dx = b.n.x - b.s.x, dy = b.n.y - b.s.y, v = (dx * (b.n.y - b.n.py - b.s.y + b.s.py) - dy * (b.n.x - b.n.px - b.s.x + b.s.px)) / (dx * dx + dy * dy || 1), m = .02 + gripS * .1, d = clamp(e * .16 - v * .55, -m, m); for (const p of T9) if (!p.pin) { p.px += d * (p.y - y); p.py -= d * (p.x - x); }
}
// ---- head down for a while: the blood runs into the head. Red first, then dizzy, then gone, and far too long is the end. Upright again it staggers ----
function headDown(b, h) {
  const K0 = KINDS[b.kind], o = b.org; if (K0.dry || K0.metal || o.end || o.bony || o.gone9) { b.rush9 = 0; return; } const z = K0.k * b.size, inv = wildOf(b) ? b.f[0].y < b.c.y - 12 * z && b.h.y > b.c.y : b.h.y > b.s.y + 26 * z, was = b.rush9 || 0; b.rush9 = clamp(was + (inv ? h / 42 : -h / 11), 0, 1.7); const r = b.rush9; if (r < .08) return;
  if (inv) { if (r > .3 && !(o.drug.numb > 0)) o.pain = Math.max(o.pain, Math.min(1, r * .75)); if (r > .55) b.scare9 = Math.max(b.scare9 || 0, Math.min(.9, r * .7)); if (awake(b) && Math.random() < h * r * .6) say1(b, r > .7 ? 'groan' : 'gasp', .45); if (r > 1) { o.ko = Math.max(o.ko, 2.5); find('flipped'); } if (r > 1.35) { o.why = 'flip'; o.brain -= h * .03; } return; }
  if (r > .25 && b.bal?.how == 'stand' && awake(b)) { const s = Math.sin(T * 2.3 + b.id) * r * .055; for (const p of [b.h, b.n, b.c]) p.px -= s; if (r > .5 && Math.random() < h * r * .5) fall(b, b.bal); }
}
