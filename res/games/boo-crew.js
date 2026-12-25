// The robots' bodies, a part of its own (dlc/boo_bots): five models in one paint. Every limb hangs on the same skeleton of fifteen points that walks,
// leans and falls in boo-bots.js. Without the part nothing here draws, and the older shells are used. Whose work the models are stands in dlc/boo_bots/CREDITS.txt.
'use strict';
const CREW = (() => {
  const M = {}, T = {}, C1 = { on: false, J: {}, spots: {} }, NJ = 24, dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], nrm = v => { const l = Math.hypot(...v) || 1; return [v[0] / l, v[1] / l, v[2] / l]; }, sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], mid = (a, b) => [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2], crs = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  // y along the bone, x as near to `side` as it can be
  const axes = (side, up) => { const y = nrm(up); let d = dot(side, y), x = side.map((c, i) => c - y[i] * d); if (Math.hypot(...x) < .02) { x = Math.abs(y[1]) < .9 ? [0, 1, 0] : [1, 0, 0]; d = dot(x, y); x = x.map((c, i) => c - y[i] * d); } x = nrm(x); return [x, y, crs(x, y)]; };
  const joint = (B, n, o0, A0, o1, A1, s = 1) => { for (let r = 0; r < 3; r++) { let t = o1[r]; for (let c = 0; c < 3; c++) { const v = A1[0][r] * A0[0][c] + A1[1][r] * s * A0[1][c] + A1[2][r] * A0[2][c]; B[n * 12 + r * 4 + c] = v; t -= v * o0[c]; } B[n * 12 + r * 4 + 3] = t; } };
  C1.at = (B, n, p) => { const i = n * 12; return [0, 4, 8].map(r => B[i + r] * p[0] + B[i + r + 1] * p[1] + B[i + r + 2] * p[2] + B[i + r + 3]); };
  // which joints belong to which limb, and what each point of the skeleton is in the model
  C1.LIMB = { armL: [3, 4, 5], armR: [9, 10, 11], legL: [6, 7, 8], legR: [12, 13, 14], head: [2], box: [16] };
  const restOf = j => { const p = []; p[HEAD] = j.head; p[CHEST] = j.chest; p[PELV] = j.hips; p[SHL] = j.sh; p[SHR] = j.shR; p[ELL] = j.el; p[ELR] = j.elR; p[HAL] = j.hd; p[HAR] = j.hdR; p[HIL] = j.hip; p[HIR] = j.hipR; p[KNL] = j.kn; p[KNR] = j.knR; p[FTL] = j.an; p[FTR] = j.anR; return p; };
  // all joints of a robot from its fifteen points. The same rules make the frame at rest and now, so what was straight stays straight
  const frames = (p, foot, palm) => { const side = sub(p[SHL], p[SHR]), up = sub(mid(p[SHL], p[SHR]), p[PELV]), hs = sub(p[HIL], p[HIR]), f = [], A = axes(side, up); f[0] = [p[PELV], axes(hs, sub(p[CHEST], p[PELV]))]; f[1] = [p[CHEST], A]; f[2] = [p[HEAD], foot ? foot : axes(side, sub(p[HEAD], p[CHEST]))];   // a living one keeps its head up
    f[16] = f[1];
    for (const [o, e, s, el, ha, hi, kn, ft] of [[0, 1, SHL, ELL, HAL, HIL, KNL, FTL], [6, -1, SHR, ELR, HAR, HIR, KNR, FTR]]) { const out = A[0].map(v => v * e), tw = palm?.[e] || out; f[3 + o] = [p[s], axes(A[0], sub(p[s], p[el]))]; f[4 + o] = f[5 + o] = [p[el], axes(palm ? tw.map(v => v * e) : A[0], sub(p[el], p[ha]))]; f[6 + o] = [p[hi], axes(hs, sub(p[hi], p[kn]))]; f[7 + o] = [p[kn], axes(hs, sub(p[kn], p[ft]))]; f[8 + o] = [p[ft], foot || f[7 + o][1]]; } return f; };
  const len = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]), I3 = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];
  // the build of a model, for pose(): how long its bones are and where they start
  C1.build = k => { const j = C1.J[k]; if (!j) return null; const d = (a, b) => sub(a, b), side2 = (a, b) => [-(a[0] - b[0]), a[1] - b[1], a[2] - b[2]]; return { ph: j.hips[1] - .035, hz: j.hips[2], chest: side2(j.chest, j.hips), head: side2(j.head, j.chest), sh: [side2(j.sh, j.chest), side2(j.shR, j.chest)], hip: [side2(j.hip, j.hips), side2(j.hipR, j.hips)], arm: [[len(j.sh, j.el), len(j.el, j.hd)], [len(j.shR, j.elR), len(j.elR, j.hdR)]], leg: [[len(j.hip, j.kn), len(j.kn, j.an)], [len(j.hipR, j.knR), len(j.knR, j.anR)]], an: j.an[1], ft: Math.abs(j.an[0] - j.hips[0]), eye: j.head[1] }; };
  C1.bones = m => {
    const k = m.look1, r = C1.J[k], B = m.jb ||= new Float32Array(NJ * 12), R = r.rest ||= frames(restOf(r), I3, null), p = m.p, yaw = [[-Math.cos(m.yaw), 0, Math.sin(m.yaw)], [0, 1, 0], [-Math.sin(m.yaw), 0, -Math.cos(m.yaw)]], side = nrm(sub(p[SHL], p[SHR])), palm = m.dead || !m.gun ? null : { 1: nrm([side[0] * .45, side[1] * .45 - .9, side[2] * .45]), [-1]: side.map(v => -v) }, F = frames(p, m.dead ? null : yaw, palm), dead = r.rest2 ||= frames(restOf(r), null, null), creeps = m.crawl && !m.dead;
    for (const i in F) { const Q = m.dead || creeps && (i == 8 || i == 14) ? dead : R; if (creeps && (i == 8 || i == 14)) F[i][1] = F[i - 1][1]; joint(B, +i, Q[i][0], Q[i][1], F[i][0], F[i][1]); } if (m.gun && !m.go && r.gun) { const d = m.gd, u = crs(m.gr, d); joint(B, 15, r.gun[0], r.gun[1], m.gun, [m.gr.map(v => -v), u, d]); }
    // what was shot off isn't there: its joints shrink to nothing
    if (m.lost) for (const l in m.lost) for (const i of C1.LIMB[l] || []) B.fill(0, i * 12, i * 12 + 12); return B;
  };
  const GLOW = { guard: [[0, 1.74, .176, .017]], hunter: [[.005, 1.862, .118, .014]], marksman: [[.017, 1.906, .19, .02]], heavy: [[.229, 1.713, .4, .034]] };
  C1.draw = (m, face, far) => {
    const k = m.look1, B = C1.bones(m), n = far > 9 && M[k + '_far'] ? k + '_far' : k; G.wear(M[n].o, B, T[k], [1, 1, 1], 1, false, 44, .07);
    if (m.eyes !== 0) for (const g of GLOW[k] || []) if (!m.lost?.head) { const a = C1.at(B, 2, g); G.round(a[0], a[1], a[2], g[3], g[3], g[3], null, face, 6.8); }
    if (C1.J[k].gun && m.gun && !m.go) { const a = V.add(m.gun, m.gd, C1.J[k].muzzle - .02); G.cyl(a[0], a[1], a[2], .05, .012, .05, QT.along(...m.gd), [.004, .004, .005], 24); }   // the bore
    // limbs that lie about: the same model with only that limb, carried by its own turn
    for (const l of m.loose || []) { const q = l.q, D = l.b ||= new Float32Array(NJ * 12), c = l.c, ax = [QT.rot(q, [1, 0, 0]), QT.rot(q, [0, 1, 0]), QT.rot(q, [0, 0, 1])]; for (const i of C1.LIMB[l.k]) for (let x = 0; x < 4; x++) { const v = [0, 4, 8].map((s, a) => l.b0[i * 12 + s + x] - (x == 3 ? c[a] : 0)); for (let s = 0; s < 3; s++) D[i * 12 + s * 4 + x] = ax[0][s] * v[0] + ax[1][s] * v[1] + ax[2][s] * v[2] + (x == 3 ? l.p[s] : 0); } G.wear(M[n].o, D, T[k], [1, 1, 1], 1, false, 44, .07); }
  };
  C1.shield = (B9) => G.wear(M.shield.o, B9, T.shield, [1, 1, 1], 1, false, 44, .07);
  C1.load = async (base = 'dlc/boo_bots/') => {
    const r = await fetch(base + 'bots.bin').catch(() => null); if (!r?.ok) return false; const b = await r.arrayBuffer(), n = new DataView(b).getUint32(0, true), h = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n)));
    await Promise.all([...new Set(h.mesh.map(m => m.t))].map(async t => { const im = await createImageBitmap(await (await fetch(base + t + '.webp')).blob(), { colorSpaceConversion: 'none' }); T[t] = G.paint(im); im.close(); }));
    for (const m of h.mesh) { let at = 4 + n + m.at; const V1 = m.v, P0 = new Uint16Array(b, at, V1 * 3); at += V1 * 6; const U = new Uint16Array(b, at, V1 * 2); at += V1 * 4; const Q = new Int8Array(b, at, V1 * 3); at += V1 * 3; const w = new Uint8Array(b, at, V1); at += V1; at += (at - 4 - n - m.at) & 1; const ix = new Uint16Array(b.slice(at, at + m.i * 2)), p = new Float32Array(V1 * 3), q = new Float32Array(V1 * 3), uv = new Float32Array(V1 * 2), bw = new Float32Array(V1 * 4); for (let i = 0; i < V1; i++) { for (let a = 0; a < 3; a++) { p[i * 3 + a] = m.lo[a] + P0[a * V1 + i] / 65535 * m.d[a]; q[i * 3 + a] = Q[a * V1 + i] / 127; } for (let a = 0; a < 2; a++) uv[i * 2 + a] = m.ul[a] + U[a * V1 + i] / 65535 * m.ud[a]; bw[i * 4] = bw[i * 4 + 1] = w[i]; } M[m.n] = { o: G.sew({ p, n: q, uv, w: bw, i: ix }), t: m.t }; }
    C1.J = h.j; C1.spots = h.spots; return C1.on = true;
  };
  return C1;
})();
