// Food, and being hungry. Everybody on two legs gets hungry, whether they have a will of their own or not: that much is survival.
// Whoever holds food at a mouth gets it eaten. A syringe put into food goes with it.
'use strict';
GROUPS.food = ['Food', 'ED56'];
const FOOD = { apple: .3, bread: .4, cheese: .35, cookie: .16, drum: .55, soup: .5, cake: .7, melon: .6 }, isFood = o => !!o && !o.parts && !o.off && FOOD[o.t] > 0;
rd('food', 'apple', 'Apple', 12, .5, 'plastic', { o: { tough: 1 }, d: 'Hold it at a mouth, or leave it where they can see it.' }); bl('food', 'bread', 'Bread', 46, 20, .5, 'wood', { o: { tough: 1 }, d: 'Fills them up for a while.' }); bl('food', 'cheese', 'Cheese', 34, 22, .5, 'plastic', { o: { tough: 1 }, d: 'Everybody likes it.' });
rd('food', 'cookie', 'Cookie', 11, .3, 'plastic', { o: { tough: 1 }, d: 'Small. Good for making friends.' }); bl('food', 'drum', 'Drumstick', 44, 20, .6, 'plastic', { o: { tough: 1 }, d: 'The best thing they have ever seen.' }); bl('food', 'soup', 'Bowl of soup', 42, 20, .9, 'plastic', { o: { tough: 1 }, d: 'Warm. For bad days.' });
Object.assign(ART, {
  apple(b, r) { O(0, 1, r, rg(-3, -4, r * 1.5, '#ff8a6b', '#d8352c', '#8f1717')); O(-r * .35, -r * .3, r * .26, '#ffd0c2aa'); Q([[0, -r * .7], [2, -r * 1.35]], 2, '#5b3a1c'); c0.fillStyle = '#5fae3e'; c0.beginPath(); c0.ellipse(6, -r * 1.15, 5, 2.6, -.5, 0, 7); c0.fill(); },
  bread(b, w, h) { R(-w / 2, -h / 2, w, h, h * .48, lg(0, -h / 2, 0, h / 2, '#e9b368', '#c47f36', '#8f5520')); for (const x of [-.26, 0, .26]) Q([[w * x - 4, -h * .3], [w * x + 4, h * .02]], 2.4, '#f6d9a0'); },
  cheese(b, w, h) { G9([[-w / 2, h / 2], [w / 2, h / 2], [w / 2, -h / 2 + 3], [-w / 2, h * .1]], '#f2c230'); G9([[-w / 2, h * .1], [w / 2, -h / 2 + 3], [w / 2, -h / 2 + 7], [-w / 2, h * .1 + 4]], '#ffe07a'); for (const [x, y, r] of [[-6, 6, 2.6], [5, 2, 3.4], [11, 7, 2]]) O(x, y, r, '#c9951a'); },
  cookie(b, r) { O(0, 0, r, rg(-3, -3, r * 1.4, '#e8b777', '#c98a45', '#94602b')); for (const [x, y] of [[-4, -3], [3, -5], [5, 3], [-2, 4], [0, 0]]) O(x, y, 1.9, '#4a2814'); },
  drum(b, w, h) { Q([[-w * .1, 0], [w * .42, 0]], 5, '#f3ead6'); O(w * .44, -3, 3.4, '#f3ead6'); O(w * .44, 3, 3.4, '#f3ead6'); c0.fillStyle = lg(0, -h / 2, 0, h / 2, '#d98a45', '#a8561f', '#6f3410'); c0.beginPath(); c0.ellipse(-w * .18, 0, w * .33, h * .52, 0, 0, 7); c0.fill(); c0.fillStyle = '#ffffff3a'; c0.beginPath(); c0.ellipse(-w * .25, -h * .2, w * .14, h * .12, -.3, 0, 7); c0.fill(); },
  soup(b, w, h) { c0.fillStyle = lg(0, -h / 2, 0, h / 2, '#f4f1ea', '#cfc8ba'); c0.beginPath(); c0.moveTo(-w / 2, -h * .3); c0.lineTo(w / 2, -h * .3); c0.quadraticCurveTo(w * .42, h / 2, w * .16, h / 2); c0.lineTo(-w * .16, h / 2); c0.quadraticCurveTo(-w * .42, h / 2, -w / 2, -h * .3); c0.fill(); c0.fillStyle = '#d9772b'; c0.beginPath(); c0.ellipse(0, -h * .3, w * .46, h * .17, 0, 0, 7); c0.fill(); for (const [x, c] of [[-8, '#8cc152'], [2, '#ffd27a'], [10, '#8cc152']]) O(x, -h * .3, 1.7, c); } });
// ---- hunger. 1 is full, 0 is starving. About seven minutes from one to the other ----
const HUNGER = { on: store('lab-hunger') ?? 1 }, eats = b => !!b.parts && (!wildOf(b) || !!b.mind?.on) && !KINDS[b.kind].metal && !KINDS[b.kind].dry && !b.org.bony && !b.org.un, mouthOf = b => { const k = b.parts[0], a = Math.atan2(k.q.y - b.h.y, k.q.x - b.h.x), z = KINDS[b.kind].k * b.size; return [b.h.x + Math.cos(a) * 8 * z, b.h.y + Math.sin(a) * 8 * z]; };
function hunger(b, h) {
  if (!eats(b) || b.org.end) return; b.food ??= rnd(.6, .95); if (HUNGER.on) b.food = Math.max(0, b.food - h / 420 * (b.org.ko > 0 ? .3 : 1) * (b.walk ? 1.4 : 1)); b.chew = Math.max(0, (b.chew || 0) - h); if ((b.foodT = (b.foodT || 0) - h) > 0 || !awake(b)) return; b.foodT = .1;
  const [mx, my] = mouthOf(b), z = KINDS[b.kind].k * b.size; let near = null, e = 1e9; for (const o of B) if (isFood(o)) { const [x, y] = mid(o), d = Math.hypot(x - mx, y - my) - (o.w ? Math.min(o.w, 60) * .3 : o.pts[0].r * .6); if (d < e) { e = d; near = o; } }
  if (near && e < 24 * z && b.food < .97 && b.chew <= 0 && !(b.mind && b.mind.on && noThanks(b, near))) return bite9(b, near);
  if (b.food < .3) { if (Math.random() < .012) { say('gurgle', b.c.x, .3, .7); if (!b.mind?.on) say1(b, 'groan', .3); } if (b.food < .03 && Math.random() < .004) b.org.ko = Math.max(b.org.ko, 5); }
  // without a will of their own: only when it is serious, and only what is close by
  if (!(b.mind && b.mind.on) && b.food < .32 && !b.order9 && !b.hold9 && !b.belt && !b.strap && !b.hunt && !b.you && near && b.bal?.how == 'stand') { const [x] = mid(near); if (Math.abs(x - b.s.x) < 460 && !near.stuck && !near.anchor) { order(b, 'eat', { id: near.id, x }); } }
}
function bite9(b, o) {
  const left = o.bites ??= Math.max(2, Math.round(FOOD[o.t] / .11)), v = FOOD[o.t] / left; o.bites9 = (o.bites9 || 0) + 1; b.food = Math.min(1, b.food + v); b.chew = rnd(.75, 1.15); say('wood', b.h.x, .22, rnd(1.7, 2.2), 0); const [x, y] = mouthOf(b), col = { apple: '#fbe9c0', bread: '#e9b368', cheese: '#f2c230', cookie: '#c98a45', drum: '#a8561f', soup: '#d9772b', cake: '#fbeff3', melon: '#e8485a' }[o.t]; for (let i = 0; i < 5; i++) bit(x, y, { v: 70, r: rnd(1.2, 2.6), c: col, k: 2, m: .7 });
  if (o.spike) { dose(b, o.spike); if (o.bites9 >= left) find('spiked'); } if (b.mind?.on) ate(b, o); const f = 1 - .5 / left; for (const p of o.pts) { const [cx, cy] = mid(o); p.x = cx + (p.x - cx) * f; p.y = cy + (p.y - cy) * f; p.r *= f; } if (o.w) { o.w *= f; o.h *= f; for (const s of S) if (s.a.b == o && s.b.b == o) s.l *= f; } if (o.R) o.R *= f; if (o.bites9 >= left) { if (b.hold9 == o.id) letGo9(b); if (held && held.p.b == o) held = null; gone(o); b.eating = 0; if (b.order9?.do == 'eat') b.order9 = null; }
}
// a syringe stuck into food
function spiking(b) { if (b.spike) return; const s = b.last?.find(c => c.drug && !c.used); if (!s) return; b.spike = s.drug; s.used = 1; say('stab', mid(b)[0], .4, 1.4); if (typeof tip == 'function') tip(THING[b.t].n + ' with ' + DRUG[s.drug].n.toLowerCase() + ' in it'); }
for (const k in FOOD) { const t = THING[k]; if (!t) continue; const was = t.tick; t.tick = (b, h) => { was?.(b, h); spiking(b); }; }
