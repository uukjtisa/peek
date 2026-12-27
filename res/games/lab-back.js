// Turning time back: a picture of everything is kept thirty times a second, for the last fourteen seconds, and shown the other way round while the key is held.
'use strict';
const BACK = { film: [], on: false, wait: 0, rate: 1, at: 0, snd: 0, k: 0 }, BACKMAX = 420, backEl = document.createElement('div'); backEl.id = 'back9'; backEl.innerHTML = '<span class="ic">&#xEB9E;</span><b></b><i></i>'; backEl.hidden = true; document.body.append(backEl);
function filmStep(dt) {
  if ((BACK.wait -= dt) > 0) return; BACK.wait = P.length > 900 ? 1 / 10 : P.length > 420 ? 1 / 18 : 1 / 30; const n = Math.min(fx.length, 130), F = new Float32Array(n * 4), C9 = new Array(n); for (let i = 0; i < n; i++) { const f = fx[fx.length - n + i]; F[i * 4] = f.x; F[i * 4 + 1] = f.y; F[i * 4 + 2] = f.r; F[i * 4 + 3] = f.a || 0; C9[i] = f; }
  BACK.film.push({ t: T, w: pack(), F, C9, m: marks.length, s: splats.length, r: runs.length, d: BACK.wait }); if (BACK.film.length > BACKMAX) BACK.film.shift();
}
function backGo(on) { if (on == BACK.on) return; if (on && BACK.film.length < 3) { tip('There is nothing to turn back yet'); return; } BACK.on = on; BACK.at = BACK.k = 0; BACK.rate = 1; held = null; swing1 = null; down = null; fx = []; if (on) { did(); shut4(); BACK.all = BACK.film.length; } else { quiet = {}; deja(); later(); } backEl.hidden = !on; document.body.classList.toggle('back9', on); if (!on) say('stab', cam.x, .4, .7, 0); }
function backStep(d) {
  if (!BACK.on) return false; BACK.rate = Math.min(3.2, BACK.rate + d * .55); BACK.at += d * BACK.rate; let s = null; while (BACK.film.length > 1 && BACK.at > BACK.film.at(-1).d) { s = BACK.film.pop(); BACK.at -= s.d; } if (BACK.film.length <= 1) { s = BACK.film[0] || s; }
  if (s) { const c9 = chosen, p9 = placeNow; unpack(s.w); if (placeNow != p9) lookAt1?.(); chosen = c9; T = s.t; marks.length = Math.min(marks.length, s.m); splats.length = Math.min(splats.length, s.s); runs.length = Math.min(runs.length, s.r); fx = s.C9.map((f, i) => ({ ...f, x: s.F[i * 4], y: s.F[i * 4 + 1], r: s.F[i * 4 + 2], a: s.F[i * 4 + 3], l: Math.min(f.m * .5, f.l ?? 0) })); for (const b of B) bound(b); }
  if ((BACK.snd -= d) < 0) { BACK.snd = .13; K.play('swing', { v: .16, p: .45 + BACK.rate * .28 + rnd(.05), room: .3 }); } backEl.children[1].textContent = BACK.film.length > 1 ? 'Turning time back' : 'That is as far as it goes'; backEl.children[2].style.width = BACK.film.length / Math.max(1, BACK.all) * 100 + '%'; return true;
}
