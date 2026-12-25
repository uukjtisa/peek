// What lies in the rooms of Peek-a-boo, and how long it takes to find out. A drawer's things come from the floor's own number,
// so they are the same however often you look. Rules only; needs boo-gear.js and boo-wounds.js.
'use strict';
const LOOT = (() => {
  const roll = s => { let a = s >>> 0; return () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; };
  // furniture you can look into, by its name in the world files
  const HOLDS = { desk: 'drawer', desk2: 'drawer', night: 'drawer', cabinet: 'files', shelf: 'files', lockers: 'locker', ward: 'clothes', wardrobe: 'clothes', parkas: 'clothes', crate: 'crate', cage: 'crate', sled: 'crate', pallet: 'boxes', boxes: 'boxes', linenbin: 'boxes', fridge: 'food', counter: 'food', mess: 'food', kiosk: 'food', machine: 'food', rack: 'computer', lab: 'computer', medcab: 'medicine', gurney: 'medicine', bed: 'clothes', bunk: 'locker', bench: 'tools', press: 'tools', gen: 'tools', valves: 'tools' };
  const SAY = { drawer: 'Drawer', files: 'Shelf', locker: 'Locker', clothes: 'Clothes', crate: 'Crate', boxes: 'Boxes', food: 'Kitchen things', computer: 'Computers', medicine: 'Medicine', tools: 'Tools', robot: 'Fallen robot', ground: 'On the floor' };
  // how big, how many things at most, how often there is nothing at all, and what: [kind, how likely beside the others, least, most]
  const T = {
    drawer: [4, 3, 3, .22, [['cash', 9, 15, 140], ['drive', 5], ['pills', 3, 1, 3], ['bandage', 3, 1, 3], ['watch', 1.1], ['a9', 4, 6, 30], ['card', .5], ['m9', 1.6], ['lens', .5]]],
    files: [4, 3, 2, .4, [['cash', 5, 10, 70], ['drive', 5], ['coffee', 1.6], ['bandage', 2, 1, 2], ['watch', .5], ['a9', 2, 5, 15]]],
    locker: [4, 5, 4, .15, [['a556', 5, 10, 45], ['a9', 5, 10, 50], ['a12', 4, 4, 16], ['m556', 2.4], ['m9l', 2], ['m9', 3], ['vest1', 2, 20, 60], ['helm1', 2, 8, 25], ['bandage', 4, 1, 3], ['medkit', 1.3, 80, 300], ['stim', 1], ['flash', 1.8], ['noise', 2], ['pistol', 1.4], ['rig2', .5], ['nvg', .35], ['a9p', 1, 5, 20]]],
    clothes: [4, 3, 3, .3, [['cash', 8, 20, 180], ['watch', 2.2], ['pills', 3, 1, 4], ['a9', 2, 4, 15], ['bandage', 2, 1, 2], ['laptop', .8], ['pistol', .5]]],
    crate: [5, 4, 4, .12, [['a556', 5, 15, 60], ['a12', 4, 6, 20], ['a6', 4, 10, 50], ['a556p', 1.4, 5, 25], ['servo', 4], ['emp', 1.5], ['flash', 2], ['noise', 2], ['mrx', 2.5], ['m556d', .5], ['vest2', .7, 30, 110], ['smg', .8], ['carbine', .4], ['shotgun', .8], ['bag2', .4], ['core', .5]]],
    boxes: [4, 4, 3, .3, [['servo', 4], ['coffee', 3], ['drive', 3], ['card', 1.4], ['laptop', 1], ['a9', 3, 10, 40], ['splint', 2], ['decoy', 1], ['bandage', 2, 1, 3]]],
    food: [4, 3, 3, .3, [['coffee', 6], ['cash', 3, 5, 60], ['pills', 1.6, 1, 3], ['bandage', 1.4, 1, 2]]],
    computer: [4, 3, 3, .25, [['drive', 7], ['card', 3], ['servo', 2], ['laptop', 1.4], ['memory', .7], ['lens', .8]]],
    medicine: [4, 3, 4, .12, [['bandage', 7, 1, 3], ['splint', 5], ['pills', 6, 1, 4], ['medkit', 2.6, 100, 300], ['stim', 2]]],
    tools: [4, 3, 3, .3, [['servo', 7], ['splint', 2], ['noise', 2], ['emp', .8], ['lens', 1.2], ['core', .4]]],
  };
  const choose = (L, r) => { let s = r() * L.reduce((a, q) => a + q[1], 0); for (const q of L) if ((s -= q[1]) < 0) return q; return L[0]; };
  // seed: any number that is this drawer's own. rich: how good the place is, 1 is usual
  function fill(kind, seed, rich = 1) { const t = T[kind], r = roll(seed); if (!t) return null; const b = box(t[0], t[1]); if (r() < t[3] / rich) return b; const n = 1 + Math.floor(r() * t[2] * Math.min(1.5, rich)); for (let i = 0; i < n; i++) { const [k, , lo, hi] = choose(t[4], r), g = GEAR[k], it = make(k, lo ? Math.round(lo + r() * (hi - lo)) : undefined); if (g.t == 'mag') it.load = r() < .6 ? [[{ '9': 'a9', '556': 'a556', '6': 'a6' }[g.cal], 1 + Math.floor(r() * g.cap)]] : []; if (g.t == 'gun') { const m = Object.keys(GEAR).find(m => GEAR[m].t == 'mag' && GEAR[m].fits.includes(k)); if (g.tube) it.load = [['a12', Math.floor(r() * g.tube) + 1]]; else if (r() < .7) it.mag = make(m, 0, { load: [[{ '9': 'a9', '556': 'a556', '6': 'a6' }[g.cal], 1 + Math.floor(r() * GEAR[m].cap)]] }); } stow(b, it); } return hide(b); }
  const hide = b => { for (const i of b.items) i.seen = 0; return b; }, robot = (kind, hits, rnd) => { const b = box(5, 6); for (const i of carried(kind, hits, rnd)) { delete i.seen; stow(b, i); } return hide(b); };
  // the places of a floor that hold something, once it is known where you can stand: reach(x, z) says whether you get there
  // At most 24, spread over the rooms: more would make searching a chore and money worth nothing
  const MOST = 24, spotsOf = (F, reach, rich = 1) => { const all = (F.spots || []).map(([name, x, z, t], i) => ({ name, kind: HOLDS[name], x, z, t, i, room: F.rooms.findIndex(m => x >= m.x0 && x < m.x1 && z >= m.z0 && z < m.z1), at: (F.seed * 31 + F.n * 977 + i * 7919 + 13) >>> 0 })).filter(s => s.kind && reach(s.x, s.z)).map(s => ({ s, o: roll(s.at ^ 0x5bd1)() })).sort((a, b) => a.o - b.o).map(q => q.s), L = [], per = {}; for (const n of [1, 2, 3, 99]) for (const s of all) if (L.length < MOST && !L.includes(s) && (per[s.room] || 0) < n) { per[s.room] = (per[s.room] || 0) + 1; L.push(s); }
    return L.map(s => ({ ...s, get box() { const b = fill(s.kind, s.at, rich); Object.defineProperty(this, 'box', { value: b, writable: true }); return b; } })); };   // filled when it is first opened
  // ---- searching: one thing after the other, from the top left. Stop and what you know stays known ----
  const next = b => b.items.filter(i => i.seen === 0).sort((p, q) => p.y - q.y || p.x - q.x)[0] || null, begin = b => { const i = next(b); return i ? { b, i, f: 0 } : null; };
  // returns what was found in this step, or null; s.i is null when nothing is left
  function step(s, dt, quick = 1) { if (!s?.i) return null; if (!s.b.items.includes(s.i)) { s.i = next(s.b); s.f = 0; return null; } s.f += dt * quick / searchTime(s.i); if (s.f < 1) return null; const i = s.i; i.seen = 1; s.i = next(s.b); s.f = 0; return i; }
  const takeOne = (b, i, into) => { if (i.seen === 0) return false; const at = [i.x, i.y, i.r]; take(b, i); if (stowAny(into, i)) return true; [i.x, i.y, i.r] = at; b.items.push(i); return false; }, takeAll = (b, into) => b.items.filter(i => i.seen !== 0).filter(i => takeOne(b, i, into)).length;
  return { HOLDS, SAY, T, fill, robot, hide, spotsOf, next, begin, step, takeOne, takeAll };
})();
