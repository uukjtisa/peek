// Vampiric rage: whatever you hit while raging gives you part of its life. Its four upgrades keep what you can't hold, let wounds go on
// bleeding to you, turn your dash into bats, and throw everything you drank out again when the rage ends.
'use strict';
const BLOOD = [2.6, .05, .1]; let sips = [], bats = [], drankT = 0;
const shellMost = () => 35 * lv('vampshell');
// a sip on its way: it leaves whoever was hit and heals when it reaches you
function drink(m, real, how, x, y, z) {
  if (!lv('ragevamp') || real <= 0 || P.dead || how == 'fire' || how == 'vein' && !lv('vampbleed') || how != 'vein' && !(P.rage > 0)) return;
  const n = how == 'vein' ? real * .5 : Math.min(real * (how == 'boom' ? .02 : .04) * (1 + 2 * (1 - P.hp / P.max)), Math.max(0, 50 - drankT)); if (how != 'vein') drankT += n; if (n < .05) return;
  if (sips.length < 60) sips.push({ x, y, z, n, l: 0, m: .24 + Math.hypot(x - P.x, z - P.z) * .02, u: rnd(-1, 1), v: rnd(.3, 1.1) }); else took(n);
  if (how != 'vein' && lv('vampbleed') && m.hp > 0) m.vein = { t: 2 + 1.5 * lv('vampbleed'), d: 9 * lv('vampbleed') };
}
const ribbon = (s, q) => { const k = Math.sin(q * Math.PI), c = Math.cos(yaw), n = Math.sin(yaw); return [lerp(s.x, P.x - n * .45, q) + c * (s.u * k * .9 + .12 * s.u), lerp(s.y, P.y + 1.12, q) + s.v * k * .6, lerp(s.z, P.z - c * .45, q) - n * (s.u * k * .9 + .12 * s.u)]; };
function took(n) { P.drunk = Math.min(200, (P.drunk || 0) + n); const a = Math.min(n, Math.max(0, P.max - P.hp)); P.hp += a; if (n > a && lv('vampshell')) P.blood = Math.min(shellMost(), (P.blood || 0) + (n - a) * 1.4); }
// the end of the rage: what was drunk goes out in every direction
function harvest() {
  const n = lv('vampburst'), q = P.drunk || 0; P.drunk = 0; if (!n || q < 6 || P.dead) return; const f = q / 200, r = 4.5 + 6 * f, dmg = (65 + 150 * f) * n; K.play('boom', { v: .9, p: .8 }); K.play('slam', { v: .8, p: .8 }); shake = Math.min(1.2, shake + .7); slowT = Math.max(slowT, .25); rings.push({ x: P.x, y: P.y + .3, z: P.z, l: 0, m: .45, r, c: [1.3, .05, .09] }); rings.push({ x: P.x, y: P.y + 1.1, z: P.z, l: 0, m: .55, r: r * .7, c: [1.1, .04, .07] }); flash(P.x, P.y + 1, P.z, r * 1.8, 1.5, .02, .04, .3);
  for (let i = 0; i < 110; i++) { const a = rnd(TAU), v = rnd(.5, 1) * r * 2.2, o = 1.3 + rnd(1.2); puff(P.x + Math.cos(a) * o, P.y + rnd(.1, 1.3), P.z + Math.sin(a) * o, { v: .8, dx: Math.cos(a) * v, dz: Math.sin(a) * v, up: rnd(1, 4.5), s: rnd(.04, .15), c: [rnd(.22, .5), .006, .014], a: .95, m: .8, f: 10, g: .1 }); } for (let i = 0; i < 26; i++) { const a = i / 26 * TAU; puff(P.x + Math.cos(a) * 1.6, P.y + .2, P.z + Math.sin(a) * 1.6, { v: .4, dx: Math.cos(a) * r * 2.4, dz: Math.sin(a) * r * 2.4, s: .3, c: [.3, .01, .02], a: .55, m: .5, g: 2 }); } for (let i = 0; i < 9; i++) { const a = i / 9 * TAU + rnd(.4), d = rnd(1.5, r * .8); stain(P.x + Math.cos(a) * d, P.y, P.z + Math.sin(a) * d, rnd(.5, 1)); }
  for (const m of M.slice()) { const dx = m.x - P.x, dz = m.z - P.z, d = Math.hypot(dx, dz) || 1; if (d > r + m.r || Math.abs(m.y - P.y) > 3.5 || m.born > 0) continue; const w = m.k.heavy || 1; m.vx += dx / d * 16 / w; m.vz += dz / d * 16 / w; m.vy += 6 / w; harm(m, dmg * (1 - .5 * d / r), m.x, m.y + m.h * .5, m.z, 'boom'); } tell('Red harvest');
}
const batting = () => P.rage > 0 && P.go > 0 && lv('vampbats') > 0;
function bloodStep(dt) {
  drankT = Math.max(0, drankT - 36 * dt); if (P.rage > 0) P.wasRage = 1; else if (P.wasRage) { P.wasRage = 0; harvest(); } if (P.blood > 0 && !(P.rage > 0)) P.blood = Math.max(0, P.blood - 2.5 * dt);
  for (let i = sips.length; i--;) { const s = sips[i], u = (s.l += dt) / s.m; if (u >= 1) { sips.splice(i, 1); if (!P.dead) took(s.n); continue; } const p = ribbon(s, u * u); if (s.p) rings.push({ a: s.p, b: p, l: 0, m: .2, c: [1.15, .012, .024], w: .009 + Math.min(.013, s.n * .001) }); if (Math.random() < .3) puff(...p, { v: .15, s: .035, c: [.45, .008, .016], a: .9, m: .45, f: 6, g: .1 }); s.p = p; }
  for (const m of M.slice()) if (m.vein) { const q = m.vein; q.t -= dt; if ((q.w = (q.w || 0) - dt) < 0) { q.w = .25; const x = m.x + rnd(-.2, .2), y = m.y + m.h * rnd(.4, .7), z = m.z + rnd(-.2, .2); puff(x, y, z, { v: .6, s: .07, c: [.5, .01, .02], a: .9, m: .6, f: 9, g: .1 }); if (Math.hypot(m.x - P.x, m.z - P.z) < 16) { const s = { x, y, z, u: rnd(-1, 1), v: rnd(.2, .9) }; let a = [x, y, z]; for (let i = 1; i < 9; i++) { const b = ribbon(s, i / 8); rings.push({ a, b, l: 0, m: .26, c: [.9, .012, .02], w: .007 }); a = b; } } harm(m, q.d * .25 / (P.rage > 0 ? 1.5 : 1), x, y, z, 'vein'); } if (q.t <= 0) m.vein = null; }
  // the swarm: out of reach while it lasts, and it bites everybody once
  if (batting()) { P.safe = Math.max(P.safe, .14); P.bit ||= new Set(); for (let i = 0; i < 2 && bats.length < 46; i++) { const a = rnd(-1.5, 1.5), o = rnd(1.8, 3.4), ux = P.gx * Math.cos(a) - P.gz * Math.sin(a), uz = P.gz * Math.cos(a) + P.gx * Math.sin(a); bats.push({ x: P.x + ux * o, y: P.y + rnd(.3, 2.6), z: P.z + uz * o, vx: P.gx * rnd(13, 25) + rnd(-3, 3), vy: rnd(-1, 2.4), vz: P.gz * rnd(13, 25) + rnd(-3, 3), a: rnd(9), l: rnd(.5, 1), s: rnd(.7, 1.15) }); } for (const m of M.slice()) if (!P.bit.has(m) && !(m.born > 0) && Math.hypot(m.x - P.x, m.z - P.z) < 2.3 + m.r && Math.abs(m.y + m.h / 2 - P.y - .9) < 2 + m.h / 2) { P.bit.add(m); snd('chitter', m.x, m.y + 1, m.z, .6, 1.8); harm(m, 55, m.x, m.y + m.h * .6, m.z, 'bite'); } } else P.bit = null;
  for (let i = bats.length; i--;) { const b = bats[i]; if ((b.l -= dt) < 0) { bats.splice(i, 1); continue; } b.a += dt * 34; const k = Math.exp(-dt * 2.6); b.vx = b.vx * k + rnd(-26, 26) * dt; b.vy = b.vy * k + (rnd(-16, 24)) * dt; b.vz = b.vz * k + rnd(-26, 26) * dt; b.x += b.vx * dt; b.y += b.vy * dt; b.z += b.vz * dt; }
}
function bloodDraw() {
  for (const b of bats) {
    if (Math.hypot(b.x - P.x, b.y - P.y - 1.6, b.z - P.z) < 1.1) continue; const f = Math.atan2(-b.vx, -b.vz), q = QT.yaw(f), s = b.s * Math.min(1, b.l * 4), w = Math.sin(b.a) * .75, c = [.012, .009, .012]; G.round(b.x, b.y, b.z, .032 * s, .034 * s, .06 * s, q, c, 24, .03 * s); G.round(b.x - Math.sin(f) * .06 * s, b.y + .025 * s, b.z - Math.cos(f) * .06 * s, .024 * s, .024 * s, .026 * s, q, c, 24, .02 * s);
    for (const i of [-1, 1]) { const e = QT.rot(q, [i * .012 * s, .055 * s, -.055 * s]); G.cyl(b.x + e[0], b.y + e[1], b.z + e[2], .008 * s, .018 * s, .008 * s, q, c, 24, 0); let x = .03, y = 0; for (const [l, t, d] of [[.075, w, .05], [.085, w - .55, .036]]) { const C = Math.cos(t), N = Math.sin(t), o = QT.rot(q, [i * (x + l * C) * s, (y + l * N) * s, d * .3 * s]); G.box(b.x + o[0], b.y + o[1], b.z + o[2], l * 1.06 * s, .004, d * s, QT.mul(q, QT.ax(0, 0, 1, t * i)), c, 24); x += 2 * l * C; y += 2 * l * N; } }
  }
}
const bloodNew = () => { sips = []; bats = []; };
