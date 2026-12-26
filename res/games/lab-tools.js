// The operating room of the ragdoll lab: the instruments, the table, what lies inside somebody, and hearts that nobody was born with.
'use strict';
const shapeOf = (g, k, n, boxes, m, mat, o = {}) => def(g, k, n, { w: 100, h: 60, mat, whole: 1, at: boxes[0].slice(0, 2), ...o, own: (x, y) => { const b = shape(k, x, y, boxes, m, { mat, ...(o.o || {}) }); o.built?.(b, x, y); return b; } });
let strapTo;
GROUPS.surgery = ['Surgery', 'E95E'];
{
  const tool = (k, n, w, h, tick, d, o = {}) => bl('surgery', k, n, w, h, .5, 'steel', { fine: 1, d, o: { tough: 1, fine: 1, ...o.o }, tick, lie: o.lie });
  tool('scalpel', 'Scalpel', 46, 5, scalpel9, 'Draw it over the chest or the belly to open them. Then take out what you like.'); tool('thread', 'Needle and thread', 34, 5, thread9, 'Hold it to a wound, an open belly, or a lost limb beside its place.'); tool('bonesaw', 'Bone saw', 74, 14, bonesaw9, 'Move it to and fro over an arm or a leg.'); tool('tweezers', 'Tweezers', 42, 5, tweeze9, 'Pull bullets out of the wounds.');
  // the table: whoever is beside it gets strapped to it, or let go
  const free9 = b => { for (const c of B) if (c.strap == b.id) { S = S.filter(s => !(s.kind == 'strap' && s.a.b == c)); c.strap = 0; } }, onTable = b => {
    if (B.some(c => c.strap == b.id)) { free9(b); say('latch', mid(b)[0], .6, .8); return; } const [x, y] = mid(b); let e = 260, c = null; for (const o of B) if (o.parts && !o.parts[1].off) { const d = Math.hypot(o.c.x - x, o.c.y - y); if (d < e) { e = d; c = o; } } if (!c) return; strapTo(b, c); };
  strapTo = (b, c) => { const p0 = b.pts[0], z = z9(c), W9 = wildOf(c), top = p0.y - 10 * z, x0 = p0.x + 26, R9 = restOf(c); if (c.belt) { c.belt = 0; S = S.filter(s => s.with != c.id); } c.pts.forEach((p, i) => { if (!R9[i]) return; const [u, v] = R9[i]; if (W9) { const m = R9[3][0]; p.x = p0.x + 95 + (u - m * .5) * z * .9; p.y = p0.y - 8 * z + v * z * .5 + 20 * z; } else { p.x = x0 + (v + 166) * z; p.y = top - (Math.abs(u) > 15 ? 0 : 0) + (u > 0 ? -2 : 3); if (i > 3 && i < 8) p.x = x0 + (i % 2 ? 100 : 66) * z; } p.px = p.x; p.py = p.y; }); c.strap = b.id; c.bal = null; for (const p of W9 ? [c.n, c.c, c.s] : [c.h, c.n, c.c, c.s, c.a[0], c.a[1], c.q[0], c.f[0], c.f[1]]) { const L9 = b.pts.slice(0, 2).map(q => [Math.hypot(q.x - p.x, q.y - p.y), q]); for (const [l, q] of L9) stick(p, q, { kind: 'strap', l, k: .6 }); } say('latch', p0.x, .7, 1); };
  shapeOf('surgery', 'optable', 'Operating table', [[-115, -4, 115, 8], [-88, 8, -76, 52], [76, 8, 88, 52]], 60, 'steel', { pic: [240, 74, 0, -20], d: 'Put somebody beside it and use it: they are strapped on. Once more lets them go.', use: onTable });
}
// ---- what is inside ----
{
  const organ = (k, n, r, d, o = {}) => rd('surgery', k, n, r, o.m || .4, 'flesh', { d, o: { tough: 1, organ: 1, bounce: .25, ...o.o }, hide: o.hide });
  organ('heart', 'Heart', 7, 'Goes into an open chest. It starts again by itself.'); organ('rheart', 'Racing heart', 7, 'Never tired, never still.'); organ('sheart', 'Stone heart', 7, 'It hardly beats. Nothing hurts any more.', { m: 1.4 }); organ('gheart', 'Giant\u2019s heart', 9, 'Whoever gets it grows into it.'); organ('bheart', 'Ticking heart', 7, 'Ten seconds.'); organ('core', 'Power core', 7, 'A robot\u2019s heart. Fits other people too, and current can\u2019t stop it.', { m: 1 });
  organ('lungs', 'Lungs', 9, 'Without them the air runs out.'); organ('liver', 'Liver', 8, 'Without it, poison builds up slowly.'); organ('stomach', 'Stomach', 8, 'Room for more.'); organ('gut', 'Guts', 9, 'All of it.');
  rd('surgery', 'meat', 'Piece', 5, .4, 'flesh', { hide: 1, o: { tough: 1 } }); rd('surgery', 'slug', 'Bullet', 3, .3, 'steel', { hide: 1, o: { tough: 1 } });
}
