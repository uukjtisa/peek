// The detailed soldier, a part of its own (dlc/boo_kit): painted clothes, helmet, vests and gloves that bend at the joints.
// Without the part nothing here runs, and boo-man.js draws you. Whose work the models are stands in dlc/boo_kit/CREDITS.txt.
'use strict';
const SUIT = (() => {
  const M = {}, T = {}, K1 = { on: false, M, T, skin: 2 }, N3 = v => { const l = Math.hypot(...v) || 1; return v.map(c => c / l); }, X3 = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], D3 = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  let J = null, FB = null, TB = null; const I3 = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];
  // three directions for a bone: y along it, x towards `side`. m -1: the same, seen in a mirror
  const axes = (side, up, m = 1) => { const y = N3(up), d = D3(side, y), x = N3(side.map((c, i) => c - y[i] * d)), z = X3(x, y); return [x, y, z.map(c => c * m)]; }, turned = q => I3.map(a => QT.rot(q, a));
  // the joint that moves what was made around (o0, A0) to (o1, A1), stretched by s along the bone
  const joint = (B, n, o0, A0, o1, A1, s = 1) => { const S = [1, s, 1]; for (let r = 0; r < 3; r++) { let t = o1[r]; for (let c = 0; c < 3; c++) { let v = 0; for (let k = 0; k < 3; k++) v += A1[k][r] * S[k] * A0[k][c]; B[n * 12 + r * 4 + c] = v; t -= v * o0[c]; } B[n * 12 + r * 4 + 3] = t; } };
  const len = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]), sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], mir = p => [-p[0], p[1], p[2]];
  // ---- colours: 0 green, 1 black, 2 sand. [colour, how much of the picture's own colour stays] ----
  const CLOTH = [[[.125, .13, .098], .3], [[.082, .083, .091], .2], [[.5, .44, .35], .8]], GEAR = [[[.5, .5, .385], .5], [[.47, .475, .505], .2], [[1.1, .92, .7], .6]], HEADC = [[[.5, .53, .42], .4], [[.5, .505, .535], .25], [[1, .97, .9], 1]], GLOVE = [[[.6, .6, .5], .5], [[.6, .61, .64], .3], [[1.1, .95, .75], .4]], BOOT = [[[.3, .26, .2], .25], [[.2, .2, .215], .1], [[.95, .8, .6], .6]];
  const SKIN = [[[.95, .82, .74], .3], [[.76, .62, .52], .35], [[.56, .43, .335], .4], [[.38, .275, .2], .4], [[.215, .148, .105], .4], [[.115, .078, .057], .4]], SCARF = [[[.95, .9, .66], 0], [[.62, .63, .68], 0], [[2.1, 1.75, 1.25], 0]], GLOSS = { eyes: .3, face: .05, helmet: .12, pot: .14, gas: .16, boot: .035, glove: .05 }, draw = (n, B, c, flip = false, s = 44) => M[n] && G.wear(M[n].o, B, T[M[n].t], c[0], c[1], flip, s, GLOSS[n] ?? .025);
  // ---- a hand, by how far it is bent, where the trigger finger is and how the thumb lies ----
  const BENT = [[.87, 2.27, 3.5], [.9, 2.3, 3.5], [.95, 2.35, 3.5]], LONG3 = [[.041, .027, .021], [.043, .028, .022], [.041, .026, .021], [.034, .021, .018]], TH = { r: [[-.005, .028, .026], [-.034, .036, .012], [-.049, .04, -.017], [-.05, .042, -.037]], l: [[-.002, .026, .02], [-.012, .044, -.004], [-.018, .051, -.032], [-.02, .053, -.056]], u: [[-.004, .03, .016], [-.024, .041, .02], [-.05, .043, .012], [-.066, .04, -.008]], s: [[-.001, .026, .03], [-.021, .041, .029], [-.0415, .046, .008], [-.0445, .043, -.022]] }, BACK = { r: [-.9, .5, 0], l: [.2, 1, 0], u: [0, .35, 1], s: [-1, .35, .1] }, mix3 = (a, b, t) => a + (b - a) * t;
  // waiting: a hand from hand(), until its arm says where the elbow is
  const waiting = {}; K1.later = (...a) => { const m = a[2]; if (waiting[m]) K1.hand(...waiting[m]); waiting[m] = a; };
  K1.hand = (o, q, m, c, point, thumb, set = null, elbow = null) => {
    const B = new Float32Array(288), W = p => { const v = QT.rot(q, m < 0 ? mir(p) : p); return [o[0] + v[0], o[1] + v[1], o[2] + v[2]]; }, R = a => QT.rot(q, m < 0 ? mir(a) : a), put = (n, o0, A0, o1, A1, s) => joint(B, n, o0, A0, W(o1), A1.map(R), s); put(0, [0, 0, 0], I3, [0, 0, 0], I3);
    for (let f = 0; f < 4; f++) { const a = f == 0 && point != null ? [mix3(.1, .14, point), mix3(.3, .62, point), mix3(.55, 1.25, point)] : BENT[Math.min(2, f)].map(v => v * c); let p = FB[f][0]; for (let i = 0; i < 3; i++) { const u = [-Math.sin(a[i]), 0, -Math.cos(a[i])], l = LONG3[f][i], b = sub(FB[f][i + 1], FB[f][i]); put(1 + f * 3 + i, FB[f][i], axes([0, 1, 0], b), p, axes([0, 1, 0], u), l / (i < 2 ? Math.hypot(...b) : l)); p = [p[0] + u[0] * l, p[1], p[2] + u[2] * l]; } }
    const P1 = TH[thumb] || TH.l, back = BACK[thumb] || BACK.l; for (let i = 0; i < 3; i++) { const b = sub(TB[i + 1], TB[i]), u = sub(P1[i + 1], P1[i]); put(13 + i, TB[i], axes([.35, 1, .25], b), P1[i], axes(back, u), i < 2 ? Math.hypot(...u) / Math.hypot(...b) : 1); }
    // the wrist: the cuff turns towards the elbow, at most about 65 degrees
    { const o0 = [0, 0, .035], z = R([0, 0, 1]), at = W(o0); let d = z; if (elbow) { d = N3(sub(elbow, at)); const k = D3(z, d); if (k < .42) { const s = N3(d.map((v, i) => v - z[i] * k)); d = z.map((v, i) => v * .42 + s[i] * .9075); } } const v = X3(z, d), k = D3(z, d), bent = a => { const x = X3(v, a), n = D3(v, a) / (1 + k); return a.map((c, i) => c * k + x[i] + v[i] * n); }; joint(B, 16, o0, I3, at, I3.map(a => bent(R(a)))); }
    draw('glove', B, GLOVE[set?.c || 0], m < 0);
  };
  // ---- an arm on its own, for your own eyes: shoulder, elbow, wrist; side: outwards ----
  K1.arm = (s, e, w, side, m, set) => { if (waiting[m]) { K1.hand(...waiting[m], e); waiting[m] = null; } const B = new Float32Array(288), b = [1, 0, -.15], A = J; joint(B, 3, A.sh, axes(b, sub(A.sh, A.el)), s, axes(side, sub(s, e), m), len(s, e) / len(A.sh, A.el)); joint(B, 4, A.el, axes(b, sub(A.el, A.wr)), e, axes(side, sub(e, w), m), len(e, w) / len(A.el, A.wr)); B.copyWithin(12, 36, 48); B.copyWithin(0, 36, 48); B.copyWithin(60, 48, 60); draw('sleeve', B, CLOTH[set?.c || 0], m < 0); G.round(w[0], w[1], w[2], .031, .031, .031, null, CLOTH[set?.c || 0][0].map(v => v * .3), 41); };
  // ---- what you have on, from what boo-man.js would draw ----
  const pieces = set => { const h = set.head, b = set.body, L = []; if (h.includes('shell')) L.push(h.includes('rails') ? 'helmet' : 'pot'); else L.push('beanie'); L.push(h.includes('rails') && h.includes('mount') ? 'gas' : 'scarf'); if (b.length) L.push(set.camo ? 'vest_v' : 'vest_a'); return L; };
  // ---- all of you. S: a skeleton as boo-man.js uses it ----
  K1.man = (P, S, set) => {
    const B = new Float32Array(288), c = set.c || 0, L = pieces(set), hq = turned(S.head[1]), cq = turned(S.chest[1]), pq = turned(S.hips[1]), up = QT.rot(S.chest[1], [0, 0, -.15]);
    joint(B, 0, [0, .985, 0], I3, S.hips[0], pq); joint(B, 1, [0, 1.3, .004], I3, S.chest[0], cq); joint(B, 2, [0, 1.645, .012], I3, S.head[0], hq);
    for (const e of [1, -1]) {
      const o = e < 0 ? 6 : 0, Q = p => e < 0 ? mir(p) : p, a = S.arm[e], hw = V.add(a.w, QT.rot(a.q, [0, -.002, .056])), [el, w] = a.el ? [a.el, hw] : bend3(a.s, hw, STAND.up, STAND.low, a.hint), out = V.add(S.side.map(v => v * e), up), bs = [e, 0, -.15], sh = Q(J.sh), be = Q(J.el), bw = Q(J.wr);
      joint(B, 3 + o, sh, axes(bs, sub(sh, be)), a.s, axes(out, sub(a.s, el)), len(a.s, el) / len(sh, be)); joint(B, 4 + o, be, axes(bs, sub(be, bw)), el, axes(out, sub(el, w)), len(el, w) / len(be, bw)); B.copyWithin((5 + o) * 12, (4 + o) * 12, (5 + o) * 12);
      const l = S.leg[e], an = V.add(l.foot, [0, .075, 0]), h = Q(J.hip), k = Q(J.kn), f = Q(J.an); joint(B, 6 + o, h, axes([1, 0, 0], sub(h, k)), l.hip, axes(S.side, sub(l.hip, l.knee)), len(l.hip, l.knee) / len(h, k)); joint(B, 7 + o, k, axes([1, 0, 0], sub(k, f)), l.knee, axes(S.side, sub(l.knee, an)), len(l.knee, an) / len(k, f)); B.copyWithin((8 + o) * 12, (7 + o) * 12, (8 + o) * 12);
      const F = new Float32Array(288); joint(F, 0, [0, 0, 0], I3, V.add(V.add(l.foot, [0, -.062, 0]), QT.rot(l.q, [0, 0, -.05])), turned(l.q).map((v, i) => i == 0 && e < 0 ? v.map(x => -x) : v)); draw('boot', F, BOOT[c], e < 0); K1.hand(V.add(w, QT.rot(a.q, [0, .002, -.056])), a.q, e, (a.c ?? 4) / 8, a.p ?? null, a.th, set, el);
    }
    draw('shirt', B, CLOTH[c]); if (!set.body.length) draw('shirt_in', B, CLOTH[c]); draw('trousers', B, CLOTH[c]); if (L.includes('gas')) for (const n of ['face', 'neck']) draw(n, B, [[.045, .045, .05], 0]); else { draw('face', B, SKIN[set.skin ?? K1.skin] || SKIN[2]); draw('eyes', B, [[.55, .52, .48], .45]); }
    for (const n of L) { draw(n, B, n == 'gas' ? [[.2, .2, .215], 0] : n == 'scarf' ? SCARF[c] : /^vest/.test(n) ? n == 'vest_v' ? [[1, 1, .97], 1] : GEAR[c] : HEADC[c]); if (n == 'gas') draw('visor', B, [[.075, .023, .006], 1], false, 43); }
    const C = P(...S.chest, 'chest'), D = P(...S.hips, 'hips'); HIPKIT.holst(D, set.kit || 0); for (const n of set.over || []) GOODS[n](about(C, OVER[n][0], /^bag/.test(n) ? NOTURN : LY(Math.PI), OVER[n][1])); if (S.gun && set.gun) K1.gun?.(P, S, set);
  };
  K1.load = async (base = 'dlc/boo_kit/') => {
    const r = await fetch(base + 'kit.bin').catch(() => null); if (!r?.ok) return false; const b = await r.arrayBuffer(), n = new DataView(b).getUint32(0, true), h = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n))), names = [...new Set(h.mesh.map(m => m.t))];
    await Promise.all(names.map(async t => { const im = await createImageBitmap(await (await fetch(base + t + '.webp')).blob(), { colorSpaceConversion: 'none' }); T[t] = G.paint(im); im.close(); })); J = h.j; FB = h.fingers; TB = h.thumb;
    for (const m of h.mesh) { let at = 4 + n + m.at; const V1 = m.v, P0 = new Uint16Array(b, at, V1 * 3); at += V1 * 6; const U = new Uint16Array(b, at, V1 * 2); at += V1 * 4; const Q = new Int8Array(b, at, V1 * 3); at += V1 * 3; const w = new Uint8Array(b, at, V1 * 3); at += V1 * 3; const ix = new Uint16Array(b.slice(at, at + m.i * 2)), p = new Float32Array(V1 * 3), q = new Float32Array(V1 * 3), uv = new Float32Array(V1 * 2), bw = new Float32Array(V1 * 4); for (let i = 0; i < V1; i++) { for (let a = 0; a < 3; a++) { p[i * 3 + a] = m.lo[a] + P0[a * V1 + i] / 65535 * m.d[a]; q[i * 3 + a] = Q[a * V1 + i] / 127; } for (let a = 0; a < 2; a++) uv[i * 2 + a] = m.ul[a] + U[a * V1 + i] / 65535 * m.ud[a]; bw[i * 4] = w[i]; bw[i * 4 + 1] = w[V1 + i]; bw[i * 4 + 2] = w[2 * V1 + i] / 255; } M[m.n] = { o: G.sew({ p, n: q, uv, w: bw, i: ix }), t: m.t }; }
    return K1.on = true;
  };
  return K1;
})();
