// Peek-a-boo starts here: home first, then a raid, then home again. The keys, the pause page, and what stands on the screen if you want it there.
'use strict';
K.binds('boo', { forward: ['Forward', 'KeyW'], back: ['Back', 'KeyS'], left: ['Left', 'KeyA'], right: ['Right', 'KeyD'], leanl: ['Lean left', 'KeyQ'], leanr: ['Lean right', 'KeyE'], run: ['Run', 'ShiftLeft'], crouch: ['Crouch', 'KeyC'], use: ['Use, open, look into', 'KeyF'], load: ['Reload', 'KeyR'], check: ['Look into the magazine', 'KeyT'], heal: ['Treat a wound', 'KeyH'], lamp: ['Lamp', 'KeyL'], night: ['Night vision', 'KeyN'], drone: ['Drone, hold to hack', 'KeyG'], order: ['Order your robot', 'KeyY'], tab: ['Tablet', 'KeyM'], bag: ['Bag', 'Tab'], throw_: ['Throw', 'KeyV'], stick: ['Helmet on a stick', 'KeyB'] });
partsOn = true;
const say = (t, sec = 2.6) => { const e = $('#hint'); e.textContent = t; e.style.opacity = t ? 1 : 0; clearTimeout(say.t); if (t) say.t = setTimeout(() => { e.style.opacity = 0; }, sec * 1000); };
toolSays = s => say(s, 3.2); told = null;
const people = () => RAID.people(), again = () => RAID.home(), back1 = () => { K.pause(false); lock(); };
const rest = () => K.pause(true, { title: BASE.placeName(NIGHT), tabs: { game: ['E7FC', 'Raid', () => RAID.about()] }, acts: [['Go on', back1], ['Give up', () => K.pause(true, { title: 'Give up?', html: '<p>You lose what you wear and carry, as if you had fallen. Your stash and the safe pocket stay yours.</p>', acts: [['Keep playing', back1], ['Give up', () => { K.pause(false); RAID.how = ['You gave up', 'You left everything behind and ran.']; gone1(); }]] })]], three: 1 });
runOver = o => RAID.fell(o); BASE.raid = (h, n, kit1) => RAID.start(h, n, kit1);
const loop = K.run(dt => { if (BASE.on) return; step(dt); RAID.step(dt); }, d => { draw(d); RAID.hud(); curtain?.(d); });
// dark until the graphics card has seen everything once and the pictures come smoothly
let curtain = (() => { const e = document.createElement('div'); let t = 0, good = 0, warm = 0; e.id = 'curtain'; e.innerHTML = '<b>Peek-a-boo</b>'; document.body.append(e); return d => { t += d; if (!BASE.on) return; if (!warm && ((SUIT.on || SUIT.off) && (CREW.on || CREW.off) || t > 6)) { warm = 1; HALL.warm = 4; return; } if (!warm || HALL.warm) return; good = d < .03 ? good + 1 : Math.max(0, good - 2); if (good < 14 && t < 9) return; curtain = null; e.classList.add('up'); setTimeout(() => e.remove(), 700); }; })();
begin().then(() => BASE.look()).then(() => BASE.open());
K.ready('pistol', 'glass', 'carpet', 'step', 'foot', 'servo', 'rifle', 'poweroff', 'ting', 'shell', 'cloth', 'alert', 'magout', 'magin', 'latch', 'creak', 'crack', 'arc', 'zap', 'ringing', 'tick', 'click'); G.warm();
