// Over it, onto it, under it: jumping, vaulting, climbing and sliding in Peek-a-boo.
// `Reach` only looks at the world, so it can be tested without a picture. CLIMB below it moves you and says where your hands are.
'use strict';
const Reach = {
  step: .32, waist: 1.36, up: 2.68, air: 2.15,   // what a step takes, what one hand gets you over, how high you reach from the floor and in the air
  // the top of whatever stands at a point, from the height `y` on. Null if there is no room for you above it within reach
  top(W, x, z, y, most, room = 1.05) { let t = y; for (let i = 0; i < 12; i++) { if (!W.hit(x, t + .02, z, .1, room)) return t; const n = W.top(x, z); if (W.last[W.at + 7] == 3) return null; t = n > t + .001 ? n : t + .05; if (t - y > most) return null; } return null; },
  // what is in front of a body: { up, a: how far to its edge, b: how far to its other side, top, land: the floor there }, or null
  find(W, b, dx, dz, far, most) {
    let a = 0, top = 0; for (let s = b.r * .6; s <= far; s += .06) { const x = b.x + dx * s, z = b.z + dz * s; if (!W.hit(x, b.y + Reach.step, z, .06, 1.3)) continue; top = Reach.top(W, x, z, b.y, most); if (top == null) return null; if (top - b.y < Reach.step) continue; a = s; break; }
    if (!a) return null; const o = { up: top - b.y, a, top, b: 0, land: 0 };
    // up needs air above you too, not a ceiling
    if (W.hit(b.x, b.y + .3, b.z, b.r * .7, Math.max(1, o.up + .75))) return null;
    let hi = top; for (let s = a + .06; s < a + 2.1; s += .08) { const x = b.x + dx * s, z = b.z + dz * s, t = Reach.top(W, x, z, top - .3, .85, .8); if (t == null || t > top + .5) break; if (t > hi) hi = t; const f = W.floor(x, top + .1, z, 9); if (f < top - .32) { o.b = s; o.land = f; break; } } o.hi = hi; return o;
  },
  // over it in one go: not too high, not too deep, with room to land. Or onto it, standing or crouching
  how(W, b, dx, dz, o, run) {
    if (o.b && o.hi - b.y <= Reach.waist && o.b - o.a < (run ? 1.75 : 1.05)) { const s = o.b + b.r + .12, x = b.x + dx * s, z = b.z + dz * s; if (o.top - o.land < 2.2 && !W.hit(x, o.land + .03, z, b.r * .9, 1.1) && !W.hit(b.x + dx * (o.a + o.b) / 2, o.hi + .04, b.z + dz * (o.a + o.b) / 2, .2, .8)) return { k: 'over', x, z, y: o.land }; }
    for (const s of [o.a + b.r + .04, o.a + b.r * .6, o.a + .06]) { const x = b.x + dx * s, z = b.z + dz * s, y = Math.max(o.top, Reach.top(W, x, z, o.top - .02, .3) ?? 99); if (y > 98 || W.hit(x, y + .03, z, b.r * .95, 1.12)) continue; return { k: 'onto', x, z, y, low: !!W.hit(x, y + .03, z, b.r * .95, 1.68) }; } return null;
  } };
const CLIMB = (() => {
  let c = null, air = 0, dip = 0, dipV = 0, tilt = 0, nod = 0, sl = null, was = 0, told = 0, look9 = 1, hints = null; const ease = t => t * t * (3 - 2 * t), part = (t, a, b) => ease(Math.max(0, Math.min(1, (t - a) / (b - a))));
  const able = () => !!P && !P.dead && !MECH.seat && !flying() && !OUT.hidden && !P.decoy && !CHEAT.fly && !DIG.on && !PACK.on;
  const inside = (x, z) => x > .75 && z > .75 && x < F.W - .75 && z < F.D - .75;   // the fence round a place is its end
  const way1 = () => { const f = (key.KeyW || key.ArrowUp ? 1 : 0) - (key.KeyS || key.ArrowDown ? 1 : 0), s = (key.KeyD || key.ArrowRight ? 1 : 0) - (key.KeyA || key.ArrowLeft ? 1 : 0), r = right(camY), x = -Math.sin(camY) * f + r[0] * s, z = -Math.cos(camY) * f + r[2] * s, l = Math.hypot(x, z); return l ? [x / l, z / l, 1] : [-Math.sin(camY), -Math.cos(camY), 0]; };
  function start(o, h, d, v) {
    const over = h.k == 'over', arms1 = P.body ? effects(P.body).hands : 1, far = Math.hypot(h.x - P.x, h.z - P.z), high = o.up > Reach.waist, T9 = over ? clamp(far / clamp(v, 3, 4.7), .42, .85) : (high ? .85 + (o.up - Reach.waist) * .3 : .34 + o.up * .22) * arms1;
    c = { ...h, over, high, t: 0, T: T9, x0: P.x, y0: P.y, z0: P.z, d, v: over ? Math.max(v, 2.6) : 1.2, top: over ? o.hi : h.y, a: o.a / far, far, b: over ? o.b / far : 1, edge: [P.x + d[0] * o.a, P.z + d[1] * o.a], up: o.up, side: Math.random() < .5 ? 1 : -1 };
    ads = false; P.load > 0 && (P.load = 0); sl = null; P.vx = P.vz = P.vy = 0; air = 0; const f = high ? .55 : .4; K.play('cloth', { v: .5 }); K.play(over ? 'foot' : 'step', { v: f }); noise([P.x, P.z], over ? 6 : high ? 5 : 4);
  }
  // Space: over or onto what is in front of you, or else a jump
  function press(mid) {
    if (!able() || c) return; const legs = P.body ? effects(P.body).run : true; if (HAUL.got) return mid || say('Not with a crate in your arms', 1.8); const [dx, dz, go] = way1(), v = Math.hypot(P.vx, P.vz), o = Reach.find(W, P, dx, dz, mid ? .75 : P.run ? 1.35 : .95, mid ? Reach.air : Reach.up), h0 = o && Reach.how(W, P, dx, dz, o, P.run), h = h0 && inside(h0.x, h0.z) ? h0 : null;
    if (h && hints > 0) { hints = 0; store('boo-climb', 3); }
    if (h && (go || !mid) && (legs || o.up < 1)) return start(o, h, [dx, dz], v); if (mid || !P.ground) return; if (!legs) return told++ < 2 && say('Not with these legs', 1.6);
    if (W.hit(P.x, P.y + .3, P.z, P.r * .8, 1.75)) return; P.vy = 4.35; P.ground = false; air = .001; sl = null; K.play('cloth', { v: .35 }); K.play('step', { v: .3, p: 1.1 }); noise([P.x, P.z], 4);
  }
  // running and then down: you slide, and are low at once
  function slide() { if (!able() || c || sl || !P.ground || !P.run || HAUL.got || Math.hypot(P.vx, P.vz) < 3.6) return; const v = Math.hypot(P.vx, P.vz); sl = { t: 0, x: P.vx / v, z: P.vz / v, v: 6.1 }; K.play('cloth', { v: .7, p: .8 }); K.play('foot', { v: .35, p: .7 }); noise([P.x, P.z], 8); }
  function fell(v) {   // coming down: knees first, then noise, and from high up it hurts
    dipV -= Math.min(2.6, v * .28); K.play('foot', { v: Math.min(.9, .2 + v * .05), p: .9 }); K.play('cloth', { v: Math.min(.6, v * .06) }); noise([P.x, P.z], Math.min(14, 3 + v)); if (v < 11.3 || CHEAT.god || CHEATS.safe) return;
    const d = (v - 10.5) * 9; if (P.body) { for (const k of ['legl', 'legr']) { const g = P.body[k]; g.hp = Math.max(0, g.hp - d * .5); } if (v > 14.2 && !P.body.legl.broken) { P.body[c?.side > 0 ? 'legl' : 'legr'].broken = 1; K.play('bone', { v: .8 }); } P.body.pain = Math.min(1, P.body.pain + d / 90); P.hp = left(); } else P.hp = Math.max(1, P.hp - d); hurtT = .6; K.play('hurt', { v: .7 });
  }
  // the whole move is one curve from where you were to where you end up, so nothing can catch on the way
  function step(dt) {
    dipV += (-dip * 190 - dipV * 19) * dt; dip += dipV * dt; tilt += ((c ? c.over ? c.side * .11 * Math.sin(Math.PI * Math.min(1, c.t / c.T)) : 0 : sl ? -.07 : 0) - tilt) * Math.min(1, dt * 11);
    if (sl) { sl.t += dt; sl.v *= Math.exp(-dt * 1.15); P.vx = sl.x * sl.v; P.vz = sl.z * sl.v; if (sl.t > .95 || sl.v < 2.2 || !P.ground && sl.t > .1 || P.wall || !key.KeyC && sl.t > .28 || !able()) sl = null; }
    if (!c) nod += -nod * Math.min(1, dt * 9); if (!c) return false; if (!able()) { c = null; return false; } c.t += dt; const t = Math.min(1, c.t / c.T); let s, y;
    if (c.over) { s = t; const rise = part(t, 0, Math.max(.16, c.a * .95)), fall = part(t, Math.min(.86, c.b * .92), 1), u = c.top + .05; y = c.y0 + (u - c.y0) * rise; y += (Math.max(c.y, u - .75) - u) * fall; }
    else if (c.high) { const hang = Math.max(c.y0, c.y - 1.92), mid = Math.max(hang, c.y - .78), near = Math.max(0, c.a - .34 / c.far); s = near * part(t, 0, .24) + (1 - near) * part(t, .62, 1); y = lerp(lerp(lerp(c.y0, hang, part(t, .05, .24)), mid, part(t, .3, .68)), c.y, part(t, .62, .97)) - Math.sin(Math.PI * part(t, .2, .36)) * .05; }
    else { s = part(t, .2, 1); y = c.y0 + (c.y + .02 - c.y0) * part(t, .04, .72); }
    P.x = lerp(c.x0, c.x, s); P.z = lerp(c.z0, c.z, s); P.y = y; P.vy = 0; P.lift = 0; P.go = Math.min(1, P.go + dt * 3) * .6; P.run = c.over; const low = c.over ? Math.sin(Math.PI * t) * .85 : c.high ? Math.sin(Math.PI * part(t, .3, 1)) * .75 : Math.sin(Math.PI * t) * .4; P.low += (Math.max(low, c.low ? t : 0) - P.low) * Math.min(1, dt * 14); P.eye = lerp(1.62, c.over ? .7 : 1.02, P.low); nod += ((c.over ? .2 : c.high ? -.14 + .5 * part(t, .3, .6) : .16) * Math.sin(Math.PI * Math.min(1, t * 1.05)) - nod) * Math.min(1, dt * 13); P.h = lerp(1.7, 1.15, P.low);
    if (!c.told && t > (c.high ? .6 : .45)) { c.told = 1; K.play(c.high ? 'cloth' : 'foot', { v: .4 }); }
    if (t >= 1) { const o = c; c = null; P.ground = true; P.vx = o.d[0] * o.v; P.vz = o.d[1] * o.v; if (o.over) { P.ground = false; P.vy = -1.2; air = .2; } else { K.play('step', { v: .35 }); dipV -= .5; } stuck(); } return true;
  }
  // never left inside anything
  function stuck() { for (let i = 0; i < 12 && W.hit(P.x, P.y + .03, P.z, P.r, 1.1); i++) P.y += .06; }
  function after(dt) { hints ??= 3 - (store('boo-climb') || 0); if (c) return; if (P.y > .4 || !P.ground) { P.x = clamp(P.x, .5, F.W - .5); P.z = clamp(P.z, .5, F.D - .5); } if (P.landed) { const v = P.landed; if (was) fell(v); P.landed = 0; } if (P.ground) { air = 0; was = 0; if (hints > 0 && (look9 -= dt) < 0 && RUN && T > 3) { look9 = .5; const [dx, dz, go] = way1(), o = go && able() && !HAUL.got && Reach.find(W, P, dx, dz, .95, Reach.up), h = o && Reach.how(W, P, dx, dz, o, false); if (h && inside(h.x, h.z)) { hints--; look9 = 25; store('boo-climb', 3 - hints); say(K.keyName('jump') + (h.k == 'over' ? ' gets you over it' : ' gets you up there'), 2.6); } } } else { air += dt; was = 1; if (key.Space && key.KeyW && P.vy < 2.5 && air > .06) press(true); } }
  // where your hands go: `one` is the left hand on the edge while the right keeps the gun, `both` holds on with two
  const turn = (d, m, tip) => QT.mul(QT.basis([0, m, 0], [-m * -d[1], 0, -m * d[0]]), QT.ax(1, 0, 0, tip));
  function hands() {
    if (!c) return null; const t = c.t / c.T, r = [-c.d[1], c.d[0]], at = (side, on, up) => [c.edge[0] + c.d[0] * on + r[0] * side, c.top + up, c.edge[1] + c.d[1] * on + r[1] * side];
    if (c.high) { const k = part(t, 0, .16) * (1 - part(t, .86, 1)), n = part(t, .5, .72), q = lerp(.42, -.12, n), w = c.y0 + c.up; return { both: k, p: [at(-.23, .045, .03), at(.23, .045, .03)].map(p => [p[0], w + .03, p[2]]), q: [turn(c.d, -1, q), turn(c.d, 1, q)], c: lerp(.62, .34, n) }; }
    const k = part(t, .02, c.over ? Math.max(.14, c.a * .8) : .2) * (1 - part(t, c.over ? .6 : .62, c.over ? .82 : .9)); return { one: k, p: at(c.over ? -.3 : -.26, c.over ? .16 : .07, .035), q: turn(c.d, -1, -.05), c: .3 };
  }
  // your own legs, seen when they go first: stretched out in a slide, swung past it in a vault
  let legK = 0; function legs(e) {
    const on = sl || c?.over; legK = on ? Math.min(1, legK + .14) : Math.max(0, legK - .16); if (legK <= 0 || !SUIT.on || P.dead) return; if (on) legs.d = sl ? [sl.x, sl.z] : c.d; const d = legs.d, r = [-d[1], d[0]], q = QT.yaw(Math.atan2(-d[0], -d[1])), v = c?.over || legs.v && !sl, k = ease(legK); legs.v = v; const t = c ? Math.min(1, c.t / c.T) : v ? 1 : .5, w = v ? Math.sin(Math.PI * t) : 1;
    const at = (f, s, y) => [e[0] + d[0] * f + r[0] * s, e[1] + y, e[2] + d[1] * f + r[1] * s], mix = (a, b, n) => a.map((x, i) => x + (b[i] - x) * n), h = v ? at(.02, .1, -.66) : at(.3, .03, -.64), up = v ? .35 : 1.05, S = { hips: [h, QT.mul(q, QT.ax(1, 0, 0, up))], side: [r[0], 0, r[1]], leg: {} };
    for (const m of [-1, 1]) { const hip = V.add(h, S.side, m * .095), P3 = v ? m > 0 ? [at(.5, .3, -.6), at(.93, .36, -.62)] : [at(.42, .1, -.66), at(.8, .2, -.76)] : m < 0 ? [at(.74, -.17, -.5), at(1.17, -.2, -.67)] : [at(.7, .14, -.4), at(.84, 0, -.73)], rest1 = [at(.12, m * .1, -1.1), at(-.05, m * .1, -1.5)], n = v ? k * ease(Math.min(1, w * 1.5)) : k; S.leg[m] = { hip, knee: mix(rest1[0], P3[0], n), foot: mix(rest1[1], P3[1], n), q: QT.mul(QT.mul(q, QT.yaw(m * -.12)), QT.ax(1, 0, 0, (v ? .55 : m < 0 ? .85 : .25) * n)) }; }
    SUIT.legs(S, lookNow());
  }
  return { press, slide, step, after, hands, clear() { c = sl = null; air = dip = dipV = tilt = nod = was = 0; }, get on() { return !!c; }, get both() { return !!c && c.high; }, get sliding() { return !!sl; }, get dip() { return dip; }, get tilt() { return tilt; }, get nod() { return nod; }, legs, inside, get now() { return c; }, get air() { return air; } };
})();
