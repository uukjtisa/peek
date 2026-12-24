// What the robots know about you in Peek-a-boo. Only counts and beliefs: no page, no picture, so it can be tested by itself.
// Everything in here was seen by a robot that lived long enough to tell the others. Old habits fade, so doing it differently works.
'use strict';
const HABITS = { side: ['left', 'right'], height: ['high', 'low'], again: ['same', 'moved'], gap: ['quick', 'short', 'long'], aim: ['head', 'body', 'legs'], lamp: ['on', 'off'] }, GAPS = [.9, 2, 4.2], FADE = .87;
const newMind = () => ({ n: 0, reloads: 0, ...Object.fromEntries(Object.entries(HABITS).map(([k, v]) => [k, v.map(() => 0)])) });
const learn = (M, k, i, w = 1) => { const a = M[k]; for (let j = 0; j < a.length; j++) a[j] *= FADE; a[i] += w; };
// [what they expect, how sure they are from 0 to 1]. A habit you don't have gives 0, however often they looked
const believe = (M, k) => { const a = M[k], n = a.length, s = a.reduce((x, y) => x + y, 0); if (s < .5) return [0, 0]; let i = 0; for (let j = 1; j < n; j++) if (a[j] > a[i]) i = j; return [i, Math.max(0, (a[i] / s - 1 / n) / (1 - 1 / n)) * s / (s + 1.3)]; };
// one look of yours, as a robot saw it: { side: -1, 0, 1, low, gap: seconds since the look before or null, same, lamp }
function learnLook(M, o, w = 1) { M.n++; if (o.side) learn(M, 'side', o.side > 0 ? 1 : 0, w); learn(M, 'height', o.low ? 1 : 0, w); if (o.gap != null) { learn(M, 'gap', o.gap < 1.4 ? 0 : o.gap < 3 ? 1 : 2, w); learn(M, 'again', o.same ? 0 : 1, w); } learn(M, 'lamp', o.lamp ? 0 : 1, w); }
// where and when they expect your head next, from the last look { h: [x, y, z], feet: [x, z], r: [x, z] to your right, side, low }
function foresee(M, o, stand = 1.62, crouch = 1.02) {
  const [ag, ac] = believe(M, 'again'), [hi, hc] = believe(M, 'height'), [sd, sc] = believe(M, 'side'), [g, gc] = believe(M, 'gap'), moved = ag == 1 && ac > .25; let side = o.side, low = o.low, sure = ac; if (moved) { side = sc > .2 ? (sd ? 1 : -1) : -o.side; low = hc > .2 ? hi == 1 : !o.low; sure = Math.max(sc, hc) * .8; } else if (hc > .35) low = hi == 1;
  const l = side * .5, y = (low ? crouch : stand) - .05; return { at: [o.feet[0] + o.r[0] * l, y, o.feet[1] + o.r[1] * l], side, low, sure, wait: gc > .15 ? GAPS[g] : 2.2, timed: gc };
}
const SAY = { side: ['You lean out on the left', 'You lean out on the right'], height: ['You look out standing', 'You look out crouched'], again: ['You look out of the same place again', 'You change places between looks'], gap: ['You are back within a second', 'You come back after about two seconds', 'You wait long before you look again'], aim: ['You go for the head', 'You go for the body', 'You go for the legs'], lamp: ['Your lamp is on', 'You keep your lamp off'] };
const whatTheyKnow = M => Object.keys(HABITS).map(k => { const [i, c] = believe(M, k); return [SAY[k][i], c]; }).filter(x => x[1] > .12).sort((a, b) => b[1] - a[1]);
