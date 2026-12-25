// What you see of yourself in Peek-a-boo: your hands and sleeves, and all of you when the drone looks back. boo-body.js works out the shapes.
'use strict';
const SHAPE1 = new Map(), fresh2 = [], asked = new Set(); let maker = null; K.worker('boo-body.js').then(w => { w.onmessage = e => fresh2.push(e.data); maker = w; for (const k of asked) w.postMessage(k); });
// a shape by its name. One nobody has asked for before is made beside the game and is there a moment later
const shapeId = k => { const id = SHAPE1.get(k); if (id == null && !asked.has(k)) { asked.add(k); maker?.postMessage(k); } return id; };
// one new shape a picture, so none of them is felt
function newShapes() { const s = fresh2.shift(); if (s) SHAPE1.set(s.k, G.mould(s.o)); }
// a hand that isn't there yet is replaced by the one most like it
const handKey = (m, c, point, thumb) => ['h', m, point == null ? clamp(Math.round(c * 8), 2, 8) : 8, point == null ? '' : Math.round(clamp(point, 0, 1) * 2), thumb].join();
function handId(m, c, point, thumb) { const k = SHAPE1.get(handKey(m, c, point, thumb)); if (k != null) return k; const n = Math.round(c * 8); let b = null, e = 99; for (const [s, id] of SHAPE1) { const q = s.split(','); if (q[0] != 'h' || +q[1] != m) continue; const d = Math.abs(q[2] - n) + (q[4] == thumb ? 0 : 5); if (d < e) { e = d; b = id; } } return b; }
function hand(o, q, m, c, point, thumb) { if (SUIT.on) { SUIT.hand(o, q, m, c, point, thumb, lookNow()); return V.add(o, QT.rot(q, [0, -.002, .052])); } const id = handId(m, c, point, thumb); if (id != null) G.cast(id, o[0], o[1], o[2], q, [1, 1, 1], 40); return V.add(o, QT.rot(q, [0, -.002, .052])); }
// the game's brush for things around the point o, turned by q
function brush1(o, q, z = 1, far = '') { const at = p => V.add(o, QT.rot(q, p.map(v => v * z))), tq = t => t ? QT.mul(q, t) : q; return { R(p, h, c, s = 29, r = .003, t) { G.round(...at(p), h[0] * z, h[1] * z, h[2] * z, tq(t), c, s, r * z); }, B(p, h, c, s = 29, t) { G.box(...at(p), h[0] * z, h[1] * z, h[2] * z, tq(t), c, s); }, C(p, r, l, c, s = 42, t = 0, top = 1) { G.cyl(...at(p), r * z, l * z, r * z, tq(t), c, s, top); }, A(p, h, c, s = 42, r = .003, t) { r < .0035 ? G.box(...at(p), h[0] * z, h[1] * z, h[2] * z, tq(t), c, s) : G.round(...at(p), h[0] * z, h[1] * z, h[2] * z, tq(t), c, s, r * z); }, F(n, p = here, t, e = 1) { const f = forged(n); G.cast(f.id, ...at(p), tq(t), [1, 1, 1], f.s, e * z); }, S(n, p, t, s = 41, e = 1) { this.cast('b,' + n + ',1', p, t, s, e); }, cast(k, p, t, s, e = 1, tall = 1, tint = 1) { const id = far ? shapeId(k + far) : k[0] == 'h' ? handBy(k) : shapeId(k); if (id != null) G.cast(id, ...at(p), tq(t), tint.length ? tint : [tint, tint, tint], s, e * z, tall); } }; }
const handBy = k => { const [, m, c, p, th] = k.split(','); return SHAPE1.get(k) ?? handId(+m, c / 8, p === '' ? null : p / 2, th); };
// what you have on: your kit in a run, what you ticked in the test room
let look1 = null, lookK = ''; const wornNow = () => RUN ? Object.values(kit().eq).filter(Boolean).map(i => i.k) : wearing, lookNow = () => { const k = wornNow().join() + '|' + (HOMEPARTS()).join(); if (k != lookK) { lookK = k; look1 = lookOf(wornNow(), HOMEPARTS()); orderLook(look1); } return look1; }, HOMEPARTS = () => { try { return RUN ? kit().owned || extraParts : extraParts; } catch { return extraParts; } }, extraParts = [];
// everything a look needs is made at once, so you are whole when the drone turns round
function orderLook(l) { if (SUIT.on) return; const no = () => {}, T = { R: no, B: no, C: no, A: no, F: n => forged(n), S(n) { shapeId('b,' + n + ',1'); }, cast(k) { shapeId(k + '~'); } }; shapeId('b,farm,' + l.c); shapeId('b,uarm,' + l.c); drawMan(() => T, standing([0, 0, 0], 0), l); for (const e of [-1, 1]) shapeId('h,' + e + ',4,,l~'); }
// a sleeve from the wrist a to the elbow b, or ('arm') from the elbow to the shoulder
function sleeve(a, b, k = 'a') { const s = right(P?.by ?? camY), m = k == 'b' ? -1 : 1, d = V.sub(b, a), l = V.len(d) || .01; let side = s.map(v => v * m); const u = d.map(v => v / l), n = u[0] * side[0] + u[1] * side[1] + u[2] * side[2]; side = V.add(side, u, -n); bone3((o, q) => brush1(o, q), b, a, V.len(side) > .05 ? side : [0, 1, 0], k == 'arm' ? STAND.up : STAND.low, (n => shapeId(n + lookNow().c) == null ? n + 0 : n + lookNow().c)(k == 'arm' ? 'b,uarm,' : 'b,farm,')); }
// ---- an arm: the shoulder belongs to your body, the elbow bends by itself, down and a little out. `m` 1 is the right one ----
const FORE = .27, UPPER = .29;
function limb2(w, cam, m) {
  const y = P.by ?? camY, r = right(y), f = [-Math.sin(y), 0, -Math.cos(y)], long = P.gun != 'pistol' ? 1 : 0; let s = V.add(V.add(V.add(cam, r, m * (.19 - (m < 0 ? .03 : 0) * long)), [0, -.235, 0]), f, m < 0 ? -.02 + .06 * long : -.07); let d = V.sub(w, s), l = V.len(d); const most = FORE + UPPER - .012;
  if (l > most) { s = V.add(s, d, (l - most) / l); d = V.sub(w, s); l = V.len(d); }   // reaching far, the shoulder goes along
  const u = d.map(c => c / l), a = (l * l + UPPER * UPPER - FORE * FORE) / (2 * l), h = Math.sqrt(Math.max(.0004, UPPER * UPPER - a * a)), p = [r[0] * m * .62 - f[0] * .12, -1, r[2] * m * .62 - f[2] * .12], n = G.nrm(V.add(p, u, -G.dot(p, u))), e = V.add(V.add(s, u, a), n, h);
  if (SUIT.on) SUIT.arm(s, e, w, V.add(r.map(v => v * m), [0, .25, 0]), m, lookNow()); else { sleeve(w, e, m > 0 ? 'a' : 'b'); sleeve(e, s, 'arm'); } return e;
}
// all of you, on the same bones the robots use: this is what the drone sees when it looks back
function drawYou(m) {
  const p = m.p, R = V.sub(p[SHR], p[SHL]), sd = G.nrm(R), q = QT.basis(R, V.sub(V.mid(p[SHL], p[SHR]), p[PELV])), hq = QT.basis(R, V.add([0, 1, 0], V.sub(p[HEAD], p[CHEST]), .5)), f = [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)], r = [Math.cos(m.yaw), 0, -Math.sin(m.yaw)], c = V.add(V.add(p[CHEST], f, .37), [0, -.14 + (m.low || 0) * .02, 0]), tilt = QT.mul(QT.yaw(m.yaw), QT.ax(1, 0, 0, .5));
  // the box you fly it with, between your hands
  const on = (a, h, col, s, t = .006) => { const v = QT.rot(tilt, a); G.round(c[0] + v[0], c[1] + v[1], c[2] + v[2], ...h, tilt, col, s, t); }; on([0, 0, 0], [.105, .013, .062], [.045, .047, .052], 29, .012); on([0, .0135, -.006], [.066, .0016, .044], [.25, 1.1, 1.2], 29.6, .002); for (const e of [-1, 1]) { on([e * .086, .018, .012], [.009, .008, .009], [.09, .09, .1], 42, .008); on([e * .07, .016, -.066], [.003, .003, .03], [.05, .05, .055], 42, .003); } G.light(c[0] + f[0] * -.1, c[1] + .16, c[2] + f[2] * -.1, .7, .1, .42, .46);
  const S = { head: [V.add(p[HEAD], QT.rot(hq, [0, .03, .006])), hq], chest: [V.add(p[CHEST], QT.rot(q, [0, -.02, 0])), q], hips: [V.add(p[PELV], QT.rot(q, [0, .005, 0])), q], side: sd, arm: {}, leg: {} };
  for (const [e, s] of [[-1, SHL], [1, SHR]]) S.arm[e] = { s: V.add(p[s], sd, -e * .012), w: V.add(V.add(V.add(c, r, e * .118), [0, -.012, 0]), f, -.012), q: QT.mul(tilt, QT.ax(0, 0, 1, e * -.35)), hint: V.add(sd.map(v => v * e * .6), [0, -1, 0]), c: 4, th: 'l' }; for (const [e, h, k, t] of [[-1, HIL, KNL, FTL], [1, HIR, KNR, FTR]]) S.leg[e] = { hip: p[h], knee: p[k], foot: p[t], q: QT.yaw(m.yaw - e * .15) };
  if (SUIT.on) SUIT.man((o, q) => brush1(o, q), S, lookNow()); else drawMan((o, q) => brush1(o, q, 1, '~'), S, lookNow());
}
