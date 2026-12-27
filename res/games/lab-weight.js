// What weight does to somebody: whoever has something or somebody on top feels how heavy it is, says so with the face, pushes, runs out of breath
// under too much of it, and breaks under far too much. Whoever stands on somebody else notices as well. One unit of weight in here is three kilograms.
'use strict';
const KG = 3, kilos = b => weight(b) * KG, kilosOf = b => { const k = kilos(b); return k < 10 ? (Math.round(k * 10) / 10).toLocaleString('en') + ' kg' : Math.round(k).toLocaleString('en') + ' kg'; };
// each touch from above is written down as it happens: who, on which part, how many points of it
function pressed(b, i, o, x) { const m = b.under9 ||= new Map(); let e = m.get(o); if (!e) m.set(o, e = { t: T, n: 0, i, x, s: T }); if (e.t != T) { if (T - e.t > .25) e.s = T; e.t = T; e.n = 0; } e.n++; e.i = i; e.x = x; }
const carried = b => (b.top9 && T - b.topT < .3 ? b.top9 : 0) + weight(b), onFloor = o => { let n = 0; for (const p of o.pts) if (T - (p.on ?? -9) < .05) n++; return n; };
// adds up ten times a second. How much of them rests on you: what stands on the floor beside you doesn't
function weighing(b) { let L = 0, most = 0, by = null; if (b.under9) for (const [o, e] of b.under9) { if (o.off || T - e.t > .12) { if (o.off || T - e.t > .3) b.under9.delete(o); continue; } if (o.id == b.grip || b.id == o.grip || o.scen || o.id == b.strap) continue; const m2 = o.under9?.get(b); if (m2 && T - m2.t < .12 && (o.c ? o.c.y : mid(o)[1]) > b.c.y) continue; /* tangled up: only the upper one rests on the other */ if ((o.c ? o.c.y : mid(o)[1]) > b.c.y - 9 * KINDS[b.kind].k * b.size) continue; /* beside, not on top */ e.real = T; let w = carried(o) * e.n / (e.n + onFloor(o)); if (held && held.p.b == o) w *= .3; L += w; if (w > most) { most = w; by = o; b.press9 = e; } } b.top9 = L * grav / GRAV; b.topT = T; b.by9 = by; return b.top9; }
function burden(b, h) {
  if ((b.wait9 = (b.wait9 || 0) - h) > 0) return; const dt = .1; b.wait9 = dt; const o = b.org, K0 = KINDS[b.kind], L = weighing(b), own9 = weight(b), r = L / own9, on = b.by9, tough = Math.sqrt(K0.tough || 1) * (o.drug.iron > 0 ? 4 : 1), u = r / tough; b.strain9 = lerp(b.strain9 || 0, clamp(u / 1.6, 0, 1), .3); b.scare9 = 0; if (u < .035 || !on) { relief(b); return; }
  const i = b.press9.i, k = b.parts[i], live9 = awake(b), soft = !K0.dry && !K0.metal; b.loadT = Math.min(3, (b.loadT || 0) + dt); b.worst9 = Math.max(b.worst9 || 0, u); b.last9b = on; if (live9) b.eyeT9 = [...(on.h ? [on.h.x, on.h.y] : mid(on)), T + .4];
  // far too much: the breath goes first, then the bones, one after the other
  if (soft && !o.end && u > 1.4) { if (i < 3) o.ox = Math.max(0, o.ox - dt * (.2 + Math.min(.5, (u - 1.4) * .13))); o.pain = Math.min(2, Math.max(o.pain, Math.min(1.6, .3 + (u - 1.4) * .35))); k.bruise = Math.min(1, (k.bruise || 0) + dt * (u - 1.2) * .05); if (o.ox < .05) o.why = 'crush'; }
  if (u > 2.4 && k && !k.off) { k.crush9 = (k.crush9 || 0) + dt * Math.min(2.5, (u - 2.4) * .5); if (k.crush9 > 1) { k.crush9 = .35; if (!k.broken) { snap9(b, i); if (i < 3 && soft) o.bleedIn = Math.min(.05, (o.bleedIn || 0) + .008); } else if (u > 7) hurt(b, i, 'blunt', Math.min(1.3, .3 + u * .04), k.p.x, k.p.y); if (b.off) return; } }
  if (!live9) return; const first = b.loadT <= dt * 1.5; b.scare9 = u > 1.3 ? clamp(.35 + (u - 1.3) * .3, 0, 1) : on.parts && moodOf(on) ? .5 : 0;
  if (first && u > .08) say1(b, u > .8 ? 'groan' : 'ouch', clamp(.2 + u * .3, .2, .8)); else if (Math.random() < dt * clamp(u * .5, 0, .7)) say1(b, u > 1.6 ? 'gasp' : u > .6 ? 'groan' : 'ouch', clamp(.25 + u * .15, .25, .7));
  if (b.belt || b.strap || b.you || wildOf(b) && u < .2) return; shoving(b, on, u, dt);
}
// Getting it off: both hands go against it, and every few moments a real heave. What it can move depends on its strength against that weight, and it tires
function shoving(b, on, u, dt) {
  const str = (KINDS[b.kind].str || 1) * (b.org.drug.strong > 0 ? 3 : 1) * clamp(1.2 - b.org.pain * .35, .35, 1) * (b.org.ox * .6 + .4), can = str * weight(b) * 1.15, m = weight(on); if (on.anchor) return; b.heave9 = (b.heave9 ?? rnd(.7, 1.5)) - dt; if (b.heave9 > 0 || b.loadT < 1.5) return; const tired = Math.min(.5, (b.heaves = (b.heaves || 0) + 1) * .07); b.heave9 = rnd(1.1, 2) + tired * 2;
  const f = clamp(can / m, 0, 1.6) * (1 - tired), v = (f > .75 ? 3.1 : 1.5) * Math.min(1, f), low = b.n.y > b.s.y - 30 * b.size * KINDS[b.kind].k; if (v < .12) { say1(b, 'groan', .5); return; } const x = mid(on)[0], way = Math.sign(x - (low ? b.press9.x : b.c.x)) || pick([-1, 1]); for (const p of on.pts) if (!p.pin) { p.py += v; p.px -= way * v * .75; } const back = Math.min(1.2, v * m / weight(b) * .35); for (const p of b.pts) if (!p.pin) { p.py -= back; p.px += way * back * .3; }
  say1(b, 'groan', .6); if (on.bal && on.bal.how == 'stand' && f > .55) fall(on, on.bal); if (f > .75) find('offme');
}
function relief(b) { if (!(b.loadT > 0)) return; const was = b.loadT, on = b.last9b; b.loadT -= .25; if (b.loadT > 0) return; b.loadT = 0; b.heaves = 0; if (was > 0 && awake(b)) { if ((b.worst9 || 0) > .5) { b.phew = T; say1(b, 'gasp', .5); } if (on && on.parts && !on.off && (b.worst9 || 0) > .5 && on.bal?.how == 'stand') provoked(b, on); } b.worst9 = 0; b.last9b = null; }
// ---- and the one on top ----
// Looks down, is startled, and steps off after a moment, unless this is who they are fighting
function standsOn(b, h) {
  if ((b.look9 = (b.look9 || 0) - h) > 0) return; b.look9 = .12; let on = null; for (const c of b.last || []) if (c.parts && c != b) { const e = c.under9?.get(b); if (e && T - (e.real ?? -9) < .25) on = c; }
  if (!on) { b.over9 = Math.max(0, (b.over9 || 0) - .12); if (!b.over9) b.off9 = 0; return; } b.over9 = (b.over9 || 0) + .12; const live9 = alive1(on), foe = foeOf(b, on) || b.mad == on.id; if (b.over9 > .3) b.eyeT9 = [on.h.x, on.h.y, T + .5];
  if (foe) { if (b.over9 > .8 && T - (b.phew || -9) > 3) b.phew = T; return; }   // pleased with itself
  if (b.over9 > .3 && !b.sorry9) { b.sorry9 = 1; if (!on.you) say1(b, 'gasp', .35); b.scareT = T + (live9 ? .6 : 1.1); b.off9T = T + rnd(.8, 2.2); }
  if (!live9 || b.belt || b.strap || b.you || b.order9 || b.pose && b.pose != 'stand' || !b.bal || b.bal.how != 'stand') return; if (T > b.off9T) b.off9 ||= Math.sign(b.s.x - on.c.x) || b.face;
}
// what fear, a look and stepping aside get from here
const dreadOf9 = b => Math.max(b.scare9 || 0, b.scareT > T ? .6 : 0), stepOff = b => { if (!b.off9) { b.sorry9 = 0; return 0; } return b.off9; };
// how much a blow from one body to another counts: a light one hardly moves a heavy one, a heavy one a light one all the more
const heft9 = (o, b) => clamp((weight(o) / weight(b)) ** .4, .4, 2);
