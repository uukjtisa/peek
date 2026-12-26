// What a robot is made of in Peek-a-boo, and what happens when you break it: cameras, a computer, a battery, arms and legs.
// Every model keeps them somewhere else (the places come with the models, see boo-crew.js). Needs boo.js, boo-bots.js and boo-think.js.
'use strict';
// hp: the body as a whole. arm, leg: how much one takes before it comes off. plate: how much of a hit gets through its armour. wide: how thick it is
const KINDS = {
  guard: { n: 'Guard', look: 'guard', hp: 100, arm: 44, leg: 50, sp: 1 }, medic: { n: 'Medic', look: 'guard', hp: 90, arm: 44, leg: 50, sp: 1.08 }, captain: { n: 'Captain', look: 'guard', hp: 130, arm: 60, leg: 60, sp: 1 }, shield: { n: 'Shield bearer', look: 'guard', hp: 110, arm: 50, leg: 50, sp: .8 },
  hunter: { n: 'Hunter', look: 'hunter', hp: 85, arm: 28, leg: 40, sp: 1.2, boom: 1 }, marksman: { n: 'Marksman', look: 'marksman', hp: 80, arm: 28, leg: 38, sp: .95 }, heavy: { n: 'Heavy', look: 'heavy', hp: 300, arm: 120, leg: 150, sp: .6, plate: .32, wide: 1.9 },
};
const kindOf = m => KINDS[m.kind] || KINDS.guard, isOut = (m, k) => !!(m.gone && m.gone[k]), hasArm = m => !(m.lost?.armL && m.lost?.armR), oneArm = m => !!(m.lost?.armL || m.lost?.armR), WEAK = { cpu: 3, amm: 2.5, bat: 2, cam: 1, back: 1 };
// where its weak spots are right now
function spotsAt(m) {
  if (m.kind == 'turret') { if (CREW.on && CREW.spots.turret) { const B = CREW.bones(m); return CREW.spots.turret.filter(s => !isOut(m, s.k)).map(s => ({ k: s.k, r: s.r, at: CREW.at(B, s.b, s.p) })); } const at = (f, s, y) => V.add(V.add([m.x, y, m.z], [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)], f), m.gr, s), h = m.home1, b = [m.x + Math.sin(h) * .61, .12, m.z + Math.cos(h) * .61]; return [{ k: 'cam', r: .09, at: at(.12, 0, 1.19) }, { k: 'cpu', r: .13, at: at(-.38, 0, 1.0) }, { k: 'bat', r: .2, at: b }].filter(s => !isOut(m, s.k)); }
  const S = CREW.on && CREW.spots[m.look1]; if (S) { const B = CREW.bones(m); return S.filter(s => !isOut(m, s.k) && !(s.k == 'amm' && m.lost?.box)).map(s => ({ k: s.k, r: s.r, at: CREW.at(B, s.b, s.p) })); }
  const p = m.p, f = [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)], a = V.mid(p[CHEST], p[PELV], .25); return [{ k: 'cam', r: .055, at: V.add(p[HEAD], f, .1) }, { k: 'back', r: .045, at: V.add(p[CHEST], f, .1) }, { k: 'cpu', r: .085, at: a }, { k: 'bat', r: .08, at: V.add(V.mid(p[CHEST], p[PELV], .75), f, -.08) }, { k: 'amm', r: .13, at: V.add(p[CHEST], f, -.16) }].filter(s => !isOut(m, s.k) && !(s.k == 'back' && (m.kind == 'hunter' || m.kind == 'marksman')) && !(s.k == 'amm' && m.kind != 'heavy'));
}
// a round goes on through the shell: of all it meets, the part that matters most
function weakHit(m, o, d, far) { let b = null; for (const s of spotsAt(m)) { const v = V.sub(s.at, o), k = G.dot(v, d); if (k > 0 && k < far + .4 && G.dot(v, v) - k * k < s.r * s.r && (!b || WEAK[s.k] > WEAK[b.k])) b = { k: s.k, t: k, at: s.at }; } return b; }
const limbOf = q => { const i = q[1]; return i == ELL || i == HAL ? 'armL' : i == ELR || i == HAR ? 'armR' : i == KNL || i == FTL ? 'legL' : i == KNR || i == FTR ? 'legR' : null; };
// ---- a hit ----
function harm(m, part, d, at, dmg = 1, who = null, weak = null) {
  if (m.kind == 'mech') return MECH.hit(m, d, at, dmg, who, weak, arguments.length < 6);
  if (CHEAT.tame && !who && !m.dead && !(m.turned > 0) && arguments.length > 5) return CHEATS.tame(m);
  const K1 = kindOf(m), k = part[3], base = 34 * dmg, dent = K1.plate && !weak; spark(...at, dent ? 8 : 14, [3, 2.6, 2], 4); puff(...at, { v: .3, s: .05, c: [.1, .1, .11], a: .5, m: .9, up: .4 }); snd('ting', ...at, .9, dent ? rnd(.45, .6) : rnd(.7, 1)); snd('clang', ...at, dent ? .55 : .3, dent ? 1 : 1.6);
  if (m.dead) { for (const i of [part[0], part[1]]) for (let j = 0; j < 3; j++) m.p[i].o[j] -= d[j] * .06; m.rest = 0; return; }
  m.flinch = K1.plate ? .3 : 1; (m.hits ||= []).push(weak || k); if (who) harmBy(m, who); else { m.wary = 9; m.see = Math.max(m.see, .8); wasHit(m, k); }
  if (weak) return broke(m, weak, part, d, at); const l = limbOf(part), w = K1.plate || 1;
  if (l && !K1.still) { m.limb ||= {}; m.limb[l] = (m.limb[l] ?? K1[k]) - base; m.hp -= base * .12 * w; if (m.limb[l] <= 0 && !m.lost?.[l]) loseLimb(m, l, d); } else m.hp -= base * (k == 'head' ? 1.35 : 1.1) * w;
  if (m.hp <= 0) downBot(m, part, d);
}
function broke(m, k, part, d, at) {
  (m.gone ||= {})[k] = 1; spark(...at, 26, k == 'cam' || k == 'back' ? [2, 4, 5] : [5, 4, 2], 6); snd(k == 'cam' || k == 'back' ? 'glass' : 'arc', ...at, .9, k == 'bat' ? .7 : 1.4);
  if (k == 'cpu') return downBot(m, part, d); if (k == 'amm') { (m.lost ||= {}).box = 1; downBot(m, part, d); return boomAt(at, 4.2, 1.1, m); }
  if (k == 'bat') { m.bat = rnd(2.6, 3.8); snd('servo', ...at, .8, .5); return; }
  if (k == 'cam') m.eyes = 0; const spare = spotsAt(m).some(s => s.k == 'cam' || s.k == 'back'); m.look = null; m.see = 0; m.hot = false; if (spare) m.blind = Math.max(m.blind || 0, k == 'cam' ? 1.1 : 0); else { m.sightless = 1; m.blind = 1e9; m.heard ||= [P.x + rnd(-1, 1), P.z + rnd(-1, 1)]; }
}
function downBot(m, part = PARTS[1], d = [0, -1, 0], force = .07) { if (m.dead) return; if (m.kind == 'mech') return MECH.wreck(m); m.hp = 0; m.bat = 0; if (m.kind == 'turret') return turretDown(m); if (m.kind == 'captain') captainDown(); const had = m.go; if (m.crawl) m.p.forEach(q => { q[1] = Math.max(q[1], .06); }); fallDown(m, part, d, force); if (had) m.go = had; snd('poweroff', m.x, 1.2, m.z, 1); marked = 1.2; noted('kill', m); }
// ---- limbs ----
function dropGun(m, d) { if (m.go || !m.gun) return; m.go = { x: m.gun[0], y: m.gun[1], z: m.gun[2], v: [d[0] * 1.2 + rnd(-.6, .6), 1, d[2] * 1.2 + rnd(-.6, .6)], w: [rnd(-5, 5), rnd(-5, 5), rnd(-5, 5)], q: QT.basis(m.gr, G.crs(m.gr, m.gd)) }; }
function loseLimb(m, l, d) {
  const p = m.p, [a, b, c] = { armL: [SHL, ELL, HAL], armR: [SHR, ELR, HAR], legL: [HIL, KNL, FTL], legR: [HIR, KNR, FTR] }[l], at = p[b].slice(); if (CREW.on && CREW.J[m.look1]) (m.loose ||= []).push({ k: l, b0: CREW.bones(m).slice(), c: at, p: at.slice(), q: QT.yaw(0), v: [d[0] * 1.8 + rnd(-.7, .7), rnd(1, 2.2), d[2] * 1.8 + rnd(-.7, .7)], w: [rnd(-7, 7), rnd(-7, 7), rnd(-7, 7)], r: l[0] == 'a' ? .05 : .07 });
  (m.lost ||= {})[l] = 1; spark(...p[a], 34, [4, 3.4, 2], 6); snd('clang', ...p[a], 1, .8); snd('arc', ...p[a], .7, 1.3); for (let i = 0; i < 5; i++) bit(...p[a], [rnd(.006, .018), .005, rnd(.006, .018)], [.3, .31, .32], 14, [d[0] * 2 + rnd(-1.5, 1.5), rnd(0, 2), d[2] * 2 + rnd(-1.5, 1.5)], 9); m.scare = 1;
  if (l[0] == 'l') { if (!m.crawl) { m.crawl = 1; m.h = .7; m.leanT = m.lowT = 0; m.lean = 0; m.path = []; m.fell = .5; snd('slam', m.x, .1, m.z, .9); } } else if (!hasArm(m)) { dropGun(m, d); m.path = []; if (kindOf(m).boom && !m.crawl) { m.rush = 9; snd('alert', ...p[CHEST], 1, 1.8); } }
}
// ---- a blast ----
function boomAt(p, r = 3.6, k = 1, from = null) {
  snd('boom', ...p, 1.6, .8); snd('slam', ...p, 1.2, .6); glows.push([...p, 16, 40, 24, 9, .28, .28]); for (let i = 0; i < 3; i++) spark(p[0], p[1], p[2], 40, [6, 4, 1.6], 9); for (let i = 0; i < 16; i++) puff(p[0] + rnd(-.3, .3), p[1] + rnd(-.2, .3), p[2] + rnd(-.3, .3), { v: rnd(.6, 2.2), s: rnd(.12, .3), c: i < 6 ? [5, 2.6, .8] : [.08, .08, .085], a: i < 6 ? .8 : .55, m: i < 6 ? .22 : rnd(1, 2), k: i < 6 ? 1 : 0, up: .5 }); shake = 1;
  for (const g of panes) if (g.hp > 0) { const c = [(g.b[0] + g.b[3]) / 2, (g.b[1] + g.b[4]) / 2, (g.b[2] + g.b[5]) / 2], v = V.sub(c, p), l = V.len(v); if (l < r * 1.3) shatter(g, c, G.nrm(v)); }
  for (const m of B) if (m != from && !m.dead) { const c = m.p[CHEST], v = V.sub(c, p), l = V.len(v); if (l < r && seesTo(p, c)) harm(m, PARTS[1], G.nrm(v), c, 2.6 * k * (1 - l / r)); }
  if (!P.dead) { const e = [P.x, P.y + P.eye * .7, P.z], v = V.sub(e, p), l = V.len(v); if (l < r && seesTo(p, e)) { K.play('ringing', { v: .5, room: 0 }); P.shot = null; hurt(2.6 * k * (1 - l / r) ** .8, G.nrm(v), P.body ? 'chest' : null); } } noise([p[0], p[2]], 30);
}
// ---- as time goes on ----
function partsStep(m, dt) {
  for (const l of m.loose || []) if (!l.sl) { l.v[1] -= 11 * dt; for (const a of [0, 2]) { const q = l.p.slice(); q[a] += l.v[a] * dt; if (W.hit(q[0], q[1] - .02, q[2], l.r, .04)) l.v[a] *= -.35; else l.p[a] = q[a]; } l.p[1] += l.v[1] * dt; const f = W.floor(l.p[0], l.p[1] + .2, l.p[2], 4) + l.r, w = V.len(l.w); if (w > .05) l.q = QT.norm(QT.mul(QT.ax(l.w[0] / w, l.w[1] / w, l.w[2] / w, w * dt), l.q)); if (l.p[1] < f) { l.p[1] = f; if (l.v[1] < -1) snd('clang', ...l.p, .45, 1.3); l.v[1] *= -.28; l.v[0] *= .55; l.v[2] *= .55; l.w = l.w.map(v => v * .5); if (Math.abs(l.v[1]) < .5) { l.sl = 1; layFlat(l); } } if (Math.random() < dt * 5) spark(...l.p, 2, [2, 3, 4], 2); }
  if (m.dead) return; m.fell = Math.max(0, (m.fell || 0) - dt); if (m.gone?.bat) { if (Math.random() < dt * 9) { const q = m.p[CHEST]; spark(q[0], q[1] - .1, q[2], 6, [2.4, 3.4, 5], 3.5); if (Math.random() < .4) snd('arc', ...q, .4, rnd(1, 1.6)); m.flinch = Math.max(m.flinch, .4); } if ((m.bat -= dt) <= 0) downBot(m, PARTS[1], [0, -1, 0], .01); }
  else if (oneArm(m) && Math.random() < dt * 1.6) { const q = m.p[m.lost.armR ? SHR : SHL]; spark(...q, 3, [3, 3, 4], 2.4); }
}
// a limb that came to rest lies down, whichever way it fell
function layFlat(l) { const a = V.sub(CREW.at(l.b0, CREW.LIMB[l.k][0], [0, 0, 0]), CREW.at(l.b0, CREW.LIMB[l.k][0], [0, 1, 0])), n = QT.rot(l.q, G.nrm(a)), f = G.nrm([n[0], 0, n[2] + 1e-4]), x = G.crs(n, f), s = V.len(x); if (s > .01) l.q = QT.norm(QT.mul(QT.ax(x[0] / s, x[1] / s, x[2] / s, Math.asin(clamp(s, 0, 1)) + (G.dot(n, f) < 0 ? Math.PI / 2 : 0)), l.q)); }
// both arms gone, and it is that kind: it runs at you and goes off. Shoot it before it gets there
function rushes(m, dt) {
  const dx = P.x - m.x, dz = P.z - m.z, d = Math.hypot(dx, dz) || 1; m.rush -= dt; m.mood = 'angry'; m.beep = (m.beep || 0) - dt; if (m.beep < 0) { m.beep = clamp(d * .07, .07, .5); snd('alert', ...m.p[CHEST], .8, 2.1); m.flash9 = .05; }
  if (d < 1.5 && Math.abs(P.y - m.y) < 1.5 || m.rush < 0) { const p = m.p[CHEST].slice(); downBot(m, PARTS[1], [0, 1, 0], .05); boomAt(p, 3.8, 1, m); return; } if ((m.seek = (m.seek || 0) - dt) < 0) { m.seek = .4; m.path = way(m.x, m.z, P.x, P.z); }
}
// no camera left: it stands, listens, and fires at what it hears
function gropes(m, dt) {
  if (m.heard) { const l = Math.hypot(m.heard[0] - m.x, m.heard[1] - m.z) || 1; m.hearAt = [m.heard[0] + rnd(-.4, .4), 1.2, m.heard[1] + rnd(-.4, .4)]; m.hearT = rnd(1.1, 2.2); m.heard = null; } m.hearT = (m.hearT || 0) - dt; m.mood = 'wary'; m.upT = .85;
  if (m.hearT > 0) { const x = m.hearAt[0] - m.x, z = m.hearAt[2] - m.z, l = Math.hypot(x, z) || 1; m.pitch = 0; shoot(m, m.hearAt, l, (-Math.sin(m.yaw) * x - Math.cos(m.yaw) * z) / l, .1); } else { m.want += Math.sin(T * .9 + m.id * 2) * dt * 1.3; m.upT = .6; }
}
