// Every sound of Peek's games, worked out from how things really ring, crack, scrape and echo. No recordings.
// This runs beside the game (a worker), so making a sound never holds up a picture. kit.js asks for them by name.
'use strict';
const SR = 44100, TAU = Math.PI * 2, clamp = (x, a, b) => Math.min(b, Math.max(a, x)), rnd = (a = 1, b) => b === undefined ? Math.random() * a : a + Math.random() * (b - a);
const noise = n => { const a = new Float32Array(n); for (let i = 0; i < n; i++) a[i] = Math.random() * 2 - 1; return a; }, N = s => noise(s * SR | 0);
// Two-pole filters straight on samples: the shape of a room, a barrel, a chest
function filt(x, type, f, q = .7) {
  const n = x.length, y = new Float32Array(n), moving = typeof f == 'function'; let a = 0, b = 0, c = 0, d = 0, b0, b1, b2, k, al, a0;
  for (let i = 0; i < n; i++) {
    if (!i || moving && !(i & 7)) { const w = TAU * clamp(moving ? f(i / SR) : f, 10, SR * .45) / SR, s = Math.sin(w); k = Math.cos(w); al = s / (2 * q); a0 = 1 + al; if (type == 'lp') { b1 = 1 - k; b0 = b2 = b1 / 2; } else if (type == 'hp') { b1 = -1 - k; b0 = b2 = -b1 / 2; } else { b0 = al; b1 = 0; b2 = -al; } }
    const v = (b0 * x[i] + b1 * a + b2 * b + 2 * k * c - (1 - al) * d) / a0; b = a; a = x[i]; d = c; c = v; y[i] = v;
  } return y;
}
const env = (x, at, dec, pw = 1) => { for (let i = 0; i < x.length; i++) { const t = i / SR; x[i] *= (t < at ? t / at : 1) * Math.exp(-Math.pow(Math.max(0, t - at) / dec, pw)); } return x; };
const shapeBy = (x, f) => { for (let i = 0; i < x.length; i++) x[i] *= f(i / SR); return x; };
const mix = (len, ...p) => { const o = new Float32Array(len * SR | 0); for (const [a, g, at = 0] of p) { const s = at * SR | 0; for (let i = 0; i < a.length && i + s < o.length; i++) o[i + s] += a[i] * g; } return o; };
const push = (x, g) => { for (let i = 0; i < x.length; i++) x[i] = Math.tanh(x[i] * g); return x; };
const norm = (x, p = .9) => { let m = 0; for (const v of x) m = Math.max(m, Math.abs(v)); if (m) for (let i = 0; i < x.length; i++) x[i] *= p / m; const e = Math.min(400, x.length); for (let i = 0; i < e; i++) x[x.length - 1 - i] *= i / e; return x; };
// A struck body: partials that aren't whole multiples, each dying at its own speed, hit by a short burst
const ring = (len, f, parts, bend = 0) => { const n = len * SR | 0, o = new Float32Array(n); for (const [r, g, d] of parts) { const w = f * r * (1 + rnd(-.012, .012)), ph = rnd(TAU), m = Math.min(n, d * 9 * SR | 0); for (let i = 0; i < m; i++) { const t = i / SR; o[i] += Math.sin(TAU * w * t * (1 + bend * Math.exp(-t * 30)) + ph) * g * Math.exp(-t / d); } } return o; };
const drop = (len, a, b, sp, dec) => { const n = len * SR | 0, o = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / SR; ph += TAU * (b + (a - b) * Math.exp(-t * sp)) / SR; o[i] = Math.sin(ph) * Math.exp(-t / dec); } return o; };
const grains = (len, n, one, lean = 1.7) => { const p = []; for (let i = 0; i < n; i++) p.push([one(i / n), rnd(.25, 1) * Math.pow(1 - i / n, .6), Math.pow(i / n, lean) * len * .85 + rnd(.03)]); return mix(len, ...p); };
// A scrape: two surfaces catching and letting go of each other, many times a second
const scrape = (len, rate, f, q = 3) => { const n = len * SR | 0, o = new Float32Array(n); let a = 0, next = 0; for (let i = 0; i < n; i++) { if (i >= next) { a = rnd(.4, 1); next = i + SR / (rate(i / SR) * rnd(.6, 1.5)); } a *= .995; o[i] = rnd(-1, 1) * a; } return filt(o, 'bp', f, q); };
// An electric motor: the hum of its poles, the whine of its gears, a little dirt
const motor = (len, sp, whine = 23) => { const n = len * SR | 0, o = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / SR, f = sp(t); ph += f / SR; o[i] = Math.sin(TAU * ph * 2) * .5 + Math.sin(TAU * ph * whine + Math.sin(TAU * ph) * 1.6) * .3 + Math.sin(TAU * ph * whine * 2.01) * .12 + rnd(-1, 1) * .1 * Math.min(1, f / 60); } return o; };
// A throat: pulses that aren't quite even, breath, and the hollow of a mouth
function voice(len, f, mouth, rough, shiver, fall = -.25) { const n = len * SR | 0, s = new Float32Array(n); let ph = 0, j = 1; for (let i = 0; i < n; i++) { const t = i / SR / len; ph += f * (1 + fall * t + .16 * Math.sin(Math.PI * t)) * (1 + .05 * Math.sin(TAU * shiver * i / SR)) * j / SR; if (ph >= 1) { ph -= 1; j = 1 + rnd(-rough, rough) * .35; } s[i] = (1 - 2 * ph) * (1 - .4 * ph) + rnd(-1, 1) * .35 * rough; } const p = mouth.map(([m, q, g]) => [filt(s, 'bp', t => m * (1 + .22 * Math.sin(Math.PI * t / len)), q), g * 2]); return push(env(mix(len, ...p, [filt(s, 'lp', 240), .7]), .05, len * .42, 1.6), 1.8); }
const STONE = () => [[1, 1, .05], [1.7, .7, .035], [2.6, .5, .025], [4.1, .3, .015]], GLASS = () => [[1, 1, .22], [1.52, .8, .17], [2.31, .7, .12], [3.4, .5, .09], [4.9, .4, .05]], METAL = () => [[1, 1, .5], [1.47, .8, .42], [2.09, .7, .33], [2.56, .5, .28], [3.9, .4, .18], [5.2, .25, .1]], WOOD = () => [[1, 1, .045], [2.57, .5, .022], [4.2, .22, .012]], BONE = () => [[1, 1, .02], [2.3, .7, .012], [3.7, .5, .008]];
const dull = (m, g, d) => m.map(p => [p[0], p[1] * g, p[2] * d]), chip = (f = 1) => mix(.12, [ring(.12, rnd(900, 2600) * f, STONE()), .5], [env(filt(N(.05), 'bp', rnd(1800, 5000) * f, .8), .0005, .012), .9]);
const tail = (len, f, d, g) => [env(filt(N(len), 'bp', f, .5), .006, d), g];   // the place answering a shot
const MAKE = {
  wood: () => mix(.3, [ring(.3, rnd(330, 390), WOOD()), 1], [env(filt(N(.03), 'bp', 2600, .8), .0004, .004), .7], [ring(.3, rnd(120, 135), [[1, 1, .05]]), .6]),
  take: () => mix(.4, [ring(.3, rnd(300, 340), WOOD()), 1], [ring(.3, rnd(420, 470), WOOD()), .8, .045], [env(filt(N(.05), 'bp', 2200, .7), .0004, .008), .8], [env(filt(N(.12), 'lp', 700), .002, .03), .5, .02]),
  check: () => mix(1.1, [ring(1.1, 523, [[1, 1, .34], [2.01, .35, .2], [3.02, .12, .1]]), .6], [ring(1, 784, [[1, 1, .3], [2.01, .3, .16]]), .5, .09]),
  tick: () => mix(.05, [env(filt(N(.03), 'bp', 3400, 1.2), .0004, .004), 1], [ring(.05, 1500, [[1, 1, .008]]), .3]),
  // ---- guns: the crack, the body of the gun, the push of air, the place around it ----
  pistol: () => push(mix(.7, [env(N(.02), .0002, .0025), 1.4], [env(filt(N(.3), 'lp', t => 5200 * Math.exp(-t * 22) + 500), .0004, .045), 1.5], [drop(.3, 190, 58, 38, .06), 1.1], tail(.7, 820, .15, .3)), 1.7),
  shotgun: () => push(mix(1.1, [env(N(.03), .0002, .004), 1.4], [env(filt(N(.5), 'lp', t => 4200 * Math.exp(-t * 13) + 260), .0006, .085), 2], [drop(.5, 140, 38, 24, .12), 1.7], tail(1.1, 520, .26, .42)), 1.9),
  pump: () => mix(.42, [env(filt(N(.06), 'bp', 2600, 1.4), .001, .012), 1], [ring(.2, 1240, dull(METAL(), .4, .08)), .7], [env(filt(N(.07), 'bp', 1900, 1.2), .001, .014), 1, .17], [ring(.2, 980, dull(METAL(), .4, .08)), .8, .18]),
  rifle: () => push(mix(.5, [env(N(.015), .0002, .002), 1.5], [env(filt(N(.25), 'lp', t => 7000 * Math.exp(-t * 30) + 700), .0003, .032), 1.5], [drop(.2, 230, 72, 50, .04), .9], tail(.5, 1300, .09, .25)), 1.7),
  rocket: () => push(mix(1.3, [env(filt(N(1.3), 'bp', t => 500 + 1500 * Math.exp(-t * 3), .6), .03, .4), 1.3], [drop(.4, 120, 44, 20, .1), 1], [env(filt(N(1.3), 'lp', 300), .02, .5), .9]), 1.3),
  nail: () => push(mix(.34, [env(filt(N(.05), 'hp', 2400), .0003, .006), 1.2], [ring(.2, rnd(1500, 1800), dull(METAL(), .5, .07)), .6], [drop(.12, 260, 90, 60, .03), 1], [env(filt(N(.3), 'bp', 3100, .9), .004, .05), .35, .01]), 1.6),
  thump: () => push(mix(.8, [drop(.35, 150, 62, 26, .08), 1.8], [env(filt(N(.3), 'bp', t => 900 * Math.exp(-t * 14) + 180, 1.4), .001, .06), 1.6], [ring(.4, 410, dull(METAL(), .4, .14)), .4], tail(.8, 400, .2, .25)), 1.6),
  rail: () => push(mix(1.8, [env(N(.05), .0002, .005), 1.8], [env(filt(N(1), 'bp', t => 6500 * Math.exp(-t * 5) + 300, 1.2), .0005, .2), 1.8], [drop(.9, 260, 34, 16, .2), 1.8], [ring(1.2, 210, dull(METAL(), .6, .7), .4), .5], tail(1.8, 700, .5, .4)), 1.9),
  charge: () => mix(.9, [shapeBy(motor(.9, t => 40 + 190 * t * t, 17), t => t * 1.1 * (t > .85 ? (.9 - t) * 20 : 1)), .8], [shapeBy(filt(N(.9), 'bp', t => 700 + 3800 * t * t, 5), t => t * t), .7]),
  arc: () => { const o = new Float32Array(.24 * SR | 0); let v = 0; for (let i = 0; i < o.length; i++) { if (Math.random() < .035) v = rnd(-1, 1) * (i % 735 < 380 ? 1 : .25); o[i] = v; } return mix(.24, [env(filt(o, 'hp', 700), .002, .11), 1], [env(filt(N(.2), 'bp', 6200, 2), .001, .06), .5], [ring(.24, 120, [[1, .5, .1], [2, .3, .08]]), .5]); },
  blade: () => mix(.9, [ring(.9, rnd(1750, 2050), [[1, 1, .3], [1.41, .7, .24], [2.23, .5, .15], [3.61, .3, .08]]), .5], [env(filt(N(.12), 'bp', 4600, 1.2), .001, .025), .9]),
  slash: () => mix(.45, [shapeBy(filt(N(.34), 'bp', t => 700 + 5200 * Math.sin(Math.min(1, t / .26) * Math.PI), 1.6), t => Math.pow(Math.sin(Math.min(1, t / .32) * Math.PI), 2)), 1.6], [ring(.4, 2600, [[1, .5, .12], [1.7, .3, .08]]), .18, .06]),
  ricochet: () => mix(.6, [shapeBy(filt(N(.55), 'bp', t => 3800 * Math.exp(-t * 2.6) + 500, 14), t => Math.exp(-t * 6)), 3], [chip(1.4), .8]),
  quiet: () => push(mix(.4, [env(filt(N(.12), 'bp', t => 1900 * Math.exp(-t * 20) + 420, .9), .0008, .022), 1.6], [drop(.15, 130, 60, 40, .03), .8], [ring(.2, 1500, dull(METAL(), .4, .06)), .5, .028], [env(filt(N(.05), 'bp', 3300, 1.6), .0005, .006), .6, .03]), 1.3),
  shell: () => mix(.7, ...[0, .16, .27, .34, .39].map((t, i) => [ring(.2, rnd(3600, 4300), [[1, 1, .05], [1.6, .6, .035], [2.4, .4, .02]]), .8 / (1 + i * .8), t + rnd(.015)])),
  magout: () => mix(.35, [env(filt(N(.03), 'bp', 2700, 1.4), .0005, .006), 1], [ring(.15, 900, dull(METAL(), .5, .06)), .6], [scrape(.18, () => 420, 1700, 2), .35, .05]),
  magin: () => mix(.4, [scrape(.12, () => 500, 1500, 2), .4], [ring(.25, 620, dull(METAL(), .6, .08)), 1, .13], [env(filt(N(.05), 'bp', 2100, 1), .0004, .009), 1.2, .13], [drop(.1, 180, 90, 40, .02), .8, .13]),
  rack: () => mix(.45, [scrape(.14, () => 700, 2300, 2), .5], [ring(.2, 1300, dull(METAL(), .5, .07)), .8, .13], [env(filt(N(.04), 'bp', 2900, 1.2), .0004, .007), 1, .13], [ring(.25, 1050, dull(METAL(), .6, .08)), 1, .25], [env(filt(N(.05), 'bp', 2300, 1), .0004, .009), 1.2, .25]),
  // ---- blasts, stone, glass, metal ----
  boom: () => push(mix(3.2, [env(N(.04), .0003, .006), 1.2], [env(filt(N(1.2), 'lp', t => 2600 * Math.exp(-t * 7) + 130), .001, .22), 2.3], [drop(1.5, 105, 25, 9, .42), 2.3], [env(filt(N(3.2), 'lp', t => 420 * Math.exp(-t * 1.3) + 60), .03, .85), 1.7], [grains(2.8, 46, () => chip(rnd(.4, 1)), 1.4), .35, .18]), 1.7),
  far: () => push(mix(3.4, [env(filt(N(3.4), 'lp', t => 240 * Math.exp(-t) + 50), .05, 1), 2], [drop(1.6, 70, 24, 6, .5), 1.4]), 1.3),
  crack: () => mix(.35, [env(filt(N(.1), 'bp', rnd(1300, 2100), .6), .0003, .016), 1.4], [drop(.15, rnd(220, 300), 90, 40, .04), 1], [grains(.3, 8, () => chip()), .7, .01]),
  rubble: () => mix(1.7, [grains(1.6, 40, () => chip(rnd(.35, .9)), 1.2), .9], [env(filt(N(1.4), 'lp', 420), .05, .35), 1]),
  slam: () => push(mix(1.9, [drop(.8, 88, 30, 14, .24), 2], [env(filt(N(.6), 'lp', t => 1400 * Math.exp(-t * 12) + 120), .001, .12), 1.7], [grains(1.6, 34, () => chip(rnd(.3, .8)), 1.3), .55, .04]), 1.4),
  glass: () => mix(1.5, [env(filt(N(.06), 'hp', 3000), .0003, .008), 1], [grains(1.3, 34, () => ring(.4, rnd(1900, 6200), GLASS()), 1.5), .5], [ring(.5, rnd(1400, 1900), GLASS()), .5]),
  clang: () => mix(1.4, [ring(1.4, rnd(260, 420), METAL()), 1], [env(filt(N(.04), 'bp', 3200, .7), .0003, .005), 1]),
  ting: () => mix(.5, [ring(.5, rnd(1100, 1700), dull(METAL(), .8, .25)), 1], [env(filt(N(.03), 'bp', 4200, .8), .0003, .004), 1]),
  thud: () => mix(.35, [drop(.3, rnd(130, 170), 46, 30, .06), 1.3], [env(filt(N(.15), 'lp', 600), .001, .03), 1]),
  groan: () => push(mix(2.6, [shapeBy(filt(scrape(2.6, t => 26 + 14 * Math.sin(t * 3), 320, 1.2), 'lp', 900), t => Math.sin(Math.min(1, t / 2.6) * Math.PI)), 3], [shapeBy(ring(2.6, rnd(66, 84), [[1, 1, 9], [2.42, .5, 9], [3.9, .3, 9]], .1), t => .3 * Math.sin(Math.min(1, t / 2.6) * Math.PI)), 1], [grains(2.3, 9, () => chip(rnd(.3, .6)), 1), .6]), 1.5),
  icecrack: () => mix(.9, [env(filt(N(.05), 'hp', 2600), .0003, .006), 1.2], [ring(.7, rnd(700, 900), [[1, .7, .12], [1.9, .6, .09], [3.3, .5, .06], [5.1, .3, .04]], .7), .7], [grains(.8, 18, () => ring(.2, rnd(2400, 6000), dull(GLASS(), 1, .4)), 1.6), .4, .03]),
  flesh: () => mix(.4, [env(filt(N(.25), 'lp', t => 1100 * Math.exp(-t * 20) + 180), .002, .045), 1.5], [env(filt(N(.3), 'bp', t => 480 + 260 * Math.sin(t * 90), 2.5), .012, .06), 1.2], [drop(.2, 140, 60, 30, .05), .7]),
  bone: () => mix(.35, ...[0, .018, .041].map((t, i) => [ring(.08, rnd(700, 1150), BONE()), 1.4 / (i + 1), t]), [env(filt(N(.06), 'bp', 1900, 1), .0003, .008), 1.3], [env(filt(N(.25), 'lp', 520), .004, .05), .8, .01]),
  splash: () => mix(.9, [shapeBy(filt(N(.9), 'bp', t => 900 + 1500 * Math.exp(-t * 5), .7), t => Math.min(1, t * 40) * Math.exp(-t * 6)), 1.2], [grains(.8, 24, () => { const f = rnd(500, 1500); return drop(.07, f * .6, f * 1.5, 24, .018); }, 1.2), .6, .03]),
  bubble: () => { const f = rnd(240, 620); return mix(.2, [drop(.16, f * .55, f * 1.7, 18, .045), 1], [env(filt(N(.03), 'bp', 1500, 1), .0005, .004), .2, .05]); },
  sizzle: () => mix(1.1, [shapeBy(filt(N(1.1), 'hp', 3200), t => Math.exp(-t * 2.6) * (.5 + .5 * Math.random())), .8], [grains(1, 60, () => env(filt(N(.012), 'bp', rnd(2500, 7000), 1), .0002, .002), 1.1), .8]),
  // ---- moving about ----
  step: () => mix(.16, [env(filt(N(.1), 'lp', rnd(420, 700)), .002, .018), 1], [env(filt(N(.06), 'bp', rnd(1800, 2600), .8), .001, .006), .25, .012]),
  carpet: () => mix(.2, [env(filt(N(.14), 'lp', rnd(260, 400)), .006, .03), 1], [env(filt(N(.1), 'bp', 1200, .6), .01, .02), .12, .02]),
  grate: () => mix(.45, [ring(.45, rnd(340, 420), dull(METAL(), .5, .22)), .5], [env(filt(N(.06), 'bp', 2200, .9), .0008, .01), .8], [drop(.1, 120, 70, 30, .025), .8]),
  swing: () => env(filt(N(.32), 'bp', t => 380 + 1500 * Math.sin(Math.min(1, t / .28) * Math.PI), 1.3), .08, .13),
  dash: () => push(mix(.5, [shapeBy(filt(N(.5), 'bp', t => 420 + 2600 * Math.exp(-Math.pow((t - .07) / .07, 2)), .8), t => Math.min(1, t * 30) * Math.exp(-t * 8)), 1.8], [drop(.25, 160, 50, 18, .06), 1]), 1.3),
  stab: () => mix(.34, [env(filt(N(.09), 'bp', t => 2600 - 9000 * t, 1.4), .001, .018), 1.1], [env(filt(N(.24), 'lp', t => 900 * Math.exp(-t * 16) + 160), .004, .06), 1.7, .012], [drop(.16, 170, 62, 26, .045), .8, .01]), unstab: () => mix(.42, [shapeBy(filt(N(.36), 'bp', t => 520 + 1500 * t + 240 * Math.sin(t * 120), 3), t => Math.pow(Math.sin(Math.min(1, t / .32) * Math.PI), 1.6)), 1.4], [env(filt(N(.12), 'bp', 1900, 1.6), .002, .02), .7, .27]),
  chop: () => mix(.42, [drop(.2, 190, 54, 24, .06), 1.7], [env(filt(N(.2), 'lp', t => 1500 * Math.exp(-t * 26) + 200), .001, .04), 1.7], ...[0, .022].map(t => [ring(.07, rnd(620, 900), BONE()), .9, t + .004])), lodge: () => mix(.4, [ring(.3, rnd(230, 290), WOOD()), 1.7], [env(filt(N(.12), 'bp', 1100, .8), .0004, .016), 1.4], [drop(.14, 150, 70, 30, .04), 1], [ring(.4, 1750, [[1, .16, .11], [1.52, .1, .08]]), .5, .01]),
  burst: () => push(mix(.95, [drop(.4, 150, 38, 14, .12), 1.7], [env(filt(N(.5), 'lp', t => 1700 * Math.exp(-t * 11) + 170), .001, .11), 1.8], [grains(.6, 14, () => env(filt(N(.09), 'bp', rnd(260, 900), 2.4), .003, .026), 1.5), 1.2, .05], [ring(.09, rnd(700, 1000), BONE()), 1, .006]), 1.4), cluck: () => mix(.42, ...[0, .13].map((t, i) => [voice(.12 + i * .1, rnd(420, 520) * (1 + i * .35), [[1100, 7, 1], [2300, 8, .6]], .2, 14, .5), .9, t])),
  cloth: () => mix(.3, [shapeBy(filt(N(.3), 'bp', t => 1500 + 900 * Math.sin(t * 26), .8), t => Math.pow(Math.sin(Math.min(1, t / .28) * Math.PI), 1.5) * (.5 + .5 * Math.sin(t * 70) ** 2)), 1]),
  door: () => push(mix(1.5, [shapeBy(scrape(1.2, () => 90, 210, 1), t => Math.min(1, t * 12) * (t > 1 ? (1.2 - t) * 5 : 1)), 2.4], [shapeBy(filt(N(1.2), 'lp', 180), t => Math.min(1, t * 8)), 1.6], [drop(.5, 82, 34, 14, .12), 2, 1.02], [ring(.6, 180, dull(METAL(), .6, .35)), .6, 1.03]), 1.4),
  creak: () => mix(.9, [shapeBy(filt(scrape(.9, t => 60 + 70 * Math.sin(t * 5), 760, 7), 'bp', t => 640 + 420 * Math.sin(t * 4), 3), t => Math.sin(Math.min(1, t / .9) * Math.PI)), 4]),
  latch: () => mix(.25, [ring(.12, 1700, dull(METAL(), .6, .05)), .8], [env(filt(N(.03), 'bp', 2500, 1.4), .0004, .005), 1], [ring(.15, 1100, dull(METAL(), .6, .05)), 1, .07], [env(filt(N(.03), 'bp', 1900, 1.2), .0004, .006), 1, .07]),
  // ---- small things ----
  click: () => mix(.12, [ring(.1, 2300, dull(METAL(), .5, .03)), .8], [env(filt(N(.02), 'bp', 4200, 1), .0003, .003), 1]),
  pickup: () => mix(.5, [env(filt(N(.1), 'bp', 2400, 1), .001, .012), .5], [ring(.45, 660, [[1, 1, .12], [2, .3, .07]]), .45, .02], [ring(.4, 990, [[1, 1, .12], [2, .25, .06]]), .4, .09]),
  shard: () => mix(.3, [ring(.3, rnd(2100, 2700), [[1, 1, .09], [1.5, .5, .06], [2.7, .3, .03]]), .8], [env(filt(N(.02), 'hp', 4000), .0002, .003), .4]),
  rise: () => push(mix(1.8, [drop(.6, 70, 32, 9, .22), 1.6], [ring(1.8, 147, [[1, 1, .7], [2, .7, .55], [3, .5, .4], [4.02, .35, .3], [5.98, .2, .2]], .06), .7, .03], [ring(1.6, 220.5, [[1, .8, .6], [2, .5, .4], [3.01, .3, .3]], .05), .6, .1], [shapeBy(filt(N(1.2), 'bp', t => 700 + 3400 * t, 1), t => t * Math.exp(-t * 3) * 3), .6]), 1.2),
  hurt: () => push(mix(.4, [drop(.25, 170, 70, 18, .08), 1.2], [env(filt(N(.2), 'bp', 700, 1), .002, .05), 1]), 1.5),
  heart: () => mix(.6, [drop(.2, 74, 42, 20, .05), 1.5], [env(filt(N(.1), 'lp', 180), .004, .025), 1], [drop(.2, 66, 38, 20, .045), 1.1, .22], [env(filt(N(.1), 'lp', 160), .004, .022), .7, .22]),
  breath: () => mix(1.6, [shapeBy(filt(N(.7), 'bp', t => 1500 + 500 * t, 1.1), t => Math.pow(Math.sin(Math.min(1, t / .65) * Math.PI), 1.4)), .5], [shapeBy(filt(N(.8), 'bp', t => 1100 - 400 * t, .9), t => Math.pow(Math.sin(Math.min(1, t / .75) * Math.PI), 1.6)), .7, .75]),
  zap: () => { const o = new Float32Array(.5 * SR | 0); let v = 0; for (let i = 0; i < o.length; i++) { if (Math.random() < .02) v = rnd(-1, 1); o[i] = v * Math.exp(-i / SR / .12); } return mix(.5, [filt(o, 'hp', 900), 1], [env(filt(N(.4), 'bp', 5200, 2), .001, .07), .6]); },
  thunder: () => push(mix(4.2, [env(N(.05), .0003, .01), 1.5], [grains(1, 18, () => env(filt(N(.12), 'bp', rnd(300, 2200), .6), .0005, .03), 1), 1.6], [env(filt(N(4.2), 'lp', t => 520 * Math.exp(-t * 1.1) + 55), .05, 1.2), 2.4]), 1.5),
  ringing: () => { const o = new Float32Array(3.4 * SR | 0); for (let i = 0; i < o.length; i++) { const t = i / SR; o[i] = (Math.sin(TAU * 4180 * t) + .5 * Math.sin(TAU * 4191 * t) + .3 * Math.sin(TAU * 6120 * t)) * Math.min(1, t * 9) * Math.exp(-t * 1.1); } return o; },
  // ---- throats ----
  growl: () => voice(.9, rnd(52, 68), [[330, 5, 1], [820, 6, .6], [1900, 7, .25]], .5, 9), roar: () => voice(1.5, rnd(70, 90), [[450, 4, 1], [1050, 5, .7], [2300, 6, .35]], .9, 6), yelp: () => voice(.42, rnd(150, 210), [[700, 5, 1], [1500, 6, .6], [2700, 7, .3]], .35, 14), die: () => voice(1, rnd(80, 100), [[380, 4, 1], [900, 5, .6]], .7, 7, -.55),
  boss: () => push(mix(3, [voice(3, 38, [[210, 3, 1.2], [520, 4, .9], [1150, 5, .5], [2500, 6, .3]], 1, 4, -.3), 1.2], [voice(2.6, 57, [[300, 3, 1], [760, 4, .6]], .9, 5, -.35), .7, .1], [env(filt(N(2.6), 'lp', 140), .3, .9), 1.2]), 1.4),
  wail: () => voice(1.7, rnd(260, 330), [[820, 6, 1], [1700, 8, .7], [3100, 9, .35]], .3, 5, .22), hiss: () => mix(.8, [shapeBy(filt(N(.8), 'bp', t => 4200 - 1200 * t, 1.1), t => Math.min(1, t * 20) * Math.exp(-t * 3.4) * (.75 + .25 * Math.sin(t * 160))), 1.3]), chitter: () => grains(.6, 13, () => mix(.05, [ring(.05, rnd(900, 1700), BONE()), 1], [env(filt(N(.02), 'bp', 3200, 2), .0003, .004), .6]), 1),
  ouch: () => voice(.36, rnd(125, 165), [[560, 5, 1], [1250, 6, .7], [2500, 7, .25]], .25, 11, -.35), scream: () => voice(.95, rnd(210, 270), [[880, 5, 1], [1450, 6, .8], [2900, 7, .4]], .45, 7, -.2), gasp: () => mix(.7, [shapeBy(filt(N(.6), 'bp', t => 900 + 1700 * t, 1.6), t => Math.pow(Math.sin(Math.min(1, t / .5) * Math.PI), 1.3)), 1.1]),
  // ---- machines that walk ----
  servo: () => { const a = rnd(26, 38), b = rnd(60, 95); return mix(.32, [shapeBy(filt(motor(.3, t => a + (b - a) * Math.sin(Math.min(1, t / .28) * Math.PI), 19), 'bp', 1500, .6), t => Math.sin(Math.min(1, t / .3) * Math.PI)), 1.2], [ring(.08, 2100, dull(METAL(), .3, .03)), .25, .27]); },
  foot: () => mix(.4, [drop(.16, rnd(105, 130), 48, 30, .045), 1.6], [ring(.35, rnd(230, 300), dull(METAL(), .5, .12)), .5], [env(filt(N(.08), 'bp', 1500, .8), .0006, .012), .8], [filt(motor(.16, t => 44 - 60 * t, 19), 'bp', 1300, .7), .16, .05]),
  alert: () => mix(.7, [ring(.12, 2050, dull(METAL(), .4, .04)), .6], [shapeBy(filt(motor(.5, t => 50 + 150 * t, 15), 'bp', 1900, 1.4), t => Math.min(1, t * 20) * (t > .4 ? (.5 - t) * 10 : 1)), 1.2, .05], [env(filt(N(.03), 'bp', 3000, 2), .0004, .005), 1, .5]),
  chatter: () => { const o = new Float32Array(.9 * SR | 0); let ph = 0; for (let i = 0; i < o.length; i++) { const t = i / SR, s = Math.floor(t * 15), k = Math.abs(Math.sin(s * 91.7 + chatterSeed)) , on = Math.sin(s * 37.1 + chatterSeed * 3) > -.35; ph += (150 + 260 * k) / SR; o[i] = on ? ((ph % 1) * 2 - 1) * .8 + rnd(-.3, .3) : 0; } chatterSeed = rnd(99); return push(mix(.95, [filt(filt(o, 'bp', 1750, 1.3), 'hp', 500), 1.6], [env(filt(N(.03), 'bp', 2600, 2), .0004, .005), .9], [env(filt(N(.03), 'bp', 2600, 2), .0004, .005), .9, .9]), 2.4); },
  poweroff: () => push(mix(1.9, [shapeBy(filt(motor(1.7, t => 120 * Math.exp(-t * 1.9) + 3, 13), 'lp', 2400), t => Math.exp(-t * 1.2)), 1.2], [MAKE.zap(), .5], [ring(.6, 300, dull(METAL(), .6, .3)), .6, .5], [drop(.3, 110, 40, 20, .07), 1.6, .5]), 1.2),
  relay: () => mix(.08, [ring(.06, 3000, dull(METAL(), .5, .02)), .7], [env(filt(N(.02), 'bp', 3600, 1.6), .0003, .003), 1]),
};
let chatterSeed = rnd(99);
const LOOP = {
  wind: () => filt(N(6), 'bp', t => 330 + 190 * Math.sin(t * TAU / 6) + 90 * Math.sin(t * TAU / 2), .8),
  engine: () => { const n = 2 * SR, o = new Float32Array(n); for (let i = 0; i < n; i++) { const t = i / SR, b = t * 28 % 1; o[i] = Math.exp(-b * 7) * Math.sin(b * 24) + .4 * Math.exp(-((t * 14 + .3) % 1) * 9) * Math.sin(t * 300); } return mix(2, [filt(o, 'lp', 520), 1.6], [filt(N(2), 'bp', 240, .6), .5]); },
  fire: () => mix(4, [filt(N(4), 'lp', 360), .8], [grains(3.6, 90, () => env(filt(N(.02), 'bp', rnd(1500, 5000), 1), .0003, .003), 1), .8]),
  slide: () => mix(2, [filt(N(2), 'bp', 620, .5), .9], [scrape(2, () => 260, 1500, 1), .5]),
  hum: () => { const n = 2 * SR, o = new Float32Array(n); for (let i = 0; i < n; i++) { const t = i / SR; o[i] = Math.sin(TAU * 50 * t) * .5 + Math.sin(TAU * 100 * t) + Math.sin(TAU * 150 * t) * .25 + Math.sin(TAU * 200 * t) * .4 + Math.sin(TAU * 300 * t) * .15; } return mix(2, [o, .5], [filt(N(2), 'bp', 240, .5), 1.1], [filt(N(2), 'lp', 90), .9]); },
  air: () => mix(6, [filt(N(6), 'lp', 260), 1.4], [filt(N(6), 'bp', t => 480 + 60 * Math.sin(t * TAU / 3), 2), .3]),
  rain: () => mix(5, [filt(N(5), 'hp', 1800), .28], [filt(N(5), 'bp', 600, .4), .35], [grains(4.7, 420, () => env(filt(N(.01), 'bp', rnd(1800, 6500), 1.4), .0002, .0016), 1), .9]),
  heli: () => { const n = 2 * SR, o = noise(n); for (let i = 0; i < n; i++) { const b = i / SR * 11 % 1; o[i] *= Math.exp(-b * 9) + .12; } return mix(2, [filt(o, 'lp', 340), 2.4], [filt(motor(2, () => 52, 21), 'bp', 1100, .8), .3]); },
  rotor: () => mix(2, [filt(motor(2, () => 163, 5), 'bp', 820, .7), 1], [filt(motor(2, () => 171, 7), 'bp', 1500, .8), .7], [filt(N(2), 'bp', 3800, .5), .14]),   // four small propellers, never quite together
  saw: () => mix(2, [filt(motor(2, () => 74, 24), 'bp', 2100, .7), 1], [scrape(2, () => 900, 3600, 2), .4]),
  lava: () => mix(5, [filt(N(5), 'lp', 130), 2], [grains(4.6, 30, () => { const f = rnd(60, 150); return drop(.22, f * .6, f * 1.6, 12, .06); }, 1), 1.1]),
  surf: () => filt(N(8), 'lp', t => 520 + 380 * Math.sin(t * TAU / 8), .6),
};
// How a place answers: a small room, a hall, the street
const ROOM = { small: [.7, .13, 5200, [.004, .009, .013, .019]], hall: [1.9, .42, 6500, [.013, .021, .034, .047, .068]], street: [2.4, .6, 3000, [.06, .11, .19, .27, .33]] };
const echo = k => { const [len, dec, f, taps] = ROOM[k]; return [0, 1].map(() => { const d = filt(N(len), 'lp', t => f * Math.exp(-t * 2.4) + 500); for (let i = 0; i < d.length; i++) d[i] *= Math.exp(-i / SR / dec) * (i < SR * taps[0] * .8 ? 0 : 1); for (const t of taps) d[(t + rnd(.004)) * SR | 0] += rnd(.5, 1) * (Math.random() < .5 ? -1 : 1); return d; }); };
// The end of a loop flows into its beginning
const seam = x => { const m = SR * .12 | 0, n = x.length - m - 400; for (let i = 0; i < m; i++) { const w = i / m; x[i] = x[i] * Math.sqrt(w) + x[n + i] * Math.sqrt(1 - w); } return x.slice(0, n); };
// ---- music: written here, note by note, and played into a circle, so its end is its beginning ----
const SONG = {
  boss() {   // 150 beats a minute, eight bars, down in E, where it is uncomfortable
    const B = .4, n = 32 * B * SR | 0, o = new Float32Array(n), put = (a, g, beat) => { const s = Math.round(beat * B * SR); for (let i = 0; i < a.length; i++) o[(s + i) % n] += a[i] * g; }, hz = s => 41.2 * 2 ** (s / 12), saw = (len, f, det = 0) => { const m = len * SR | 0, x = new Float32Array(m); let a = rnd(), b = rnd(); for (let i = 0; i < m; i++) { a = (a + f / SR) % 1; b = (b + f * (1 + det) / SR) % 1; x[i] = a + b - 1; } return x; }, fade = (x, d) => { const e = d * SR | 0; for (let i = 0; i < e && i < x.length; i++) x[x.length - 1 - i] *= i / e; return x; };
    const kick = push(mix(.34, [drop(.34, 185, 43, 36, .12), 1.5], [env(filt(N(.02), 'bp', 3200, .8), .0002, .003), .6]), 1.6), snare = push(mix(.32, [env(filt(N(.3), 'bp', 1900, .5), .0004, .07), 1.6], [env(filt(N(.1), 'hp', 5200), .0004, .02), .6], [ring(.2, 188, [[1, 1, .05], [1.59, .5, .03]]), .8]), 1.7), hats = [0, 1, 2].map(() => env(filt(N(.06), 'hp', 7600), .0004, .011)), open = env(filt(N(.25), 'hp', 6400), .001, .06), iron = ring(1, 392, dull(METAL(), .7, .55)), crash = env(filt(N(2.2), 'bp', 6200, .4), .001, .5);
    // the riff: sixteenths of one bar in half tones, _ is silence
    const _ = null, R1 = [0, _, 0, 0, 1, _, 0, _, 0, 0, _, 0, 6, _, 5, 1], R2 = [0, _, 0, 0, 1, _, 0, _, 3, _, 0, 0, 7, 6, 5, 3], R3 = [1, _, 1, 1, 1, _, 1, _, 3, _, 1, _, 6, _, 5, _], R4 = [0, 0, 0, _, 0, 0, 0, _, 1, 1, 1, _, 3, 4, 5, 6], bars = [R1, R1, R1, R2, R1, R1, R3, R4], chug = {}, sub = {};
    for (const s of new Set(bars.flat())) if (s != null) { chug[s] = push(env(filt(push(filt(saw(.17, hz(s + 12), .006), 'hp', 90), 9), 'lp', t => 3400 * Math.exp(-t * 14) + 700, .9), .001, .07), 1.4); sub[s] = push(env(mix(.2, [filt(saw(.2, hz(s), .004), 'lp', t => 900 * Math.exp(-t * 16) + 160), 1], [drop(.2, hz(s), hz(s), 1, 1), .8]), .002, .11), 1.8); }
    bars.forEach((r, b) => { const at = b * 4; r.forEach((s, i) => { if (s == null) return; put(chug[s], i % 4 ? .34 : .46, at + i / 4); put(sub[s], .6, at + i / 4); }); for (let i = 0; i < 4; i++) { put(kick, 1, at + i); if (i & 1) put(snare, .72, at + i); put(open, .13, at + i + .5); for (let q = 0; q < 4; q++) put(pickH(hats), q ? .1 : .17, at + i + q / 4); } if (b & 1) { put(kick, .8, at + 2.75); put(iron, .16, at + 3.5); } });
    for (const i of [30, 30.5, 31, 31.25, 31.5, 31.75]) put(snare, .3 + (i - 30) * .2, i); put(crash, .4, 0); put(crash, .26, 16); put(iron, .2, 0);
    // voices without words in the second half, and one line above everything
    const choir = (s, beats) => { const len = beats * B + .3, x = mix(len, [saw(len, hz(s + 24), .007), .5], [saw(len, hz(s + 24) * 1.003, .011), .5], [saw(len, hz(s + 36), .005), .25]), y = mix(len, [filt(x, 'bp', 520, 3), 1], [filt(x, 'bp', 940, 4), .7], [filt(x, 'bp', 2500, 5), .22]); return fade(shapeBy(y, t => Math.min(1, t / .25) * (1 + .12 * Math.sin(TAU * 5.4 * t))), .3); };
    for (const [ns, at, l] of [[[0, 7, 15], 16, 8], [[1, 8, 13], 24, 4], [[0, 6, 15], 28, 4]]) for (const s of ns) put(choir(s, l), .3, at); const lead = (s, l) => fade(env(filt(push(saw(l, hz(s), .009), 2), 'lp', t => 1500 + 1500 * Math.exp(-t * 5), 1.2), .008, l * .8), .03);
    for (const [s, at, l] of [[48, 8, .55], [49, 9.5, .55], [48, 11, .35], [43, 12, .7], [46, 14, .35], [43, 15, .35], [48, 16, .55], [51, 17.5, .55], [49, 19, .35], [48, 20, 1.2], [49, 24, .55], [54, 25.5, .55], [53, 27, .35], [51, 28, .5], [49, 29.5, .5], [48, 31, .3]]) put(lead(s, l), .15, at);
    push(o, .85); let top = 0; for (const v of o) top = Math.max(top, Math.abs(v)); for (let i = 0; i < n; i++) o[i] *= .85 / top; return o;
  },
};
const pickH = a => a[Math.random() * a.length | 0];
if (self.WorkerGlobalScope) onmessage = e => { const { k, loop, room } = e.data; try { const a = room ? echo(room) : [loop ? SONG[k] ? SONG[k]() : seam(norm(LOOP[k]())) : norm(MAKE[k]())]; postMessage({ k, loop, room, a }, a.map(x => x.buffer)); } catch (x) { postMessage({ k, loop, room, bad: String(x) }); } };
