// Jumping, the way legs do it: down first, then push against the ground until they are straight. How high it gets isn't decided anywhere,
// it follows from how hard those legs can push against everything they have to lift. Then the knees come up, the legs reach for the ground, and give.
'use strict';
// what these legs can do now, in times normal weight. Broken bones, pain, lost blood, an empty stomach and tired heads all take something away
function legForce(b, down9, legs) {
  const K0 = KINDS[b.kind], o = b.org, own9 = 24.8 * (K0.m || 1) * b.size ** 2, rel = Math.pow((K0.str || 1) / (K0.m || 1), .35), leg9 = i => legs[i] * ([7 + i * 2, 8 + i * 2].some(n => b.parts[n].broken) ? .22 : 1), l9 = down9.length > 1 ? (leg9(down9[0]) + leg9(down9[1])) / 2 : down9.length ? leg9(down9[0]) * .8 : 0;
  return own9 * GRAV * 4.7 * rel * (.7 + .3 * skillOf(b).str) * l9 * (o.drug.strong > 0 ? 1.9 : 1) * (o.drug.rush > 0 ? 1.15 : 1) * (1 - Math.min(.6, o.pain * .3)) * clamp((o.blood - .25) / .45, .25, 1) * (b.food != null ? lerp(.6, 1, clamp(b.food / .3, 0, 1)) : 1) ; }
// a: which way, -1 to 1. hold: how long it may still wind up. power: 0 to 1 for those who jump by themselves
function startJump(b, a = 0, power = .7, fast = 0) { const S0 = b.bal; if (!S0 || S0.how != 'stand' || S0.jmp || b.belt || b.strap || !awake(b) || !b.f || wildOf(b)) return false; S0.jmp = { t: 0, a, fast, power, deep: 0, st: 0, y0: b.s.y }; return true; }
function jumping(b, h) {
  const S0 = b.bal; if (!S0 || !awake(b) || wildOf(b)) { if (S0) S0.jmp = null; if (b.ges9 == 'back' || b.ges9 == 'up') b.ges9 = 0; return; } const J = S0.jmp, z = KINDS[b.kind].k * b.size;
  if (J && S0.how == 'stand') {
    J.t += h; const y0 = Math.max(b.f[0].y, b.f[1].y), legs = legsOf(b);
    if (J.st == 0) { const wind = J.hold ? .42 : .12 + J.power * .2; if (J.hold === 0) { J.hold = null; J.power = clamp(J.t / .3, .1, 1); } J.deep = Math.min(1, J.deep + h / .26); b.bend = b.low9 = J.bend = J.deep * 1.75; b.ges9 = 'back'; for (const q of b.feet || []) if (q.k < 1) q.k = Math.min(1, q.k + h * 5); const hip = (y0 - b.s.y) / z, low = J.hold ? 58 : lerp(69, 60, J.power), slow9 = grav < GRAV * .8; if (slow9) for (const p of [b.s, b.c, b.n, b.h]) p.py -= h * h * 900; if (hip < low || J.t > (slow9 ? 1.1 : wind + .22)) { J.st = 1; J.t = 0; if (b.parts.some((k, i) => i > 6 && i < 11 && k.broken)) { say1(b, 'scream', .8); b.hurtT = .5; } } }
    else { b.ges9 = 'up'; b.bend = 0; b.low9 = 0; const l = Math.max(...b.f.map(f => Math.hypot(f.x - b.s.x, f.y - b.s.y))) / z; if (J.gy == null) J.gy = b.f.map(f => f.y); if (l < 78) b.f.forEach((f, i) => { if (!b.parts[8 + i * 2].cut && f.y < J.gy[i] && J.gy[i] > y0 - 12 * z) { f.y = f.py = J.gy[i]; f.px += (f.x - f.px) * .5; } }); for (const q of b.feet || []) q.k = 1; if (l > 80 || J.t > .3) { S0.how = 'air'; S0.t = S0.still = 0; S0.jmp = null; b.feet?.forEach(q => { q.x = null; q.k = 1; }); b.flew9 = T; if (J.over) b.leap9 = T; b.fast9 = J.a * (J.fast ? 1 : .6); say('swing', b.s.x, .3, 1.2); say('step', b.s.x, .5, .8); if (typeof dustAt == 'function') dustAt(b.s.x, y0); } }
    return;
  }
  if (J && S0.how != 'stand') S0.jmp = null; if (b.ges9 == 'back') b.ges9 = 0;
  if (S0.how == 'air' && T - (b.flew9 ?? -9) < 6 && legsOf(b).some(l => l >= .6)) aloft(b, h, z);
  else if (b.flew9 && S0.how == 'stand') { const n = sense(b, h), hit = Math.min(1, (b.fall9 || 0) / 900); b.flew9 = 0; b.ges9 = 0; b.soft9 = T + .16 + hit * .4; b.give9 = .35 + hit * 1.2; const most = (Math.abs(b.fast9 || 0) * 130 + 35) * z, cut = clamp(n.vx, -most, most) - n.vx; for (const p of b.pts.slice(0, 12)) p.px -= cut * h; S0.go9 = Math.sign(b.fast9 || 0) * Math.min(1, Math.abs(b.fast9 || 0)); say('step', b.s.x, .3 + hit * .5, .75); }
  else if (S0.how != 'air') { if (b.flew9) { b.flew9 = 0; b.ges9 = 0; } }
  if (b.soft9 > T) b.bend = Math.max(b.bend || 0, b.give9 * clamp((b.soft9 - T) / .16, 0, 1)); else if (b.give9) { b.give9 = 0; b.bend = 0; }
}
// In the air only the shape changes, never the way: knees up while it rises, then the legs reach ahead for where the ground is going to be
function aloft(b, h, z) {
  const n = sense(b, h); b.fall9 = Math.max(0, n.vy); const y1 = Math.max(b.f[0].y, b.f[1].y), q = ray(b.s.x + n.vx * .12, y1 + 3, 0, 1, 700, b), room = Math.min(q.t ?? 700, FLOOR - y1), t = n.vy > 0 ? room / Math.max(80, n.vy) : 9, reach = clamp((b.leap9 && T - b.leap9 < 1.5 ? 1.05 - t / .13 : 1.25 - t / .16), 0, 1), al = clamp(-n.a * 75 - n.va * 14, -120, 120) * h * h;
  for (const p of b.pts.slice(0, 12)) { const X = p.x - n.x, Y = p.y - n.y; p.x -= Y * al; p.y += X * al; } const hop9 = b.leap9 && T - b.leap9 < 1.5, tuck = hop9 ? lerp(38, 78, reach) : n.vy < 0 ? 62 : lerp(56, 78, reach); if (n.vy > 120 && b.ges9 == 'up') b.ges9 = 0; b.f.forEach((p, i) => { if (b.parts[8 + i * 2].cut || b.parts[7 + i * 2].cut) return; own(p, [b.s, b.c, b.n, b.h], b.s.x + (hop9 && reach < .5 ? -Math.sign(n.vx) * 12 * z : clamp(n.vx * .13, -46 * z, 46 * z) * Math.max(.4, reach)) + (i ? 9 : -9) * z, b.s.y + tuck * z, hop9 ? .1 : .05, hop9 ? 4 : 2.4, 0); });
}
// what arms can say. Elbow and hand, from the neck, for arm s (-1 left, 1 right) and the way it faces
const GES9 = { back: (s, f) => [[-f * 20 + s * 3, 20], [-f * 42 + s * 3, 34]], up: (s, f) => [[f * 14 + s * 10, -16], [f * 20 + s * 13, -44]] };
