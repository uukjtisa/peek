// How you move in the arena, and what everything bumps into. Nothing here draws, so it can be tested by itself.
// Speed is the point: whatever you do well keeps it (hops, wall-runs, climbs), and most of it adds some.
'use strict';
const topAt = (s, i, x, z) => { const k = s[i + 6]; if (!k) return s[i + 4]; const f = k == 1 ? (x - s[i]) / (s[i + 3] - s[i]) : k == 2 ? (s[i + 3] - x) / (s[i + 3] - s[i]) : k == 3 ? (z - s[i + 2]) / (s[i + 5] - s[i + 2]) : (s[i + 5] - z) / (s[i + 5] - s[i + 2]); return s[i + 1] + (s[i + 4] - s[i + 1]) * Math.min(1, Math.max(0, f)); };
// The solid things of all loaded rooms: eight numbers each (corner, corner, which way a ramp goes, kind). `extra` are the ones that move
function Solids() {
  const rooms = new Map(), B = 4, W = { rooms, extra: [], last: null,
    add(key, s, X, Z, w, d) { const nx = Math.ceil(w / B), nz = Math.ceil(d / B), cells = Array.from({ length: nx * nz }, () => []); for (let i = 0; i < s.length; i += 8) for (let z = Math.max(0, Math.floor((s[i + 2] - Z - 1) / B)); z <= Math.min(nz - 1, Math.floor((s[i + 5] - Z + 1) / B)); z++) for (let x = Math.max(0, Math.floor((s[i] - X - 1) / B)); x <= Math.min(nx - 1, Math.floor((s[i + 3] - X + 1) / B)); x++) cells[x + z * nx].push(i); rooms.set(key, { s, X, Z, w, d, nx, nz, cells }); },
    drop(key) { rooms.delete(key); },
    // the first solid thing a standing body touches: [list, where in it] or null
    hit(x, y, z, r, h) {
      for (const e of W.extra) if (x + r > e[0] && x - r < e[3] && z + r > e[2] && z - r < e[5] && y + h > e[1] && y < e[4]) { W.last = e; W.at = 0; return e; }
      for (const o of rooms.values()) { if (x + r < o.X || z + r < o.Z || x - r > o.X + o.w || z - r > o.Z + o.d) continue; const cx = Math.min(o.nx - 1, Math.max(0, Math.floor((x - o.X) / B))), cz = Math.min(o.nz - 1, Math.max(0, Math.floor((z - o.Z) / B))), s = o.s; for (const i of o.cells[cx + cz * o.nx]) if (x + r > s[i] && x - r < s[i + 3] && z + r > s[i + 2] && z - r < s[i + 5] && y + h > s[i + 1] && y < s[i + 4] && (!s[i + 6] || y < topAt(s, i, x, z))) { W.last = s; W.at = i; return s; } }
      return null;
    },
    top(x, z) { return topAt(W.last, W.at, x, z); }, bottom() { return W.last[W.at + 1]; },
    // how high the floor is under a point, looking down from y
    floor(x, y, z, deep = 60) { let b = -deep + y; const see = (s, i) => { if (x < s[i] || x > s[i + 3] || z < s[i + 2] || z > s[i + 5] || s[i + 7] == 3) return; const t = topAt(s, i, x, z); if (t <= y + .3 && t > b) b = t; }; for (const e of W.extra) see(e, 0); for (const o of rooms.values()) { if (x < o.X || z < o.Z || x >= o.X + o.w || z >= o.Z + o.d) continue; for (const i of o.cells[Math.floor((x - o.X) / B) + Math.floor((z - o.Z) / B) * o.nx]) see(o.s, i); } return b; },
    // a straight line through the world: how far it gets, and the way the wall there faces
    ray(o, d, far, skip) {
      let t = far, n = null; const one = (s, i) => {
        if (skip == s) return; let a = 0, b = t, k = -1, sg = 0; for (let q = 0; q < 3; q++) { const lo = s[i + q], hi = s[i + 3 + q], dq = d[q], p = o[q]; if (Math.abs(dq) < 1e-7) { if (p < lo || p > hi) return; continue; } let u = (lo - p) / dq, v = (hi - p) / dq; if (u > v) { const w = u; u = v; v = w; } if (u > a) { a = u; k = q; sg = -Math.sign(dq); } if (v < b) b = v; if (a > b) return; }
        const r = s[i + 6]; if (r) { const ax = r < 3 ? 0 : 2, up = r == 1 || r == 3 ? 1 : -1, len = s[i + 3 + ax] - s[i + ax], hh = s[i + 4] - s[i + 1], m = hh / len * up, base = up > 0 ? s[i + ax] : s[i + 3 + ax], f = o[1] - s[i + 1] - (o[ax] - base) * m, g = d[1] - d[ax] * m, l = Math.hypot(1, m); if (f + g * a > 0) { if (g >= 0) return; const w = -f / g; if (w > b || w >= t) return; t = w; n = [0, 1 / l, 0]; n[ax] = -m / l; return; } }
        if (a < t && k >= 0) { t = a; n = [0, 0, 0]; n[k] = sg; } };
      for (const e of W.extra) one(e, 0); for (const r of rooms.values()) { const x1 = o[0] + d[0] * t, z1 = o[2] + d[2] * t; if (Math.max(o[0], x1) < r.X - 1 || Math.min(o[0], x1) > r.X + r.w + 1 || Math.max(o[2], z1) < r.Z - 1 || Math.min(o[2], z1) > r.Z + r.d + 1) continue; for (let i = 0; i < r.s.length; i += 8) one(r.s, i); } return { t, n };
    } };
  return W;
}
// Any body, moved by its speed: along the floor, up small steps, down slopes, against walls. `b.wall` says what stopped it
function shift(W, b, dt, step = .74) {
  const was = b.ground; b.ground = false; b.wall = null; const go = Math.hypot(b.vx, b.vz) * dt, n = Math.max(1, Math.ceil(go / .32)), h = dt / n;
  for (let i = 0; i < n; i++) for (const a of ['x', 'z']) {
    const v = b['v' + a]; if (!v) continue; const u = b[a] + v * h, x = a == 'x' ? u : b.x, z = a == 'z' ? u : b.z; if (!W.hit(x, b.y + .03, z, b.r, b.h)) { b[a] = u; continue; }
    const t = W.top(x, z), up = t - b.y, s = W.last, q = W.at; if (up < step && b.vy < 4 && !W.hit(x, t + .02, z, b.r, b.h)) { if (!s[q + 6]) b.lift = (b.lift || 0) + Math.max(0, up); b.y = t; b[a] = u; b.ground = true; continue; } b.wall = { a, s: Math.sign(v), top: t, v }; b['v' + a] = 0;
  }
  const y = b.y + b.vy * dt; let s = b.vy < -20 ? null : W.hit(b.x, y, b.z, b.r, b.h); if (b.vy < -20) { const f = W.floor(b.x, b.y, b.z); if (y < f) { s = 1; W.last = [0, 0, 0, 0, f, 0, 0, 0]; W.at = 0; } else s = W.hit(b.x, y, b.z, b.r, b.h); }
  b.slope = null; b.on = null;
  if (s) { if (b.vy <= 0) { const t = W.top(b.x, b.z); if (t - b.y < 1.2) { if (b.vy < -(b.soft || 9)) b.landed = -b.vy; b.y = t; b.ground = true; if (W.last[W.at + 6]) b.slope = W.last.slice(W.at, W.at + 7); b.on = W.last; } b.vy = 0; } else { b.y = Math.max(b.y, W.bottom() - b.h - .01); b.vy = 0; } }
  else { // stay on a slope going down, but fly off one that ends
    const f = was && b.vy <= 0 && b.vy > -6 ? W.floor(b.x, b.y, b.z, 2) : -99; if (f > b.y - .62 && f > -90 && !(b.climbV > 2.4) && !(f < b.y - .1 && W.hit(b.x, f + .03, b.z, b.r, b.h))) {   // not into the thing whose edge you stand on
      b.y = f; b.ground = true; b.vy = 0; if (W.hit(b.x, f - .05, b.z, b.r, .2)) { if (W.last[W.at + 6]) b.slope = W.last.slice(W.at, W.at + 7); b.on = W.last; } } else b.y = y; }
  // past the high end of a ramp with nothing beyond it: the climb becomes a flight
  if (b.slope && b.climbV > 2.4) { const q = b.slope; if ((b.x < q[0] || b.x > q[3] || b.z < q[2] || b.z > q[5]) && W.floor(b.x, b.y, b.z, 3) < b.y - .62) { b.vy = Math.min(16, b.climbV * 1.15); b.ground = false; b.slope = null; b.climbV = 0; } }
  if (b.slope) { const q = b.slope, k = q[6], m = (q[4] - q[1]) / (k < 3 ? q[3] - q[0] : q[5] - q[2]); b.sx = k == 1 ? m : k == 2 ? -m : 0; b.sz = k == 3 ? m : k == 4 ? -m : 0; b.climbV = b.vx * b.sx + b.vz * b.sz; } else { if (was && !b.ground && b.climbV > 2.4 && b.vy <= 0) b.vy = Math.min(16, b.climbV * .95); b.climbV = 0; b.sx = b.sz = 0; }
}
const MOVE = { run: 10.5, jump: 8.9, g: 24, dash: 25, dashes: 2, dashBack: 1.5, airs: 1, wallTime: 1.7, wallTop: 16.5, slideTop: 18, cap: 38, slam: 1, climb: 1, rub: .5 };   // all of it, as it is once you have earned everything; fit() in arena-ups.js gives you your share
const mover = (x, y, z) => ({ x, y, z, vx: 0, vy: 0, vz: 0, r: .38, h: 1.75, eye: 1.6, lift: 0, ground: false, coy: 0, buf: 0, air: 1, dash: 2, go: 0, slide: false, slideT: 0, wr: null, wrT: 0, wrBack: 0, climb: null, hook: null, k: { ...MOVE } });
// One step of you. I: { f, s: forward and side, yaw, pitch, jump: just pressed, slide: held, slideNew: just pressed, dash, hook: just pressed, hold: hook still held }. ev(name, value) tells what happened
function you(P, I, dt, W, ev = () => {}) {
  const k = P.k, sy = Math.sin(I.yaw), cy = Math.cos(I.yaw), l = Math.hypot(I.f, I.s), wx = l ? (-sy * I.f + cy * I.s) / l : 0, wz = l ? (-cy * I.f - sy * I.s) / l : 0; let sp = Math.hypot(P.vx, P.vz); P.buf = I.jump ? .14 : P.buf - dt; P.wrBack -= dt; P.slideT -= dt; P.dash = Math.min(k.dashes, P.dash + dt / k.dashBack);
  if (P.climb) {   // over a ledge: up, then on with the speed you came with
    const c = P.climb; P.y += Math.max(11, c.v * .9) * dt; c.t -= dt; if (P.y >= c.top + .02 || c.t < 0) { P.climb = null; if (!W.hit(P.x, Math.max(P.y, c.top + .02), P.z, P.r * .9, 1)) P.y = Math.max(P.y, c.top + .02); P.vx = c.vx; P.vz = c.vz; P.vy = 1.5; P.air = k.airs; } else { P.vx = P.vz = P.vy = 0; if (P.buf > 0) { P.climb = null; P.vx = c.vx; P.vz = c.vz; P.vy = k.jump; P.buf = 0; ev('jump'); } else return; } }
  if (P.go > 0) { P.go -= dt; P.vx = P.gx * P.gv; P.vz = P.gz * P.gv; P.vy = Math.max(P.vy, 0) * .8; if (P.go <= 0) { const e = Math.max(P.was + 2.5, 15); P.vx = P.gx * e; P.vz = P.gz * e; } }
  else if (I.dash && P.dash >= 1) { P.dash--; P.go = .15; P.was = Math.min(sp, k.cap - 4); P.gx = l ? wx : -sy; P.gz = l ? wz : -cy; P.gv = Math.max(k.dash, sp + 7); P.wr = null; P.slide = false; ev('dash', [P.gx, P.gz]); }
  const steer = rate => { if (!l || sp < .5) return; const a = Math.atan2(P.vx, P.vz), b = Math.atan2(wx, wz), d = ((b - a + Math.PI) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2) - Math.PI; if (Math.abs(d) > 2.4) return; const c = a + Math.max(-rate * dt, Math.min(rate * dt, d)); P.vx = Math.sin(c) * sp; P.vz = Math.cos(c) * sp; };
  if (P.go <= 0) {
    if (P.wr) {   // along a wall
      const q = P.wr; P.wrT += dt; const ax = q.n[2], az = -q.n[0], s = Math.sign(P.vx * ax + P.vz * az) || 1, see = W.ray([P.x, P.y + .9, P.z], [-q.n[0], 0, -q.n[2]], 1.05), keep = see.n && Math.abs(see.n[0]) + Math.abs(see.n[2]) > .5; let v = Math.abs(P.vx * ax + P.vz * az);
      if (!keep || P.wrT > k.wallTime || (I.f <= 0 && !(wx * ax * s + wz * az * s > .2)) || v < 3.5 || P.ground || I.slideNew) { P.wr = null; P.wrBack = .22; P.wrOff = q.n; P.vy = Math.max(P.vy, 0); ev('wallend'); }
      else { v = v < k.wallTop ? Math.min(k.wallTop, v + 15 * dt) : v; P.vx = ax * s * v - q.n[0] * 1.2; P.vz = az * s * v - q.n[2] * 1.2; P.vy -= k.g * (P.wrT < .5 ? .16 : .3) * dt; P.vy = Math.max(P.vy, -3.5); P.air = k.airs; if (P.buf > 0) { P.buf = 0; P.wr = null; P.wrBack = .3; P.wrOff = q.n; P.vx = ax * s * (v + 2) + q.n[0] * 6.4; P.vz = az * s * (v + 2) + q.n[2] * 6.4; P.vy = k.jump; ev('walljump', q.n); } }
    } else if (P.ground) {
      if (P.slide) {
        if (!I.slide || sp < 4.5) { if (!W.hit(P.x, P.y + .05, P.z, P.r, 1.75)) P.slide = false; } const pull = k.g * (P.climbV > 0 ? .4 : 1.15) * dt; P.vx -= P.sx * pull; P.vz -= P.sz * pull; const f = Math.exp(-dt * (P.climbV < -1 ? .05 : k.rub)); P.vx *= f; P.vz *= f; sp = Math.hypot(P.vx, P.vz); steer(1.5);
      } else if (I.slide && (sp > 6 || P.sx || P.sz) && P.slideT <= 0) { P.slide = true; P.slideT = .55; const e = sp < k.slideTop ? Math.min(k.slideTop, sp + 5.5) / Math.max(sp, .1) : 1; P.vx *= e; P.vz *= e; ev('slide'); }
      else if (sp > k.run + .6) { const e = Math.max(k.run, sp * Math.exp(-dt * (l ? 1.9 : 7))) / sp; P.vx *= e; P.vz *= e; sp *= e; steer(6.5); }
      else { const q = Math.min(1, 12 * dt); P.vx += (wx * k.run - P.vx) * q; P.vz += (wz * k.run - P.vz) * q; }
      P.air = k.airs; P.coy = .12;
    } else {
      P.coy -= dt; if (l) { const p = P.vx * wx + P.vz * wz; if (sp < k.run) { P.vx += wx * 26 * dt; P.vz += wz * 26 * dt; } else { const add = Math.min(Math.max(0, 1.9 - p), 95 * dt); P.vx += wx * add; P.vz += wz * add; sp = Math.hypot(P.vx, P.vz); steer(1.9); } }
      // a wall beside you, and speed along it: run on it
      if (l && k.wallTime > 0 && P.wrBack <= 0 && Math.hypot(P.vx, P.vz) > 5 && P.vy < 9 && I.f > 0) for (const s of [1, -1]) { const sv = Math.hypot(P.vx, P.vz), dx = P.vz / sv * s, dz = -P.vx / sv * s, o = [P.x, P.y + .9, P.z]; let r = W.ray(o, [dx, 0, dz], .95); if (!r.n) r = W.ray(o, G2(dx + P.vx / sv * .8, dz + P.vz / sv * .8), 1.1); if (!r.n || Math.abs(r.n[1]) > .3 || W.floor(P.x, P.y, P.z, 4) > P.y - .5 || !W.ray([P.x, P.y + 1.9, P.z], [-r.n[0], 0, -r.n[2]], 1.5).n) continue; const into = -(P.vx * r.n[0] + P.vz * r.n[2]); if (into < -2.5 || into > sv * .92 || P.wrOff && P.wrT > 0 && P.wrOff[0] == r.n[0] && P.wrOff[2] == r.n[2] && P.wrBack > -.35) continue; const ax = r.n[2], az = -r.n[0], q = Math.sign(P.vx * ax + P.vz * az) || 1; P.wr = { n: r.n, side: Math.sign(cy * -r.n[0] + -sy * -r.n[2]) || 1 }; P.wrT = 0; P.vx = ax * q * sv; P.vz = az * q * sv; P.vy = Math.max(1.4, Math.min(P.vy, 4.5)); P.air = k.airs; ev('wallrun', P.wr.side); break; }
      if (I.slideNew && !P.wr && k.slam && !P.slamming && W.floor(P.x, P.y, P.z) < P.y - 1.7) { P.slamming = P.y; P.vy = -36; P.vx *= .55; P.vz *= .55; ev('slam'); }
    }
    if (P.buf > 0 && !P.wr) { if (P.coy > 0) { P.vy = k.jump + Math.max(0, P.climbV || 0) * .5; P.buf = 0; P.coy = 0; if (P.slide) { sp = Math.hypot(P.vx, P.vz); const e = Math.min(k.cap, sp + 1.6) / Math.max(sp, .1); P.vx *= e; P.vz *= e; P.slideT = Math.min(P.slideT, .12); } P.slide = false; P.ground = false; P.climbV = 0; ev('jump'); } else if (P.air > 0) { P.air--; P.buf = 0; P.vy = k.jump * .96; P.slamming = 0; if (l && sp > 1) { const e = Math.max(sp, k.run) * .72; P.vx = P.vx * .28 + wx * e; P.vz = P.vz * .28 + wz * e; const n = Math.hypot(P.vx, P.vz); if (n < sp) { P.vx *= sp / n; P.vz *= sp / n; } } ev('air'); } }
  }
  if (P.hook) { const q = P.hook, dx = q.x - P.x, dy = q.y - P.y - 1, dz = q.z - P.z, d = Math.hypot(dx, dy, dz) || 1; q.t += dt; if (!I.hold || d < 2.2 || q.t > 2.2) { P.hook = null; P.air = k.airs; if (d < 2.2) P.vy = Math.max(P.vy, 5); ev('hookend'); } else { const a = 62 * dt; P.vx += dx / d * a; P.vy += dy / d * a + k.g * dt * .82; P.vz += dz / d * a; P.slamming = 0; P.ground = false; } }
  if (!P.climb) P.vy -= k.g * dt * (P.wr ? 0 : 1); const s2 = Math.hypot(P.vx, P.vz); if (s2 > k.cap && P.go <= 0) { P.vx *= k.cap / s2; P.vz *= k.cap / s2; } P.vy = Math.max(-40, P.vy); P.h = P.slide || P.climb ? 1.05 : 1.75; const vx = P.vx, vz = P.vz, air = !P.ground; shift(W, P, dt);
  // a ledge in front, not too high: pull yourself over it without losing speed
  if (P.wall && !P.wr && P.go <= 0 && (k.climb || P.y < -.6)) { const q = P.wall, up = q.top - P.y, into = q.a == 'x' ? -sy * I.f + cy * I.s : -cy * I.f - sy * I.s; if (l && into * q.s > .25 && up > .5 && up < (air ? P.y < -.6 ? 3.3 : 2.5 : 1.35)) { const x = P.x + (q.a == 'x' ? q.s * .75 : 0), z = P.z + (q.a == 'z' ? q.s * .75 : 0); if (!W.hit(x, q.top + .05, z, P.r * .8, 1.1) && !W.hit(P.x, P.y + .3, P.z, P.r * .8, q.top + .85 - P.y)) {   /* and nothing over your head on the way up: the roof of a passage is no ledge */ P.climb = { top: q.top, t: .4, v: Math.hypot(vx, vz), vx, vz }; if (Math.hypot(vx, vz) < 6) { P.climb.vx = wx * 7; P.climb.vz = wz * 7; } P.slamming = 0; ev('climb'); } } }
  if (P.ground && P.slamming) { ev('slammed', P.slamming - P.y); P.slamming = 0; if (I.slide && l) { P.slide = true; P.slideT = .5; const e = Math.max(14, s2 + 4); P.vx = wx * e; P.vz = wz * e; } } if (P.landed) { ev('land', P.landed); P.landed = 0; } if (P.slide && !P.ground) P.slide = I.slide && P.coy > -.2; P.lift *= Math.exp(-dt * 13);
}
const G2 = (x, z) => { const l = Math.hypot(x, z) || 1; return [x / l, 0, z / l]; };
