// The kinds of robots in Peek-a-boo and what makes each one itself: how it shoots, where it goes, and what it does for the others.
// What all of them share (walking rounds, listening, cover, learning) is in boo-think.js. No screens here.
'use strict';
// ---- shooting ----
// true: this kind has done its own thing with the trigger. s: how far off it may be, q: straight at you
const muzzleOf = m => V.add(m.gun, m.gd, CREW.J[m.look1]?.muzzle || .5), round1 = (m, q, s, dmg, other, snd1) => { m.flash = .05; snd(snd1[0], ...m.gun, snd1[1], snd1[2]); bullet(muzzleOf(m), G.nrm([q[0] + rnd(-s, s), q[1] + rnd(-s, s), q[2] + rnd(-s, s)]), false, dmg, other ? m : null); };
const FIRE = {
  // the heavy: the barrel spins up, then a long burst, then it has to cool
  heavy(m, q, s, other) { if (!(m.spin > .42)) { m.spun = T; if (!m.spin) snd('servo', ...m.gun, .9, 1.5); m.spin = (m.spin || 0) + 1 / 60; return; } m.spun = T; m.burst = (m.burst || 0) + 1; m.belt = (m.belt ?? 16) - 1; m.cool = .082; round1(m, q, s * .75 + .01, .58, other, ['rifle', 1.15, .62]); if (m.belt <= 0) { m.belt = 16; m.cool = rnd(1.5, 2.1); m.spin = 0; puff(...muzzleOf(m), { v: .3, s: .06, c: [.5, .5, .52], a: .25, m: 1.4, up: .5 }); } },
  // the marksman: a thin red line finds you first. Get out of it
  marksman(m, q, s, other) { m.line = T; const need = 1.05 * DIFF.react * (other ? .6 : 1); if ((m.draw1 = (m.draw1 || 0) + 1 / 60) < need) { if (m.draw1 < .03) snd('charge', ...m.gun, .5, 2.2); return; } m.draw1 = 0; m.burst = (m.burst || 0) + 1; m.cool = rnd(.9, 1.3); round1(m, q, s * .2 + .002, 2.5, other, ['rifle', 1.35, .5]); },
  // behind a shield there is one hand for the gun: single shots
  shield(m, q, s, other) { m.burst = (m.burst || 0) + 1; m.cool = rnd(.45, .65); round1(m, q, s * 1.1, .8, other, ['pistol', 1, 1.05]); },
};
const lineOn = m => m.kind == 'marksman' && !m.dead && T - (m.line || -9) < .12;
// the line, from its eye to whatever is in the way
function drawLines() { for (const m of B) if (lineOn(m)) { const o = muzzleOf(m), r = W.ray(o, m.gd, 40), l = r.t, c = V.add(o, m.gd, l / 2), k = clamp((m.draw1 || 0) / 1.05, .15, 1); G.round(c[0], c[1], c[2], .0016 + .0016 * k, l / 2, .0016 + .0016 * k, QT.along(...m.gd), [4.5 * k, .12, .08], 6.9, .001); if (r.n) glowDot(V.add(o, m.gd, l - .01), k); } }
const glowDot = (p, k) => G.round(p[0], p[1], p[2], .011, .011, .011, null, [6 * k, .3, .2], 6.9);
// ---- the shield: nothing gets through it from the front, except through its little window. Below it are its feet ----
const SHIELD = { up: .6, side: .31 }, shieldUp = m => m.kind == 'shield' && !m.dead && !m.lost?.armL && !(m.off > 0) && !m.crawl;
function shieldAt(m) { const f = [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)], r = [-f[2], 0, f[0]], c = V.mid(m.p[CHEST], m.p[PELV], .42); return { c: V.add(V.add(c, f, .4), r, -.03), f, r }; }
const shieldHit = (m, o, d) => { if (!shieldUp(m)) return 99; const s = shieldAt(m), k = G.dot(d, s.f); if (k > -.15) return 99; const t = G.dot(V.sub(s.c, o), s.f) / k; if (t < 0) return 99; const p = V.sub(V.add(o, d, t), s.c); const w = Math.abs(G.dot(p, s.r)); if (p[1] > .4 && p[1] < .54 && w < .125) return 99; return Math.abs(p[1]) < SHIELD.up && w < (p[1] > .3 ? .19 : SHIELD.side) ? t : 99; };
const shieldRing = (m, at, d) => { spark(...at, 12, [4, 3.4, 2.2], 5); snd('clang', ...at, 1, 1.15); snd('ricochet', ...at, .5, 1.2); m.flinch = Math.max(m.flinch, .35); m.wary = 9; m.see = Math.max(m.see, .6); };
// ---- where it goes instead of what a guard would do. true: decided ----
function ownRole(m, f) {
  const at = f ? (LAST || m.seen)?.feet : m.heard;
  if (m.kind == 'hunter') { go(m, 'flank', 14); return true; }
  if (m.kind == 'heavy' || m.kind == 'shield') { if (!at) return false; go(m, 'push', 14); return true; }
  if (m.kind == 'marksman' && at) { const s = near(m, 14, (x, z) => { const l = Math.hypot(at[0] - x, at[1] - z); return l > 7 && l < 24 && seesTo([x, 1.7, z], [at[0], 1.3, at[1]]) ? 1 : 0; }, 70); go(m, 'hold', 12); if (s) { m.path = way(m.x, m.z, s[0], s[1]); m.arrived = 1; m.t = rnd(7, 12); } return true; }
  return false;
}
// ---- the medic: it goes to the fallen ones whose computer is whole, and gets them up again ----
const canRise = m => m.dead && m.rest > .4 && !m.gone?.cpu && !m.gone?.bat && !m.lost?.box && !(m.lost?.legL && m.lost?.legR) && !(m.box && !m.box.items.some(i => i.k == 'core')) && (m.rose || 0) < 1;
function medicStep(m, dt) {
  if (m.hot || m.turned > 0 || m.sightless || !hasArm(m) || m.crawl) { m.pat = null; return false; } if (!m.pat || !canRise(m.pat)) { m.pat = null; if ((m.look9 = (m.look9 || 0) - dt) > 0) return false; m.look9 = .7; let b = null, e = 16; for (const o of B) if (canRise(o)) { const l = Math.hypot(o.p[PELV][0] - m.x, o.p[PELV][2] - m.z); if (l < e) { e = l; b = o; } } if (!b) return false; m.pat = b; m.fix = 0; m.path = []; }
  const q = m.pat.p[PELV], l = Math.hypot(q[0] - m.x, q[2] - m.z); m.mood = m.wary > 0 ? 'wary' : 'calm'; if (l > 1.05) { m.lowT = 0; if (!m.path.length && (m.way9 = (m.way9 || 0) - dt) < 0) { m.way9 = 1; m.path = way(m.x, m.z, q[0], q[2]); if (!m.path.length) { m.pat.rose = 1; m.pat = null; } } return true; }
  m.path = []; turnTo(m, q[0], q[2]); m.lowT = 1; m.upT = 0; m.fix += dt; if (Math.random() < dt * 14) { spark(q[0], q[1] + .15, q[2], 4, [2, 5, 3], 2.6); if (Math.random() < .3) snd('arc', q[0], .3, q[2], .5, 1.5); } if (m.fix > 3.6) { rise(m.pat, m); m.pat = null; } return true;
}
function rise(o, by) { const q = o.p[PELV], a = okCell(q[0], q[2]) ? [q[0], q[2]] : free1(q[0], q[2]); Object.assign(o, { dead: 0, rose: (o.rose || 0) + 1, x: a[0], z: a[1], y: .02, vx: 0, vy: 0, vz: 0, hp: kindOf(o).hp * .55, go: null, st: 'walk', path: [], see: 0, hot: false, wary: 9, box: null, low: 1, lowT: 0, rest: 0, hits: [], look: null, off: 1.1, yaw: by.yaw + Math.PI, limb: {} }); o.want = o.yaw; o.p = []; o.k = null; pose(o); snd('charge', o.x, .8, o.z, .8, 1.2); snd('alert', o.x, 1.2, o.z, .6); if (RUN) RUN.t.kills = Math.max(0, RUN.t.kills - 1); }
// ---- the captain: what one of them learned, all of them know at once. Without it they lose the thread ----
const captain1 = () => B.find(m => m.kind == 'captain' && !m.dead && !(m.off > 0) && !(m.turned > 0));
function captainDown() { LAST = null; snd('chatter', P.x, 1.6, P.z, .6, .6); for (const b of alive()) { b.seen = b.last = b.heard = null; b.wary = Math.min(b.wary, 1.5); b.scare = 1; b.err = .13 * DIFF.err; if (!b.hot) { b.st = 'walk'; b.path = []; b.wait = rnd(1, 3); } } }
// ---- once a step, before it thinks. true: it is busy with that ----
function kindStep(m, dt) {
  if (m.kind == 'heavy') { if (m.spin && T - (m.spun || 0) > .7) m.spin = 0; m.leanT = 0; let d = 9; for (const o of doors) d = Math.min(d, Math.hypot(o.x - m.x, o.z - m.z)); m.duck = d < 1; } if (m.kind == 'marksman' && T - (m.line || 0) > .3) m.draw1 = 0;
  return m.kind == 'medic' && medicStep(m, dt);
}
// ---- the turret: bolted down. It turns, looks along its corridor, and never sleeps. Its power box is behind it ----
KINDS.turret = { n: 'Turret', look: 'turret', hp: 260, arm: 999, leg: 999, sp: 0, plate: .3, wide: 1.4, still: 1 };
function turretStep(m, dt) {
  partsOfTurret(m); if (m.off > 0) { m.off -= dt; m.mood = 'off'; m.tip = lerp(m.tip || 0, -.35, Math.min(1, dt * 3)); return; } m.blind = Math.max(0, (m.blind || 0) - dt); m.turned > 0 && (m.turned -= dt); m.cool -= dt; m.flash -= dt; m.flinch = Math.max(0, m.flinch - dt * 3);
  const o = m.p[HEAD], foe = m.turned > 0 ? otherFoe(m) : null, e = eyes(), c = [P.x, P.y + P.eye * .6, P.z], d0 = V.sub(e, o), l0 = V.len(d0), f = [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)], inside = Math.abs(turnTo1(Math.atan2(-d0[0], -d0[2]), m.home1)) < 1.25, sees = !CHEAT.ghost && !OUT.hidden && !P.dead && !m.sightless && !m.blind && !(m.turned > 0) && l0 < 26 && inside && G.dot(f, d0) / l0 > (m.wary > 0 ? .3 : .62) && (seesTo(o, e) || seesTo(o, c));
  m.see = clamp(m.see + (sees ? dt / DIFF.react * (P.lamp ? 2 : P.go > .5 ? 1.1 : .7) * 9 / (4 + l0) * (m.wary > 0 ? 2.4 : 1.1) : -dt * .4), 0, 1.2); const hot = m.see >= .8; if (hot && !m.hot) { snd('alert', ...o, 1, .8); m.cool = 1.15 * DIFF.react; tell(m, [P.x, P.z], 18); } m.hot = hot; if (hot) m.wary = 6; m.wary -= dt; m.mood = m.turned > 0 ? 'ours' : hot ? 'angry' : m.wary > 0 ? 'wary' : 'calm';
  const at = foe ? foe.at : hot && sees ? [e[0] * .4 + c[0] * .6, c[1], e[2] * .4 + c[2] * .6] : m.sightless && m.heard ? [m.heard[0], 1.1, m.heard[1]] : null; let want = m.home1 + Math.sin(T * .55 + m.id) * .95, tip = -.04; if (at) { const v = V.sub(at, o); want = Math.atan2(-v[0], -v[2]); tip = Math.atan2(v[1], Math.hypot(v[0], v[2])); } const w = m.home1 + clamp(turnTo1(want, m.home1), -1.3, 1.3), t = turnTo1(w, m.yaw), sp = at ? 1.5 : .8; m.yaw += clamp(t, -dt * sp, dt * sp); m.tip = (m.tip || 0) + clamp(tip - (m.tip || 0), -dt * 1.2, dt * 1.2); if (Math.abs(t) > .02 && (m.hum = (m.hum || 0) - dt) < 0) { m.hum = .34; snd('servo', ...o, .22, .7); }
  partsOfTurret(m); if (at && Math.abs(t) < .05 && m.cool <= 0) { m.burst = (m.burst || 0) + 1; m.cool = m.burst % 6 ? .11 : rnd(1.1, 1.6); m.gun = V.add(o, m.gd, .3); m.heard = m.sightless ? null : m.heard; round1(m, m.gd, m.sightless ? .07 : .022 * DIFF.err + .008, .42, foe ? m : null, ['rifle', 1.1, .72]); }
}
// a turret has no limbs: its fifteen points sit in its head and its foot, so everything that asks for them still works
function partsOfTurret(m) { const h = [m.x, .98, m.z], y = m.yaw, t = m.tip || 0; m.gd = [-Math.sin(y) * Math.cos(t), Math.sin(t), -Math.cos(y) * Math.cos(t)]; m.gr = [Math.cos(y), 0, -Math.sin(y)]; m.gun = V.add(h, m.gd, .55); for (let i = 0; i < 15; i++) m.p[i] = i == HEAD ? h.slice() : i == CHEST ? [m.x, .7, m.z] : [m.x, .28, m.z]; }
function turretDown(m) { m.dead = 1; m.rest = 2; m.st = []; m.hot = false; m.mood = 'off'; m.tip = -.35; partsOfTurret(m); m.gun = null; m.p.forEach(q => { q.o = q.slice(); }); spark(m.x, .9, m.z, 50, [4, 4, 5], 6); puff(m.x, 1.1, m.z, { v: .4, s: .2, m: 2.4, a: .5, c: [.1, .1, .11], up: .6 }); snd('poweroff', m.x, 1, m.z, 1.1, .7); marked = 1.2; noted('kill', m); }
// ---- who is on this floor ----
// n robots for a place. Guards are most of them; the rest depends on the place and on how hard it is
const MIX = { yard: ['marksman', 'hunter', 'heavy', 'shield', 'medic', 'marksman', 'hunter'], office: ['hunter', 'marksman', 'medic', 'shield'], raid: ['shield', 'heavy', 'medic', 'marksman'], factory: ['heavy', 'medic', 'hunter', 'heavy'], subway: ['marksman', 'hunter', 'shield', 'medic'], hotel: ['hunter', 'shield', 'medic', 'hunter'], ship: ['heavy', 'shield', 'hunter', 'medic'], hospital: ['medic', 'hunter', 'medic', 'shield'], arctic: ['marksman', 'heavy', 'hunter', 'medic'] };
function crewFor(place, n, r = Math.random, o = {}) { const L = [], M1 = MIX[place] || MIX.office, special = Math.max(n > 2 ? 1 : 0, Math.round(n * (o.share ?? .45))); if (o.captain ?? (n > 4 && r() < .4)) L.push('captain'); const bag = M1.slice(); while (L.length < special && bag.length) L.push(bag.splice(r() * bag.length | 0, 1)[0]); while (L.length < n) L.push('guard'); return L; }
// a corridor long enough to watch, and the wall at its end to stand against
function turretSpot() { let b = null, e = 5.5; for (let n = 0; n < 160; n++) { const i = Math.random() * F.nav.length | 0; if (F.nav[i] == NONE) continue; const [x, z] = spot(i), m = roomAt(x, z), s = F.rooms[F.start]; if (!m || m == s || Math.hypot(x - P.x, z - P.z) < 9) continue; for (let a = 0; a < 4; a++) { const y = a * Math.PI / 2, d = [-Math.sin(y), 0, -Math.cos(y)], back = W.ray([x, .5, z], [-d[0], 0, -d[2]], 3).t, l = W.ray([x, 1, z], d, 26).t, side = Math.min(W.ray([x, .5, z], [d[2], 0, -d[0]], 2).t, W.ray([x, .5, z], [-d[2], 0, d[0]], 2).t); if (back > 1.5 || back < .95 || side < .62 || l < e) continue; e = l; b = { x, z, yaw: y }; } } return b; }
function placeTurret(id) { const s = CREW.on && turretSpot();   // its body comes with the part
  if (!s) return null; const m = newBot(id, s.x, s.z, { kind: 'turret', yaw: s.yaw, home1: s.yaw, tip: 0 }); partsOfTurret(m); B.push(m); return m; }
