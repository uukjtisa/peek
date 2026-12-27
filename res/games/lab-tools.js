// The operating room of the ragdoll lab: the instruments, the table, what lies inside somebody, and hearts that nobody was born with.
'use strict';
const shapeOf = (g, k, n, boxes, m, mat, o = {}) => def(g, k, n, { w: 100, h: 60, mat, whole: 1, at: boxes[0].slice(0, 2), ...o, own: (x, y) => { const b = shape(k, x, y, boxes, m, { mat, ...(o.o || {}) }); o.built?.(b, x, y); return b; } });
let strapTo;
GROUPS.surgery = ['Surgery', 'E95E'];
{
  const tool = (k, n, w, h, tick, d, o = {}) => bl('surgery', k, n, w, h, .5, 'steel', { fine: 1, d, o: { tough: 1, fine: 1, ...o.o }, tick, lie: o.lie });
  tool('scalpel', 'Scalpel', 46, 5, scalpel9, 'Draw it over the chest or the belly to open them. Then take out what you like.'); tool('thread', 'Needle and thread', 34, 5, thread9, 'Hold it to a wound, an open belly, or a lost limb beside its place.'); tool('bonesaw', 'Bone saw', 74, 14, bonesaw9, 'Move it to and fro over an arm or a leg.'); tool('tweezers', 'Tweezers', 42, 5, tweeze9, 'Pull bullets out of the wounds.');
  // the table: whoever is beside it gets strapped to it, or let go
  const free9 = b => { for (const c of B) if (c.strap == b.id) { S = S.filter(s => !(s.kind == 'strap' && s.a.b == c)); c.strap = 0; c.calm9 = T + 1.2; } }, onTable = b => {
    if (B.some(c => c.strap == b.id)) { free9(b); say('latch', mid(b)[0], .6, .8); return; } const [x, y] = mid(b); let e = 260, c = null; for (const o of B) if (o.parts && !o.parts[1].off) { const d = Math.hypot(o.c.x - x, o.c.y - y); if (d < e) { e = d; c = o; } } if (!c) return; strapTo(b, c); };
  // a table that lies on its side is put on its feet first
  const righted = b => {
    const p = b.pts, A = Math.atan2(p[1].y - p[0].y, p[1].x - p[0].x), [X, Y] = mid(b); let low = -1e9;
    if (Math.abs(A) > .04) for (const q of p) { const x = q.x - X, y = q.y - Y; q.x = X + x * Math.cos(A) + y * Math.sin(A); q.y = Y - x * Math.sin(A) + y * Math.cos(A); q.px = q.x; q.py = q.y; }
    for (const q of p) low = Math.max(low, q.y + q.r); if (low > FLOOR) for (const q of p) { q.y -= low - FLOOR; q.py = q.y; }
  };
  // an animal lies flat, with its legs folded under it
  const laid = (c, x, y, z, R9) => {
    const f = c.face || 1, p = c.pts, to = (i, j, d) => { if (p[i] && R9[i]) p[i].x = p[j].x + d * f * Math.hypot(R9[i][0] - R9[j][0], R9[i][1] - R9[j][1]) * z; };
    p[3].x = x - f * (R9[1][0] - R9[3][0]) * z * .5; to(2, 3, 1); to(1, 2, 1); to(0, 1, 1); to(4, 1, -1); to(5, 4, 1); to(6, 1, -1); to(7, 6, 1); to(8, 3, 1); to(9, 8, -1); to(10, 3, 1); to(11, 10, -1); to(12, 3, -1); to(13, 12, -1);
    for (const q of p) q.y = y - q.r - 1;
  };
  strapTo = (b, c) => {
    righted(b); const p0 = b.pts[0], z = z9(c), W9 = wildOf(c), top = p0.y - 10 * z, x0 = p0.x + 26, R9 = restOf(c), vx = p0.x - p0.px, vy = p0.y - p0.py;
    if (c.belt) { c.belt = 0; S = S.filter(s => s.with != c.id); }
    c.pts.forEach((p, i) => {
      if (W9 || !R9[i]) return; const [u, v] = R9[i]; p.x = x0 + (v + 166) * z; p.y = top + (u > 0 ? -2 : 3); if (i > 3 && i < 8) p.x = x0 + (i % 2 ? 100 : 66) * z;
    });
    if (W9) laid(c, p0.x + 115, p0.y, z, R9);
    // everybody lies on the table, never in it: whoever starts inside is thrown out of it
    let low = -1e9; for (const p of c.pts) low = Math.max(low, p.y + p.r); const up = Math.max(0, low - p0.y + .5); for (const p of c.pts) { p.y -= up; p.px = p.x - vx; p.py = p.y - vy; }
    c.strap = b.id; c.bal = null; c.calm9 = T + 1.2; c.thru9?.delete(b);
    for (const p of W9 ? [c.n, c.c, c.s] : [c.h, c.n, c.c, c.s, c.a[0], c.a[1], c.q[0], c.f[0], c.f[1]]) { const L9 = b.pts.slice(0, 2).map(q => [Math.hypot(q.x - p.x, q.y - p.y), q]); for (const [l, q] of L9) stick(p, q, { kind: 'strap', l, k: .6 }); }
    say('latch', p0.x, .7, 1);
  };
  // the first moment on the table is a still one. And a table that is put or carried where somebody stands goes behind them instead of into them.
  // Whoever already touches it stays in front: somebody may be lying on it
  const optable9 = b => {
    const vx = b.pts[0].x - b.pts[0].px, vy = b.pts[0].y - b.pts[0].py; if (!b.bb) bound(b);
    for (const c of B) {
      if (!c.parts || c.off) continue; if (c.strap == b.id) { c.thru9?.delete(b); if (c.calm9 > T) { for (const p of c.pts) { p.px = lerp(p.px, p.x - vx, .3); p.py = lerp(p.py, p.y - vy, .3); } if (held?.p.b != b) for (const p of b.pts) p.px = lerp(p.px, p.x, .6); } continue; }
      const mine = held?.p.b == b; if (b.age > 1.5 && c.age > 1.5 && !mine || c.thru9?.get(b) > T || b.last?.includes(c)) continue; if (!c.bb) bound(c); if (overlaps(b, c, mine ? 60 : 30)) (c.thru9 ||= new Map()).set(b, T + .15);
    }
  };
  shapeOf('surgery', 'optable', 'Operating table', [[-115, -4, 115, 8], [-88, 8, -76, 52], [76, 8, 88, 52]], 60, 'steel', { pic: [240, 74, 0, -20], d: 'Put somebody beside it and use it: they are strapped on, and bleed much less. Once more lets them go.', use: onTable, tick: optable9 });
}
// ---- what is inside ----
{
  const organ = (k, n, r, d, o = {}) => rd('surgery', k, n, r, o.m || .4, 'flesh', { d, o: { tough: 1, organ: 1, bounce: .25, ...o.o }, hide: o.hide });
  organ('heart', 'Heart', 7, 'Goes into an open chest. It starts again by itself.'); organ('rheart', 'Racing heart', 7, 'Never tired, never still.'); organ('sheart', 'Stone heart', 7, 'It hardly beats. Nothing hurts any more.', { m: 1.4 }); organ('gheart', 'Giant\u2019s heart', 9, 'Whoever gets it grows into it.'); organ('bheart', 'Ticking heart', 7, 'Ten seconds.'); organ('core', 'Power core', 7, 'A robot\u2019s heart. Fits other people too, and current can\u2019t stop it.', { m: 1 });
  organ('lungs', 'Lungs', 9, 'Without them the air runs out.'); organ('liver', 'Liver', 8, 'Without it, poison builds up slowly.'); organ('stomach', 'Stomach', 8, 'Room for more.'); organ('gut', 'Guts', 9, 'All of it.');
  rd('surgery', 'meat', 'Piece', 5, .4, 'flesh', { hide: 1, o: { tough: 1 } }); rd('surgery', 'slug', 'Bullet', 3, .3, 'steel', { hide: 1, o: { tough: 1 } });
}
