// What you see of yourself in Peek-a-boo: your hands and sleeves, and all of you when the drone looks back. boo-body.js works out the shapes.
'use strict';
const SHAPE1 = new Map(), fresh2 = []; K.worker('boo-body.js').then(w => { w.onmessage = e => fresh2.push(e.data); });
// one new shape a picture, so none of them is felt
function newShapes() { const s = fresh2.shift(); if (s) SHAPE1.set(s.k, G.mould(s.o)); }
// a hand that isn't there yet is replaced by the one most like it
const handKey = (m, c, point, thumb) => ['h', m, point == null ? clamp(Math.round(c * 8), 2, 8) : 8, point == null ? '' : Math.round(clamp(point, 0, 1) * 2), thumb].join();
function handId(m, c, point, thumb) { const k = SHAPE1.get(handKey(m, c, point, thumb)); if (k != null) return k; const n = Math.round(c * 8); let b = null, e = 99; for (const [s, id] of SHAPE1) { const q = s.split(','); if (q[0] != 'h' || +q[1] != m) continue; const d = Math.abs(q[2] - n) + (q[4] == thumb ? 0 : 5); if (d < e) { e = d; b = id; } } return b; }
function hand(o, q, m, c, point, thumb) { const id = handId(m, c, point, thumb); if (id != null) G.cast(id, o[0], o[1], o[2], q, [1, 1, 1], 40); return V.add(o, QT.rot(q, [0, -.002, .052])); }
function sleeve(a, b, k = 'a') { const id = SHAPE1.get('s,' + k); if (id == null) return; const d = V.sub(b, a); G.cast(id, a[0], a[1], a[2], QT.along(...d), [1, 1, 1], 41, 1, V.len(d)); }
const dressed = () => RUN ? { vest: !!kit().eq.vest, head: !!kit().eq.head } : { vest: wearing.some(k => /^vest/.test(k)), head: wearing.some(k => /^helm/.test(k)) };
// ---- an arm: the shoulder belongs to your body, the elbow bends by itself, down and a little out. `m` 1 is the right one ----
const FORE = .27, UPPER = .29;
function limb2(w, cam, m) {
  const y = P.by ?? camY, r = right(y), f = [-Math.sin(y), 0, -Math.cos(y)], long = P.gun != 'pistol' ? 1 : 0; let s = V.add(V.add(V.add(cam, r, m * (.19 - (m < 0 ? .03 : 0) * long)), [0, -.235, 0]), f, m < 0 ? -.02 + .06 * long : -.07); let d = V.sub(w, s), l = V.len(d); const most = FORE + UPPER - .012;
  if (l > most) { s = V.add(s, d, (l - most) / l); d = V.sub(w, s); l = V.len(d); }   // reaching far, the shoulder goes along
  const u = d.map(c => c / l), a = (l * l + UPPER * UPPER - FORE * FORE) / (2 * l), h = Math.sqrt(Math.max(.0004, UPPER * UPPER - a * a)), p = [r[0] * m * .62 - f[0] * .12, -1, r[2] * m * .62 - f[2] * .12], n = G.nrm(V.add(p, u, -G.dot(p, u))), e = V.add(V.add(s, u, a), n, h);
  sleeve(w, e, m > 0 ? 'a' : 'b'); G.round(e[0], e[1], e[2], .044, .044, .044, null, [.1, .108, .076], 24); sleeve(e, s, 'arm'); return e;
}
// all of you, on the same bones the robots use. `wears` says whether there is a vest and a helmet
function drawYou(m, wears) {
  const p = m.p, R = V.sub(p[SHR], p[SHL]), q = QT.basis(R, V.sub(V.mid(p[SHL], p[SHR]), p[PELV])), hq = QT.basis(R, V.add([0, 1, 0], V.sub(p[HEAD], p[CHEST]), .5)), put1 = (k, o, t, s = 41) => { const id = SHAPE1.get('b,' + k); if (id != null) G.cast(id, o[0], o[1], o[2], t, [1, 1, 1], s); }, joint = (o, r, c) => G.round(o[0], o[1], o[2], r, r, r, null, c, 24), OLIVE = [.1, .108, .076], KHAKI = [.085, .088, .069];
  put1('torso,' + (wears.vest ? 1 : 0), p[CHEST], q); put1('hips,0', p[PELV], q); put1('head,' + (wears.head ? 1 : 0), p[HEAD], hq, 40);
  const f = [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)], r = [Math.cos(m.yaw), 0, -Math.sin(m.yaw)], c = V.add(V.add(p[CHEST], f, .36), [0, -.13 + (m.low || 0) * .02, 0]), tilt = QT.mul(QT.yaw(m.yaw), QT.ax(1, 0, 0, .5));
  // the box you fly it with, between your hands
  const on = (a, h, col, s, t = .006) => { const v = QT.rot(tilt, a); G.round(c[0] + v[0], c[1] + v[1], c[2] + v[2], ...h, tilt, col, s, t); }; on([0, 0, 0], [.105, .013, .062], [.045, .047, .052], 24, .012); on([0, .0135, -.006], [.066, .0016, .044], [.25, 1.1, 1.2], 6.6, .002); for (const e of [-1, 1]) { on([e * .086, .018, .012], [.009, .008, .009], [.09, .09, .1], 25, .008); on([e * .07, .016, -.066], [.003, .003, .03], [.05, .05, .055], 25, .003); } G.light(c[0] + f[0] * -.1, c[1] + .16, c[2] + f[2] * -.1, .7, .1, .42, .46);
  for (const [e, s] of [[-1, SHL], [1, SHR]]) {
    const w = V.add(V.add(c, r, e * .112), [0, -.012, 0]), at = V.add(w, f, -.012), hq1 = QT.mul(tilt, QT.ax(0, 0, 1, e * -.35)), wr = hand(at, hq1, e, .5, null, 'l'), sh = p[s], d = V.sub(wr, sh), l = V.len(d), half = Math.sqrt(Math.max(.002, .285 * .285 - l * l / 4)), n = G.nrm([r[0] * e * .55 - d[0] * .1, -1, r[2] * e * .55 - d[2] * .1]), k = G.dot(n, d) / (l * l), up = G.nrm(V.add(n, d, -k)), el = V.add(V.mid(sh, wr), up, Math.min(half, .2));
    joint(sh, .064, OLIVE); sleeve(el, sh, 'arm'); joint(el, .05, OLIVE); sleeve(wr, el, e < 0 ? 'a' : 'b'); }
  for (const [h, k, t] of [[HIL, KNL, FTL], [HIR, KNR, FTR]]) { sleeve(p[k], p[h], 'thigh'); joint(p[k], .064, KHAKI); const a = V.add(p[t], [0, .1, 0]); sleeve(a, p[k], 'shin'); const kn = V.add(p[k], f, .045); G.round(kn[0], kn[1] - .01, kn[2], .05, .07, .03, QT.yaw(m.yaw), [.045, .047, .05], 24, .026); put1('boot,0', p[t], QT.yaw(m.yaw), 40); }
}
