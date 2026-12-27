// Nobody gets lost: whoever belongs to this room and ends up outside it, or sticks somewhere out of reach, comes back in. And the last few are pointed at.
'use strict';
let lostT = 0, fewT = 0;
const lastOnes = () => { const R = here || loaded.get('waves'); if (!R || P.dead || boss) return []; if (mode == 'waves') return left.length ? [] : M.filter(m => m.hp > 0); return mode == 'world' && !R.rest.length && fighting(R) ? M.filter(m => m.home == R.key && m.hp > 0) : []; };
// a place in the room that can be walked to from where you are, neither beside you nor at the far end if there is a choice
function placeFor(R) {
  let best = null, e = 1e9; const tries = R.spawns.map(s => [s[1], s[2], s[3]]); tries.push([R.X + R.W / 2, 0, R.Z + R.D / 2]); for (let i = 0; i < 24; i++) tries.push([rnd(R.X + 3, R.X + R.W - 3), 0, rnd(R.Z + 3, R.Z + R.D - 3)]);
  for (const [x, y, z] of tries) { const s = spotNear(x, z, y, 5); if (!s || s[0] < R.X + 1.5 || s[0] > R.X + R.W - 1.5 || s[2] < R.Z + 1.5 || s[2] > R.Z + R.D - 1.5) continue; const w = WAY[navAt(s[0], s[1] + .05, s[2])] ?? 9999, d = Math.hypot(s[0] - P.x, s[2] - P.z), c = Math.abs(d - 13) + (d < 7 ? 60 : 0) + (w < 9999 ? 0 : 200); if (c < e) { e = c; best = s; } } return best;
}
function fetch1(m, R) {
  const s = placeFor(R); if (!s) return; const smoke = () => { for (let i = 0; i < 14; i++) puff(m.x, m.y + m.h * .5, m.z, { v: 2.2, s: .4, c: [.5, 2.2, 1.6], a: .5, k: 1, m: .5 }); }; smoke(); m.x = s[0]; m.y = s[1] + (m.k.fly ? 1.6 : .02); m.z = s[2]; m.vx = m.vy = m.vz = 0; m.hop = m.flung = null; m.born = .55; m.awake = true; m.out = m.idle = 0; m.st = ''; m.at9 = null; smoke(); snd('arc', m.x, m.y, m.z, .7, .8);
}
function strays(dt) {
  if ((lostT -= dt) > 0) return; lostT = .4; const R = here || loaded.get('waves'); if (!R || P.dead || mode != 'waves' && !fighting(R)) { fewT = 0; return; }
  const mine = M.filter(m => (mode == 'waves' || m.home == R.key) && m.hp > 0 && !m.boss), few = mine.length + (mode == 'waves' ? left.length : R.rest.length) <= 3; fewT = few && lastOnes().length ? fewT + .4 : 0;
  for (const m of mine) {
    if (m.born > 0 || m.hop || m.flung) continue; const far = Math.hypot(m.x - P.x, m.z - P.z), seen = sees(m);
    const out = m.x < R.X || m.z < R.Z || m.x > R.X + R.W || m.z > R.Z + R.D || m.y < -LOW - 1 || m.y > TALL + 4; m.out = out ? (m.out || 0) + (seen ? .15 : .4) : 0;
    // one of the last few that you can't see and that doesn't come: first it wakes, then it is brought
    if (few) { if (!m.at9 || seen || far < 9 || Math.hypot(m.x - m.at9[0], m.z - m.at9[1]) > 2.5) { m.at9 = [m.x, m.z]; m.idle = 0; } else m.idle = (m.idle || 0) + .4; if (m.idle > 2.5) m.awake = true; } else m.idle = 0;
    if (m.out > 1.5 || m.idle > 7) fetch1(m, R);
  }
}
// where the last few are: arrows round the crosshair with the distance, for those you don't have before you
function pointers() {
  let e = $('#fd'); if (!e) { e = document.createElement('div'); e.id = 'fd'; $('#hud').append(e); } const L = fewT > 1.2 && !K.paused ? lastOnes().slice(0, 3).filter(m => { const a = Math.atan2(m.x - P.x, -(m.z - P.z)) + yaw, d = Math.hypot(m.x - P.x, m.z - P.z); m.dir9 = a; m.far9 = d; return !(Math.cos(a) > .9 && d < 24 && sees(m)); }) : [];
  while (e.children.length < L.length) { const q = document.createElement('div'); q.innerHTML = '<svg viewBox="0 0 24 24"><path d="M12 2 21 21 12 16.500 3 21z"/></svg><span></span>'; e.append(q); } while (e.children.length > L.length) e.lastChild.remove(); L.forEach((m, i) => { const q = e.children[i], t = Math.round(m.far9) + ' m' + (m.y - P.y > 3 ? ', above' : P.y - m.y > 3 ? ', below' : ''); q.style.rotate = m.dir9 * 180 / Math.PI + 'deg'; q.lastChild.style.rotate = -m.dir9 * 180 / Math.PI + 'deg'; if (q.lastChild.textContent != t) q.lastChild.textContent = t; });
}
