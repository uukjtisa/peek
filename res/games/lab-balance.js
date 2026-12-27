// How people in the ragdoll lab keep their balance. Nothing holds them up from above: muscles only pull one part of the body
// against another, and all the rest comes through the soles of their feet, which push and grip as far as the ground lets them.
//
// The idea is the one walking robots use. A body on its feet is a pendulum upside down. Its place and its speed together say
// where it is going to end up: the capture point. As long as that point is under the feet, the ankles are enough. A little
// outside, bending the hips helps. Farther out, only a step does, and when no step reaches it any more, it falls.
// Nerves are slow: everybody acts on what was true a moment ago. How slow, how exact and how strong is their skill.
'use strict';
const SKILLS = { bal: ['Balance', 'How well they stay up'], react: ['Reactions', 'How quickly they notice'], str: ['Strength', 'How hard their legs push'], nerve: ['Nerves', 'How calm they stay'], speed: ['Pace', 'How quickly they step'] };
// the settings of the nerves and muscles, found by trying many thousands against standing, pushes and walks
const BT = { react: 0.5, akp: 123, akd: 15.6, amax: 113, aim: 0.000443, cop: 0.339, copb: 0.585, off: 0.594, sole: 12.9, sk: 0.154, sm: 6.73, hk: 299, hd: 45.2, kv: 0.018, wl: 0.666, thr: 4.64, tq: 0.421, tqs: 0.0562, pred: 0.028, wt: 0.849, wa: 0.0787, ws: 5.43, ob: 0.0725, obm: 346, ff: 0.558, em: 0.94 };
const skillOf = b => b.skill ||= Object.fromEntries(Object.keys(SKILLS).map(k => [k, clamp((KINDS[b.kind].skill?.[k] ?? .55) + rnd(-.09, .09), .02, 1)]));
Object.assign(KINDS.big, { skill: { bal: .5, react: .38, str: .85, nerve: .75, speed: .35 } }); Object.assign(KINDS.bot, { skill: { bal: .86, react: .92, str: .8, nerve: 1, speed: .6 } }); Object.assign(KINDS.bones, { skill: { bal: .42, react: .6, str: .4, nerve: .9, speed: .6 } });
// a muscle: moves p towards x, y, and whatever it hangs on feels the same pull the other way
const own = (p, on, x, y, k, most, g) => { const vx = p.x - p.px - (on[0].x - on[0].px), vy = p.y - p.py - (on[0].y - on[0].py); let ax = (x - p.x) * k - vx * 1.3 * Math.sqrt(k), ay = (y - p.y) * k - vy * 1.3 * Math.sqrt(k) - g; const l = Math.hypot(ax, ay); if (l > most) { ax *= most / l; ay *= most / l; } if (p.pin) return; p.x += ax; p.y += ay; let m = 0, cx = 0, cy = 0; for (const q of on) { const w = q.w ? 1 / q.w : 0; m += w; cx += q.x * w; cy += q.y * w; } const f = 1 / p.w / m; for (const q of on) if (!q.pin) { q.x -= ax * f; q.y -= ay * f; }
  // the turning that goes with it stays in the body as well: the back takes it. A leg's goes through the hip into the one that stands
  if (on.length > 3) return; const o9 = on[0].b, { n, s } = o9, dx = n.x - s.x, dy = n.y - s.y, l2 = dx * dx + dy * dy || 1, G9 = ((p.x - cx / m) * ay - (p.y - cy / m) * ax) / p.w / l2; o9.tq9 = (o9.tq9 || 0) + G9 * l2; if (!n.pin && !s.pin) { n.x += dy * G9 * n.w; n.y -= dx * G9 * n.w; s.x -= dy * G9 * s.w; s.y += dx * G9 * s.w; } };
const UP9 = b => [b.s, b.c, b.n, b.h, b.e[0], b.a[0], b.e[1], b.a[1]], LOAD9 = b => { const o = b.grip && B.find(o => o.id == b.grip); return o && !o.off ? o.pts : []; };
// where the weight is, with what it carries, how fast it goes, how far the back leans and how fast that changes. In pixels and seconds
function sense(b, h) { let x = 0, y = 0, vx = 0, vy = 0, m = 0; const L9 = UP9(b); for (let i = 0; i < L9.length; i++) { const p = L9[i], w = 1 / p.w; if (i > 3 && b.parts[i - 1].cut) continue; x += p.x * w; y += p.y * w; vx += (p.x - p.px) * w; vy += (p.y - p.py) * w; m += w; } if (b.grip) { const q9 = T - (b.lashT || -9) < 1 ? b.a[b.gripArm] : null; for (const p of LOAD9(b)) { const w = 1 / p.w, q = q9 || p; x += q.x * w; y += q.y * w; vx += (q.x - q.px) * w; vy += (q.y - q.py) * w; m += w; } } const dx = b.n.x - b.s.x, dy = b.s.y - b.n.y, l2 = dx * dx + dy * dy || 1; return { x: x / m, y: y / m, vx: vx / m / h, vy: vy / m / h, m, a: Math.atan2(dx, dy), va: ((b.n.x - b.n.px - b.s.x + b.s.px) * dy + (b.n.y - b.n.py - b.s.y + b.s.py) * dx) / l2 / h }; }
// what the nerves say: true, but late
function felt(b, now, late) { const N = b.felt ||= []; N.push(now); if (N.length > 44) N.shift(); return N[Math.max(0, N.length - 1 - Math.round(late * 120))]; }
const planted = (b, i, z) => { const f = b.feet[i], p = b.f[i]; return f.y != null && p.y > f.y - 3.2 * z; };
stand = function (b, h, m) {
  if (wildOf(b)) return standBeast(b, h, m);
  const o = b.org, K0 = KINDS[b.kind], z = K0.k * b.size, g = grav * h * h, grip = heldPart(b), sk = skillOf(b), pn = b.panic || 0;
  if (m <= 0 || grav <= 0 || b.float || b.parts[2].cut || b.taken > T || b.strap) { if (m > 0 && !b.parts[2].cut) tense(b, b.strap ? .03 : .08); b.bal = null; return; }
  { const c = seated(b); if (c) return sitting(b, c, z, g, m, h); }
  const legs = legsOf(b), good = legs.filter(l => l >= .8).length; if (!good || m < .24) { b.bal = null; b.wob = Math.max(b.wob || 0, m < .24 ? 0 : .3); if (m > .05) tense(b, .03 * m); crawl(b, h, m); return; }
  b.low9 = lerp(b.low9 || 0, b.bend || 0, h * 6); const S0 = b.bal ||= { how: 'stand', t: 0, still: 0 }, F0 = b.feet ||= [{}, {}], str = (K0.str || 1) * (.55 + sk.str * .9) * (o.drug.strong > 0 ? 3 : 1) * m; S0.t += h;
  if ((S0.look = (S0.look || 0) - 1) < 0) { S0.look = 2; b.f.forEach((p, i) => { const q = legs[i] ? footing(b, p, 40 * z) : null; F0[i].y = q ? q[0] : null; F0[i].b = q ? q[1] : null; }); }
  const now = sense(b, h), ok = [0, 1].filter(i => legs[i] >= .3 && (grip < 7 || grip != 7 + i * 2 && grip != 8 + i * 2)), on = ok.filter(i => planted(b, i, z)); if (S0.how == 'air' || S0.how == 'down' || S0.how == 'up') b.felt = null;
  if (S0.how == 'air') { landing(b, S0, on, now, z, g, m, h); return; } if (S0.how == 'down') { lying9(b, S0, now, z, g, m, h, grip); return; } if (S0.how == 'up') { getUp(b, S0, z, g, (K0.str || 1) * m, h); return; }
  // ---- on its feet ----
  if (F0[0].x == null) plant(b); if (!ok.length || !on.length && (Math.abs(now.a) > .95 || S0.t < .02)) { S0.how = 'air'; S0.t = S0.still = 0; return; } const held9 = ok.some(i => F0[i].k < 1); if (!on.length) { S0.off = (S0.off || 0) + h; if (S0.off > (held9 ? .5 : .16)) { S0.how = 'air'; S0.t = S0.still = 0; S0.off = 0; } } else S0.off = 0;
  const late = clamp(.2 - sk.react * .15 + pn * .05 * (1 - sk.nerve) + (o.drug.sleep > 0 || o.mind < .7 ? .1 : 0), .03, .32), s9 = felt(b, now, late), want9 = b.walk || 0, walk = (() => { const w = S0.go9 || 0; if (Math.sign(want9) == Math.sign(w)) { S0.go9 = w + clamp(want9 - w, -h * 3, h * 3); S0.keep = .12; } else if ((S0.keep = (S0.keep || 0) - h) < 0) { S0.go9 = w ? 0 : Math.sign(want9) * Math.min(.55, Math.abs(want9)); S0.keep = w ? .34 : .3; } return S0.go9 || 0; })(), d = Math.sign(walk), G9 = grav, gy = Math.max(...ok.map(i => F0[i].k >= 1 || ok.length == 1 ? b.f[i].y : -1e9), -1e8) < -1e7 ? Math.max(...ok.map(i => b.f[i].y)) : Math.max(...ok.map(i => F0[i].k >= 1 || ok.length == 1 ? b.f[i].y : -1e9));
  const zc = Math.max(40 * z, gy - now.y), om = Math.sqrt(G9 / zc), sole = BT.sole * z * (.6 + .5 * sk.bal), down9 = ok.filter(i => F0[i].k >= 1 && planted(b, i, z)), xs = (down9.length ? down9 : ok).map(i => b.f[i].x), lo = Math.min(...xs) - sole, hi = Math.max(...xs) + sole, mid9 = (lo + hi) / 2;
  // nobody stands perfectly still, and nobody feels it exactly. Fear makes it worse
  const shaky = (1 - sk.bal) * (1 + pn * 2.2 * (1.15 - sk.nerve)), sway = (Math.sin(T * 1.13 + b.id) + Math.sin(T * 2.71 + b.id * 2.3) * .6) * 3.4 * z * shaky, seen = s9.x + sway, xi0 = seen + s9.vx / om, N9 = b.felt, n9 = Math.min(N9.length - 1, Math.round(late * 120)); let q9 = 0; for (let i = 0; i < n9; i++) q9 += N9[N9.length - 2 - i].p ?? xi0; q9 = n9 ? q9 / n9 : xi0; const xi = q9 + (xi0 - q9) * Math.exp(om * late * (BT.pred + (1 - BT.pred) * sk.bal));
  const Tq = (BT.tq - BT.tqs * (sk.speed * .6 + sk.react * .4)) * (walk ? BT.wt * clamp(1.15 - Math.abs(walk) * .15, .7, 1) * 1 : (pn > .6 ? .9 : 1) * (S0.hurry ?? 1)), vd = walk * (62 + 60 * sk.speed) * z, bw = walk ? vd * Tq / (Math.exp(om * Tq) - 1) : 0;
  const ref = walk && down9.length == 1 ? xs[0] + bw * Math.exp(om * Math.min(Tq, S0.st || 0)) : walk ? (d > 0 ? Math.max(...xs) : Math.min(...xs)) + bw * 1.05 : mid9 + (b.pose == 'sit' ? 0 : b.lean9 || 0) * z, out = xi > hi ? xi - hi : xi < lo ? xi - lo : 0;
  if (!!walk != !!S0.wk) { S0.wk = walk ? 1 : 0; S0.dbl = 0; } const p0 = walk && down9.length == 1 ? xs[0] + (xi - ref) * 1.1 : walk ? xi + (xi - ref) * BT.ws : xi + (xi - ref) * (BT.cop + sk.bal * BT.copb), cop = clamp(p0, lo, hi); now.p = cop;
  if (!held9) S0.hurry = lerp(1, BT.em, clamp(Math.abs(out) / (30 * z), 0, 1));
  // the back: upright, a little into the walk, and thrown against the fall when the feet can't do it alone
  const aim = clamp(d * .07 * Math.abs(walk) + b.low9 * b.face * .5 + (b.hurtBack || 0) + out / z * (ok.length < 2 ? .02 : BT.aim) * (.4 + sk.bal), -.5 - b.low9 * .2, .5 + b.low9 * .2), a9 = lerp(now.a, s9.a, .3), al = clamp((aim - a9) * BT.akp - lerp(now.va, s9.va, .3) * BT.akd, -BT.amax, BT.amax) * Math.min(1.4, str); let I = 0; const L9 = b.grip && T - (b.lashT || -9) > 1 ? [...UP9(b), ...LOAD9(b)] : UP9(b); for (const p of L9) I += ((p.x - now.x) ** 2 + (p.y - now.y) ** 2) / p.w; const ff = clamp((b.tq9 || 0) / (h * h) / I * BT.ff, -260, 260); b.tq9 = 0;
  // how hard the legs push. They can only push, only as strongly as they are, and hardly when nearly stretched or folded
  const sit = b.pose == 'sit' && !walk ? 1 : 0, weak = b.parts[1].hp < .5 || b.parts[2].hp < .5 || o.pain > .9 ? 9 : 0, brace = Math.min(12, Math.abs(out) / z * .35), far9 = Math.max(...(down9.length ? down9 : ok).map(i => Math.abs(b.f[i].x - b.s.x))) / z, H = Math.min(Math.sqrt(Math.max(400, 81.5 ** 2 - far9 * far9)) - 1.5, lerp(78.5, 40, sit) - b.low9 * 27 - weak - brace - (walk ? 2 : 0) + Math.sin(T * 1.9 + b.id) * .4) * z, hz = gy - b.s.y, vz = (b.s.py - b.s.y) / h;
  // what pushes it besides its own will: legs that brace against each other, a wind, a neighbour. It leans against that, up to a point
  { const a = S0.vx == null ? 0 : (now.vx - S0.vx) / h - (S0.ax || 0); S0.ex = clamp(lerp(S0.ex || 0, clamp(a, -2600, 2600), BT.ob), -BT.obm, BT.obm) * (grip >= 0 ? .9 : 1); S0.vx = now.vx; S0.ax = 0; }
  let P1 = 0; for (const i of down9) { const l = Math.hypot(b.f[i].x - b.s.x, b.f[i].y - b.s.y) / z; P1 += legs[i] * clamp((86 - l) / 3, 0, 1) * clamp((l - 12) / 26, .35, 1); }
  if (P1 > 0) {
    const most = now.m * G9 * 2.1 * str * P1, Fy = clamp(now.m * (G9 + (H - hz) * BT.hk - vz * BT.hd), 0, most), al2 = al + ff, Ia = I * al2, top = Fy * (slip ? .12 : .85), Fx = clamp((Fy * (now.x - cop) - Ia) / zc - S0.ex * now.m, -top, top), ax = Fx / now.m * h * h, ay = Fy / now.m * h * h, da = al2 * h * h;
    for (let i = 0; i < L9.length; i++) { const p = L9[i]; if (p.pin || i > 3 && i < 8 && b.parts[i - 1].cut) continue; const X = p.x - now.x, Y = p.y - now.y; p.x += ax - Y * da; p.y += -ay + X * da; }
    for (const i of down9) if (F0[i].b) weigh(F0[i].b, b.f[i].x, b.f[i].y, Fy / G9 * g / down9.length, b);
    S0.load = Fy / (now.m * G9); S0.ax = Fx / now.m;
  }
  // the feet: one that stands holds its place as far as it grips, one that steps is carried there by its own leg
  for (const i of ok) { const f = F0[i], p = b.f[i], st = f.b && f.b.pts ? f.b.pts[0].x - f.b.pts[0].px : 0; if (f.k >= 1) { if (!planted(b, i, z)) { f.x = p.x; own(p, [b.s, b.c], p.x, Math.min(f.y ?? p.y + 4, b.s.y + 82 * z), .05, g * 6, 0); continue; } f.x += st; const e = f.x - p.x, max = g * 7 * (slip ? .15 : 1); if (Math.abs(e) > 13 * z) f.x = p.x; p.x += clamp(e * .5, -max, max); p.px += (p.x - p.px - st) * (slip ? .1 : .7); } }
  if (!held9) S0.dbl = (S0.dbl || 0) + h; S0.st = (S0.st || 0) + h;
  const reach = 64 * z, one = ok.length < 2;
  // ---- time for a step? ----
  if (!held9 && down9.length) {
    let go = null; const last = S0.was ?? -1, apart9 = one ? 0 : Math.abs(b.f[0].x - b.f[1].x) / z, calm = !walk && Math.abs(out) < 1 && Math.abs(s9.vx) < 14 * z;
    if (one) { if (Math.abs(out) > 18 * z * (1.2 - sk.react * .4) && S0.dbl > .1 || walk && S0.dbl > .16) go = ok[0]; }
    else if (walk) {   // first the weight goes over the front foot, then the one behind comes
      const f2 = (b.f[0].x - b.f[1].x) * d, back = Math.abs(f2) < 5 * z && last >= 0 ? 1 - last : f2 < 0 ? 0 : 1, front = b.f[1 - back].x; if ((xi - front) * d > bw * d * .72 && S0.dbl > .02 || S0.dbl > .55 || Math.abs(out) > 22 * z) go = back; }
    else if (Math.abs(out) > (BT.thr + 3 * (1 - sk.react)) * z) { let e = 1e9; for (const i of ok) { const q = b.f[1 - i].x + Math.sign(out) * sole, L1 = q + (xi - q) * Math.exp(om * Tq), c = Math.abs(L1 - b.f[i].x) + (i == last ? 9 * z : 0) + (planted(b, 1 - i, z) ? 0 : 99); if (c < e) { e = c; go = i; } } }
    else if (calm && S0.dbl > .55 + (b.id % 5) * .09 && (apart9 > (b.pose == 'star' ? 62 : b.pose == 'guard' ? 44 : 38) || apart9 < 13)) go = Math.abs(b.f[0].x - now.x) > Math.abs(b.f[1].x - now.x) == apart9 > 20 ? 0 : 1;
    const kick = b.kicks == 1 && b.lash9 > .2 && down9.length == 2 && Math.abs(out) < 12 * z; if (kick) { go = (b.f[0].x - b.f[1].x) * b.face < 0 ? 0 : 1; b.kicks = 2; } if (go != null) { const f = F0[go]; f.kick = kick ? 1 : 0; const easy = walk && pn < .3 && Math.abs(out) < 34 * z + Math.abs(vd) * .3, slipup = Math.random() < (1 - sk.bal) ** 2 * (easy ? .006 : .06) + pn * (1 - sk.nerve) * .16 && !calm; Object.assign(f, { k: 0, a: b.f[go].x, y0: b.f[go].y, err: (rnd(-1, 1) + rnd(-1, 1)) * (2 + 7 * shaky) * z * (calm ? .3 : easy ? .35 : 1), low: slipup ? .15 : 1, calm }); S0.was = go; S0.st = 0; S0.dbl = 0; S0.n = calm || walk ? 0 : (S0.n || 0) + 1; if (one) { const v = 118 * Math.sqrt(z) * Math.min(1.3, .6 + str * .4); for (const p of b.pts.slice(0, 12)) p.py += v * h; say('step', b.s.x, .15, .9); } }
  }
  if (!held9 && !walk && Math.abs(out) < 1 && S0.dbl > .8) S0.n = 0;
  for (const i of ok) {
    const f = F0[i], p = b.f[i]; if (f.k >= 1) continue; f.k = Math.min(1, f.k + h / (f.kick ? .46 : f.calm ? .3 : Tq)); const left = (1 - f.k) * Tq, q = one ? xi : b.f[1 - i].x, st9 = clamp(xi, q - sole, q + sole), land = one ? xi : st9 + (xi - st9) * Math.exp(om * left); let to = f.calm ? now.x + (i ? 1 : -1) * (b.f[0].x < b.f[1].x ? 1 : -1) * (b.pose == 'star' ? 24 : b.pose == 'guard' ? 17 : 12) * z : walk ? lerp(land - bw * BT.wl, q + vd * Tq, BT.wa) + (s9.vx - vd) * BT.kv : land + Math.sign(out || s9.vx) * BT.off * z; to = clamp(to + f.err, b.s.x + s9.vx * left - reach, b.s.x + s9.vx * left + reach);
    const e = f.k * f.k * (3 - 2 * f.k), base = Math.min(f.y0, f.y ?? f.y0), up = (walk ? 11 : f.calm ? 6 : 13) * z * f.low, X = lerp(f.a, to, e), Y = lerp(base, f.y ?? base, f.k) - Math.sin(f.k * Math.PI) * up, kk = f.kick && kicking(b, F0, i);
    if (kk) own(p, [b.s, b.c, b.n, b.h], kk[0], kk[1], .13, 5.2 * Math.sqrt(z), g); else own(p, [b.s, b.c, b.n, b.h], X, Y, BT.sk, (BT.sm + 6 * sk.speed) * g * (.7 + str * .4), g); if (f.k >= 1 || f.k > (f.kick ? .7 : .55) && planted(b, i, z) && p.y > p.py) { f.k = 1; f.kick = 0; f.x = p.x; S0.dbl = 0; say('step', p.x, f.calm ? .05 : walk ? .12 : .3, rnd(.88, 1.1)); }
  }
  // a swing with a weapon is done from a stance: for as long as it lasts, both feet stay where they are and hold the hips and the back
  if (b.grip && ok.length == 2 && T - (b.lashT || -9) < .95 && !gunOf(b) && !b.kicks && !F0.some(f => f.kick)) { const q = S0.stance ||= { x: (b.f[0].x + b.f[1].x) / 2, y: Math.max(b.f[0].y, b.f[1].y), f: b.f.map(p => p.x) }, s = clamp(str, .4, 1.6); pull(b.s, q.x + b.face * 3 * z, q.y - (76 - b.low9 * 24) * z, .05, 1.1 * s, 0); const a = (.08 + b.low9 * .5) * b.face; for (const [p, l] of [[b.c, 22], [b.n, 46], [b.h, 70]]) pull(p, b.s.x + Math.sin(a) * l * z, b.s.y - Math.cos(a) * l * z, .06, .9 * s, 0); b.f.forEach((p, i) => { pull(p, q.f[i], q.y, .1, 1.2 * s, 0); F0[i].k = 1; F0[i].x = p.x; }); S0.ex = S0.n = 0; b.felt = null; } else S0.stance = null;
  knees(b, z, g, legs); spine(b, z, g, aim, m); arms(b, z, g, Math.sin(T * 1.9 + b.id) * .8, walk);
  // how close it is, for the arms and the face
  const far = Math.max(0, Math.abs(out) - (walk ? 26 * z : 0)) / (34 * z) + Math.max(0, Math.abs(now.a) - .25) * 1.1 + (one ? .3 : 0) + (S0.n > 1 ? .22 : 0); b.wob = Math.max((b.wob || 0) * (1 - h * 1.9), Math.min(1, far));
  // ---- lost it ----
  const gone9 = Math.abs(now.a) > 1.08 || hz < (sit ? 16 : 34) * z && !b.pose || Math.abs(xi - mid9) > (reach + 62 * z) * (.75 + sk.bal * .4) || S0.n > 4 + sk.bal * 8 && Math.random() < .02;
  if (gone9 && S0.t > .12 && !(S0.stance && Math.abs(now.a) < 1.3)) { if (grip >= 0) { S0.how = 'air'; S0.t = S0.still = 0; } else fall(b, S0); b.felt = null; b.fell = { d: Math.sign(now.a || now.vx) || 1, t: T }; }
};
// knees bend the way they can, wherever hip and foot are
function knees(b, z, g, legs) { for (const i of [0, 1]) { if (b.parts[7 + i * 2].cut || b.parts[8 + i * 2].cut) continue; const q = b.q[i], f = b.f[i], dx = f.x - b.s.x, dy = f.y - b.s.y, l = clamp(Math.hypot(dx, dy), 12 * z, 82.6 * z), a = (l * l + (45 * z) ** 2 - (38 * z) ** 2) / (2 * l), e = Math.sqrt(Math.max(0, (45 * z) ** 2 - a * a)), ux = dx / l, uy = dy / l; if (q.pin) continue; const c = .62 * (legs[i] || .3), X = b.s.x + ux * a + uy * e * b.face, Y = b.s.y + uy * a - ux * e * b.face, vx = (b.s.x - b.s.px + f.x - f.px) / 2, vy = (b.s.y - b.s.py + f.y - f.py) / 2, qx = q.x - q.px, qy = q.y - q.py; { const mx = (X - q.x) * c, my = (Y - q.y) * c, far = Math.hypot(mx, my), f = far > 2.6 * z ? 2.6 * z / far : 1; q.x += mx * f; q.y += my * f; } q.px = q.x - lerp(qx, vx, c); q.py = q.y - lerp(qy, vy, c); } }
// neck and back stay in line, pulling only on each other
function spine(b, z, g, lean, m) { const at = (l, a) => [b.s.x + Math.sin(a) * l * z, b.s.y - Math.cos(a) * l * z], a = Math.atan2(b.n.x - b.s.x, b.s.y - b.n.y); own(b.c, [b.n, b.s], ...at(22, a), .12, 8 * g, 0); own(b.h, [b.n, b.c], b.n.x + Math.sin(a * .45) * 24 * z, b.n.y - Math.cos(a * .45) * 24 * z, .1, 9 * g, g * .9); }
// in the air: legs under the body, ready to land. On the ground again: up if it is upright enough
function landing(b, S0, on, now, z, g, m, h) {
  dangle(b, z, g, m); const v = Math.hypot(now.vx, now.vy), up = b.s.y - b.n.y, grip = heldPart(b); if (on.length && up > 26 * z && now.vy < 260) { const low = Math.max(...on.map(i => b.f[i].y)) - b.s.y; if (low > 40 * z && Math.abs(now.a) < .85) { S0.how = 'stand'; S0.t = 0; S0.n = 0; b.felt = null; plant(b); if (now.vy > 90) say('step', b.s.x, .5, .7); return; } }
  if (grip < 0 && (v < 70 && S0.t > .25 && (S0.still += h) > .25 || on.length && up < 14 * z)) fall(b, S0);
}
// falling and lying: hands go out to where the ground comes from, the chin goes in. Then it catches its breath
function lying9(b, S0, now, z, g, m, h, grip) {
  if (b.pose == 'sit' && !b.belt && S0.t > .3) { const c = b.tc.find(c => c.wheels || c.t == 'boat' || c.t == 'chair'); if (c) { buckle(b, c); return; } } const fast = Math.hypot(now.vx, now.vy) > 120, sk = skillOf(b);
  if (fast && S0.t < 1.1 && b.n.y < FLOOR - 26 * z) { tense(b, .035 * m); const d = b.fell?.d || Math.sign(now.vx) || b.face; if (S0.t > .22 - sk.react * .16) for (const i of [0, 1]) if (!b.parts[3 + i * 2].cut && !b.parts[4 + i * 2].cut && !b.grip) { own(b.e[i], [b.n, b.c], b.n.x + d * 16 * z, b.n.y + 14 * z, .05, 6 * g, g); own(b.a[i], [b.e[i], b.n], b.n.x + d * (30 + i * 5) * z, b.n.y + (34 + i * 4) * z, .06, 6 * g, g); } } else dangle(b, z, g, m * .5);
  S0.still = Math.hypot(now.vx, now.vy) < 55 ? S0.still + h : 0; if (grip < 0 && S0.still > (S0.wait || .4) && S0.t > .5) { S0.how = 'up'; S0.t = 0; S0.x = b.s.x; S0.side = Math.sign(b.h.x - b.s.x) || 1; b.face = S0.side; S0.from = b.pts.slice(0, 12).map(p => [p.x - b.s.x, p.y]); S0.gy = Math.max(b.s.y, b.f[0].y, b.f[1].y); const q = ray(b.s.x, b.s.y - 4, 0, 1, 60 * z, b); if (q.t < 60 * z) S0.gy = q.y - b.f[0].r; }
}
