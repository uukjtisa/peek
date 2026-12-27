// The bare hands of rage: a combo of four, right, left, both crossing down, both up. Each sweep tears everybody in front of you, and leaves
// its marks burning in the air for a blink. Long claws reach further; nothing is thrown.
'use strict';
let clawT = 9, clawN = 0, tears = [], roll4 = 0;
// the way each hand goes, from the eye: x to the right, y up, z towards you. Start, the middle of the sweep, the end
const SWEEP = [
  { r: [[.62, .3, -.3], [.02, .06, -1.02], [-.66, -.26, -.34]], tilt: [[-.42, 1]], roll: .1 },
  { l: [[-.62, .3, -.3], [-.02, .06, -1.02], [.66, -.26, -.34]], tilt: [[.42, -1]], roll: -.1 },
  { r: [[.56, .5, -.32], [.1, .1, -1.08], [-.44, -.44, -.4]], l: [[-.56, .5, -.32], [-.1, .06, -1.08], [.44, -.48, -.4]], tilt: [[-.92, 1], [.92, -1]], roll: 0 },
  { r: [[.24, -.62, -.3], [.2, -.05, -1.05], [.5, .56, -.42]], l: [[-.24, -.62, -.3], [-.2, -.05, -1.05], [-.5, .56, -.42]], tilt: [[1.32, -1, -.3], [-1.32, 1, .3]], roll: 0 }], REST4 = { r: [.27, -.23, -.5], l: [-.27, -.23, -.5] };
const clawReach = () => 4.4 + 2.2 * lv('claws');
// a sweep: who it hits, hardest whoever you look at
function sweep4(o, d) {
  clawN = clawT > 1.1 ? 0 : (clawN + 1) % 4; clawT = 0; const both = clawN > 1, R = clawReach(), L = []; for (const m of M) { if (m.born > 0 || m.safe > 0 || L.length > 11) continue; const a = [m.x - o[0], m.y + m.h * .55 - o[1], m.z - o[2]], l = Math.hypot(...a) - m.r, c = G.dot(a, d) / (l + m.r || 1); if (l < R && (c > (both ? .42 : .3) || l < .9 && c > -.2) && (l < 2.6 || sees(m))) L.push([m, l * (m.reel > 0 ? .6 : 1) + (1 - c) * 3]); } L.sort((a, b) => a[1] - b[1]);
  const Y = Math.sin(clawN * 2.4) * .05; tears.push(...SWEEP[clawN].tilt.map(([t, s, o = 0]) => ({ t: 0, tilt: t + Y, s, bow: clawN == 3 ? .3 : .42, R: 1.75 + .5 * lv('claws'), q: QT.mul(QT.yaw(yaw + o), QT.ax(1, 0, 0, pitch)), look: LOOK[lookNow()], w: both ? 1.25 : 1 }))); if (tears.length > 8) tears.splice(0, tears.length - 8);
  K.play('slash', { v: both ? .75 : .55, p: both ? .72 : rnd(.86, 1) }); K.play('swing', { v: .6, p: .75 }); lust(L.length); if (!L.length) return;
  L.forEach(([m], i) => { const w = m.k.heavy || 1, q = [m.x + rnd(-.15, .15), m.y + m.h * (.55 + rnd(-.1, .15)), m.z + rnd(-.15, .15)], a = Math.atan2(m.x - o[0], -(m.z - o[2])), side = clawN == 0 ? -1 : clawN == 1 ? 1 : 0; harm(m, ((i ? 95 : 130) + 25 * lv('claws')) * (both ? 1.35 : 1), ...q, 'fist'); m.vx += (d[0] * 13 + Math.cos(a) * side * 7) / w; m.vz += (d[2] * 13 + Math.sin(a) * side * 7) / w; m.vy += (clawN == 3 ? 9 : 3.5) / w; if (!i) snd('slam', ...q, .55, 1.4); spark(...q, 7, LOOK[lookNow()]?.n || [4, 1.2, .3], 8); });
  stop = Math.max(stop, both ? .075 : .05); shake = Math.min(1, shake + (both ? .34 : .2)); fovK = Math.max(fovK, .045); if (!lv('ragevamp')) P.hp = Math.min(P.max, P.hp + 4);
}
const bend3 = (p, u) => p[0].map((a, i) => (1 - u) * (1 - u) * a + 2 * u * (1 - u) * (p[1][i] * 1.35 - (p[0][i] + p[2][i]) * .175) + u * u * p[2][i]);
function clawsStep(dt) { clawT += dt; for (let i = tears.length; i--;) if ((tears[i].t += dt) > .27) tears.splice(i, 1); }
// arms, hands and claws as they are now; `e` the eye, `q` where it looks
function clawsDraw(e, q, d) {
  const S4 = SWEEP[clawN], look = LOOK[lookNow()], arm = look?.a || [.3, .035, .018], skin = arm.map(v => v * 1.5), nail = look?.n || [4, 1.2, .3], u = clamp(clawT / .15, 0, 1), go = 1 - (1 - u) ** 2.2, back = clamp((clawT - .15) / .2, 0, 1), b = back * back * (3 - 2 * back), sw = Math.sin(bob * 1.2); roll4 += (((clawT < .2 ? S4.roll : 0)) - roll4) * Math.min(1, d * 18);
  const A = (p, h, c, s, t, kind = 'round', r = .01) => put(G, e, q, p, h, c, s, t, r, kind), V = (a, c, k) => a.map((v, i) => lerp(v, c[i], k));
  const bone = (a, c, r, col, s, k = 'round') => { const v = c.map((x, i) => x - a[i]), l = Math.hypot(...v) || .001; A(V(a, c, .5), [r, l / 2 + r * .4, r], col, s, QT.along(...v), k, r * .96); };
  for (const h of ['r', 'l']) {
    const x = h == 'r' ? 1 : -1, rest = [REST4[h][0], REST4[h][1] + Math.sin(bob * 1.2 + x) * .014 + Math.sin(T * 2.1 + x) * .006 - Math.abs(sway[1]) * .0004, REST4[h][2]], live = S4[h] && clawT < .35, p = live ? V(bend3(S4[h], go), rest, b) : rest, w = live ? bend3(S4[h], Math.min(1, go + .06)) : null, t = live && b < .5 ? Math.sin(go * Math.PI) : 0;
    // where the fingers point: along the sweep while it lasts, else up and forward
    const m = w ? w.map((v, i) => v - bend3(S4[h], go)[i]) : [0, 0, 0], ml = Math.hypot(...m) || 1, f0 = [-.12 * x, .42, -.9], f = V(f0, [m[0] / ml * .75, m[1] / ml * .75 + .12, -.85], live ? 1 - b : 0), fl = Math.hypot(...f), F = f.map(v => v / fl), sx = V([x, .12, 0], [m[1] / ml * -x * .5 + x * .5, Math.abs(m[0]) / ml * .85, 0], live ? 1 - b : 0), dt9 = sx[0] * F[0] + sx[1] * F[1] + sx[2] * F[2], s1 = sx.map((v, i) => v - F[i] * dt9), sl = Math.hypot(...s1) || 1, X = s1.map(v => v / sl), at = (a, c) => p.map((v, i) => v + X[i] * a + F[i] * c);
    const elbow = [p[0] * .4 + x * .36, Math.min(p[1] - .3, -.4) - t * .05, Math.max(p[2] + .44, .12)]; bone(elbow, at(0, -.05), .05, arm, 5.15); bone(V(elbow, p, .45), at(0, -.06), .056, arm, 5.15); bone(at(-.034, 0), at(.034, 0), .042, skin, 5.2); bone(at(0, -.045), at(0, .035), .045, skin, 5.2);
    for (let i = 0; i < 4; i++) { const s = (i - 1.5) * .031, k = 1 - Math.abs(i - 1.4) * .07, N = (a, c, y) => { const v = at(a, c); return [v[0], v[1] + y, v[2]]; }, a = N(s, .055, .012), c = N(s * 1.3, .055 + .05 * k, .026), g = N(s * 1.45, .055 + .082 * k, .008), n = N(s * 1.55, .055 + .15 * k, -.012), z = N(s * 1.5, .055 + .2 * k, -.048); bone(a, c, .0145, skin, 5.2); bone(c, g, .0125, skin, 5.2); bone(g, n, .008, nail, 5.6, 'cyl'); bone(n, z, .0045, nail, 5.6, 'cyl'); }
    { const a = at(-x * .045, -.01), c = at(-x * .078, .035), n = at(-x * .078, .09); bone(a, c, .015, skin, 5.2); bone(c, n, .007, nail, 5.6, 'cyl'); }
  }
}
// the marks: four curved cuts side by side, thick in the middle, drawn along as the hand goes and gone in a third of a second
function tearsDraw(e) {
  for (const w of tears) {
    const C = Math.cos(w.tilt), N = Math.sin(w.tilt), head = clamp(w.t / .1, 0, 1), fade = clamp(1 - (w.t - .06) / .21, 0, 1), tail = clamp((w.t - .09) / .2, 0, 1) * .8, hot = (w.look?.m || w.look?.n || [4.4, 1.1, .22]).map(v => v * (.3 + .75 * fade)), glow = w.look?.l || [2.4, .5, .12], n = 16;
    for (let j = 0; j < 4; j++) {
      const o = (j - 1.5) * .165 * w.R / 2, a0 = [.14, 0, .05, .2][j], a1 = [.88, 1, .96, .82][j]; let a = null; for (let i = 0; i <= n; i++) {
        const u = lerp(a0, a1, i / n); if (u > head || u < tail) { a = null; continue; } const f = (u - .5) * 1.75 * -w.s, h = o + w.bow * w.R * .5 * (1 - (2 * u - 1) ** 2) - w.bow * w.R * .3, x = Math.sin(f) * w.R, z = -Math.cos(f) * w.R, p = QT.rot(w.q, [x * C - h * N, x * N + h * C - .04, z]), b = [e[0] + p[0], e[1] + p[1], e[2] + p[2]];
        if (a) { const v = b.map((x, i) => x - a[i]), l = Math.hypot(...v), s = Math.sin(i / n * Math.PI) ** .8 * (.35 + .65 * fade) * (j == 0 || j == 3 ? .72 : 1) * w.w; if (s > .04) { G.cyl(a[0] + v[0] / 2, a[1] + v[1] / 2, a[2] + v[2] / 2, .0125 * s, l * .54, .0125 * s, QT.along(...v), hot, 6.95); if (i % 4 == j) G.part(b[0], b[1], b[2], .16 * s, glow[0], glow[1], glow[2], .14 * fade, 1, i); } } a = b;
      }
    }
  }
}
