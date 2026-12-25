
// The slime disc. The liquid ring, the colours and the kick map come from their own Disc Visualizer. The record under your hand is Peek's own.
// The song itself keeps playing through the normal player; the record takes over only while it is held, spinning down or getting back to speed.
const slimeDeck = (api) => {
  const TURN = 200, TAIL = 0.02;   // a record at 33 and a third turns 200 degrees a second
  const { a, host, stage } = api;
  host.insertAdjacentHTML('afterbegin', `<div class="slm"><svg width="0" height="0" style="position:absolute"><filter id="goo" x="-10%" y="-10%" width="120%" height="120%" color-interpolation-filters="sRGB"><feGaussianBlur in="SourceGraphic" stdDeviation="5" result="blur"/><feColorMatrix in="blur" mode="matrix" values="1 0 0 0 0  0 1 0 0 0  0 0 1 0 0  0 0 0 22 -9" result="goo"/><feGaussianBlur in="goo" stdDeviation="9" result="glow"/><feMerge><feMergeNode in="glow"/><feMergeNode in="glow"/><feMergeNode in="goo"/></feMerge></filter></svg><canvas></canvas><canvas style="filter:url(#goo)"></canvas><canvas class="rec"></canvas></div>`);
  const [bg, slimeCv, fg] = host.querySelectorAll('.slm canvas');
  const WORKLET = `// The groove: the whole song in memory, read at any speed and either way. It ends where the song ends, like a record does.
registerProcessor('peek-record', class extends AudioWorkletProcessor {
  static parameterDescriptors = [{ name: 'speed', defaultValue: 0, minValue: -8, maxValue: 8, automationRate: 'k-rate' }];
  constructor() {
    super(); this.song = null; this.at = 0; this.speed = 0; this.told = false; this.blocks = 0;
    this.port.onmessage = ({ data }) => {
      if (data.type === 'load') { this.song = [data.left, data.right || data.left].map((b) => new Int16Array(b)); this.step = data.sampleRate / sampleRate; this.at = 0; }
      if (data.type === 'free') this.song = null;
      if (data.type === 'seek') this.at = data.position;
      this.told = false;
    };
  }
  // The curve through the four samples around a place (cubic Hermite), as -1 to 1
  static read(s, at) {
    const i = Math.floor(at), f = at - i, a = s[i - 1] ?? 0, b = s[i] ?? 0, c = s[i + 1] ?? 0, d = s[i + 2] ?? 0, in0 = (c - a) / 2, out0 = (d - b) / 2;
    return ((((2 * (b - c) + in0 + out0) * f + 3 * (c - b) - 2 * in0 - out0) * f + in0) * f + b) / 32768;
  }
  process(_, [out], { speed }) {
    if (!this.song) return true;
    const end = this.song[0].length - 1, goal = speed[0], glide = 1 - Math.exp(-1 / (sampleRate * 0.003));   // no clicks between two speeds
    for (let n = 0; n < out[0].length; n++) {
      this.speed += (goal - this.speed) * glide;
      if (Math.abs(this.speed) > 1e-4) for (let c = 0; c < out.length; c++) out[c][n] = this.constructor.read(this.song[c % 2], this.at);
      this.at = Math.min(end, Math.max(0, this.at + this.speed * this.step));
    }
    if (this.at >= end && goal > 0 && !this.told) { this.told = true; this.port.postMessage({ type: 'ended' }); }
    if (++this.blocks % 8 === 0) this.port.postMessage({ type: 'pos', position: this.at });
    return true;
  }
});`;
  let audioCtx = null, analyser = null, node = null, deckGain = null, loadedFor = null, loading = false, later = null;
  const state = { angle: 0, speed: 0, playing: false, held: '', letGo: false, position: 0, length: 0, sourceSR: 44100, posAt: 0, kicks: null, baseBpm: null };

  // ----- the record takes over, and gives back -----
  let on = false, giving = 0;
  const target = () => (state.playing ? a.playbackRate : 0);
  const heardAt = () => state.position / state.sourceSR + state.speed * ((performance.now() - state.posAt) / 1000);
  const now = () => (on ? Math.max(0, Math.min(state.length / state.sourceSR, heardAt())) : a.currentTime);
  const ramp = (g, v, s) => { const p = g.gain, t = audioCtx.currentTime; p.cancelScheduledValues(t); p.setValueAtTime(p.value, t); p.linearRampToValueAtTime(v, t + s); };
  function take() {
    if (on) { giving++; ramp(deckGain, 1, TAIL); ramp(api.song(), 0, TAIL); a.pause(); return true; }
    if (!node || loadedFor !== api.name) return false;
    state.playing = !a.paused; const t = a.currentTime; on = true; giving++;
    state.position = t * state.sourceSR; state.posAt = performance.now(); state.speed = target(); lastHeard = null;
    node.port.postMessage({ type: 'seek', position: state.position }); node.parameters.get('speed').value = state.speed;
    ramp(deckGain, 1, TAIL); ramp(api.song(), 0, TAIL); a.pause(); api.changed(); return true;
  }
  let lag = 0.03;   // how long the player needs from "play" to sound, measured each time
  async function give() {
    const mine = ++giving; if (!on) return;
    if (!state.playing) { a.currentTime = now(); on = false; ramp(deckGain, 0, TAIL); ramp(api.song(), 1, TAIL); node.parameters.get('speed').value = 0; api.changed(); return; }
    const at = now() + 0.35 * a.playbackRate; if (at >= state.length / state.sourceSR - 0.2) { setTimeout(() => { if (mine === giving && on) { on = false; ramp(deckGain, 0, TAIL); ramp(api.song(), 1, TAIL); node.parameters.get('speed').value = 0; api.ended(); } }, 300); return; }
    a.currentTime = at; await new Promise((r) => { a.addEventListener('seeked', r, { once: true }); setTimeout(r, 1500); }); if (mine !== giving) return;
    const wait = (at - now()) / a.playbackRate - lag; if (wait > 0) await new Promise((r) => setTimeout(r, wait * 1000)); if (mine !== giving) return;
    const asked = performance.now(); try { await a.play(); } catch { return; } if (mine !== giving) { a.pause(); return; }
    const t0 = a.currentTime; while (a.currentTime <= t0 && performance.now() - asked < 300) await new Promise(requestAnimationFrame); if (mine !== giving) return;
    lag = Math.max(0, Math.min(0.2, lag + (now() - a.currentTime) / a.playbackRate * 0.5)); on = false; ramp(deckGain, 0, 0.04); ramp(api.song(), 1, 0.04);
    setTimeout(() => { if (!on) node.parameters.get('speed').value = 0; }, 80); api.changed();
  }
  // Speed 1 is normal. Held, the record goes as fast as the hand. Let go, it eases to where it should be: quickly after a scratch, slowly on pause
  const hand = [];   // where the hand was in the last moments: [time, degrees turned]
  const handSpeed = () => {
    const t = performance.now(); while (hand.length > 2 && t - hand[0][0] > 45) hand.shift();
    if (hand.length < 2 || t - hand.at(-1)[0] > 60) return 0;   // held still
    const [t0, d0] = hand[0], [t1, d1] = hand.at(-1); return t1 - t0 < 4 ? state.speed : (d1 - d0) / (t1 - t0) * 1000 / TURN;
  };
  function step(dt) {
    if (state.held) { state.speed = handSpeed(); if (on && node) node.parameters.get('speed').value = state.speed; return; }   // a hand that rests stops the song
    const goal = on ? target() : a.paused ? 0 : a.playbackRate, ease = !on ? 0.25 : state.letGo ? 0.13 : state.playing ? 0.36 : 0.72;
    state.speed = goal + (state.speed - goal) * Math.exp(-dt / ease);
    if (on && giving !== handed && Math.abs(state.speed - goal) < 0.017) { state.speed = goal; state.letGo = false; give(); handed = giving; }
    if (!goal && Math.abs(state.speed) < 0.0006) state.speed = 0;
    state.angle += state.speed * TURN * dt * (on ? 1 : api.feel?.('spin') ?? 1);
    if (on && node) node.parameters.get('speed').value = state.speed;
  }
  let handed = -1;
  // ----- the song, whole, in memory: that is what can be scratched -----
  async function load(bytes, name) {
    if (loading) { later = [bytes, name]; return; } if (loadedFor === name || !audioCtx) return; loading = true;
    try {
      if (!node) {
        await audioCtx.audioWorklet.addModule('data:text/javascript;base64,' + btoa(unescape(encodeURIComponent(WORKLET))));
        node = new AudioWorkletNode(audioCtx, 'peek-record', { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2] });
        node.port.onmessage = (e) => { const d = e.data; if (d.type === 'pos') { state.position = d.position; state.posAt = performance.now(); } else if (d.type === 'ended' && on && !state.held) { on = false; giving++; ramp(deckGain, 0, TAIL); ramp(api.song(), 1, TAIL); node.parameters.get('speed').value = 0; api.ended(); } };
        deckGain = audioCtx.createGain(); deckGain.gain.value = 0; node.connect(deckGain); api.plug(deckGain);
      }
      const b = await audioCtx.decodeAudioData(bytes); if (name !== api.name) throw 0;   // another song by now
      const whole = async (x) => { const o = new Int16Array(x.length); for (let i = 0; i < x.length;) { for (const e = Math.min(x.length, i + 2e6); i < e; i++) { const s = x[i] * 32768; o[i] = s > 32767 ? 32767 : s < -32768 ? -32768 : s; } await new Promise((r) => setTimeout(r)); } return o.buffer; };
      const left = await whole(b.getChannelData(0)), right = b.numberOfChannels > 1 ? await whole(b.getChannelData(1)) : null; if (name !== api.name) throw 0;
      state.length = b.length; state.sourceSR = b.sampleRate; node.port.postMessage({ type: 'load', left, right, sampleRate: b.sampleRate }, right ? [left, right] : [left]); loadedFor = name;
    } catch (e) { if (e) console.warn('[deck]', e); } loading = false; if (later) { const l = later; later = null; if (l[1] === api.name) load(...l); }
  }
  // ----- kicks and tempo, from a small copy of the song (8 kHz is plenty below 150 Hz) -----
  async function learnBeats(buffer) {
    const offline = new OfflineAudioContext(1, buffer.length, buffer.sampleRate), src = offline.createBufferSource(); src.buffer = buffer;
    const lp = offline.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 150; lp.Q.value = 1; src.connect(lp).connect(offline.destination); src.start(0);
    const data = (await offline.startRendering()).getChannelData(0), sr = buffer.sampleRate;
    const k = kicksOf(data, sr); return { k: Array.from(k.pos, (p) => +(p / sr).toFixed(3)), s: Array.from(k.str, (v) => Math.round(v * 99)), b: bpmOf(data, sr) };
  }
  function bpmOf(data, sr) {
    // How strongly the low end rises, 100 times a second, laid over itself: the beat is the distance at which it fits best
    const hop = Math.round(sr / 100), n = Math.floor(data.length / hop), rise = new Float32Array(n); let before = 0;
    for (let k = 0; k < n; k++) { let e = 0; for (let i = k * hop, z = i + hop; i < z; i++) e += data[i] * data[i]; e = Math.sqrt(e / hop); rise[k] = Math.max(0, e - before); before = e; }
    const mean = rise.reduce((p, q) => p + q, 0) / (n || 1); if (n < 400 || !mean) return null;
    const fit = (lag) => { const i = Math.floor(lag), f = lag - i; let s = 0; for (let k = 0; k + i + 1 < n; k++) s += (rise[k] - mean) * (rise[k + i] * (1 - f) + rise[k + i + 1] * f - mean); return s / (n - i); };
    let best = 0, top = 0; for (let b = 70; b <= 180; b += 0.5) { const lag = 6000 / b, s = fit(lag) + 0.5 * fit(lag * 2) + 0.25 * fit(lag * 4); if (s > top) { top = s; best = b; } }
    return best ? Math.round(best) : null;
  }
  function kicksOf(data, sr) {
    const hop = Math.round(sr * 0.0116), n = Math.floor(data.length / hop);
    const env = new Float32Array(n), le = new Float32Array(n), od = new Float32Array(n);
    let peak = 0;
    for (let k = 0; k < n; k++) {
      let s = 0; for (let i = k * hop, e = i + hop; i < e; i++) s += data[i] * data[i];
      env[k] = Math.sqrt(s / hop); if (env[k] > peak) peak = env[k];
      le[k] = Math.log(env[k] + 1e-5);
      od[k] = k >= 2 ? Math.max(0, le[k] - le[k - 2]) : 0;
    }
    const W2 = Math.round(sr * 0.4 / hop), gap = Math.round(sr * 0.18 / hop);
    const pos = [], str = [];
    let last = -1e9;
    for (let k = 1; k < n - 1; k++) {
      if (od[k] < od[k - 1] || od[k] < od[k + 1] || k - last < gap) continue;
      let m = 0, c = 0; for (let j = Math.max(0, k - W2); j < Math.min(n, k + W2); j++) { m += od[j]; c++; } m /= c;
      let v = 0; for (let j = Math.max(0, k - W2); j < Math.min(n, k + W2); j++) v += (od[j] - m) ** 2; v = Math.sqrt(v / c);
      // look ahead a few hops for the energy peak this onset leads into
      let ep = 0; for (let j = k; j < Math.min(n, k + 6); j++) ep = Math.max(ep, env[j]);
      if (od[k] > m + 1.4 * v && od[k] > 0.25 && ep > peak * 0.18) {
        pos.push((k - 1) * hop); str.push(Math.min(1, 0.45 + 0.55 * ep / peak)); last = k;
      }
    }
    return { pos: Float64Array.from(pos), str: Float32Array.from(str) };
  }


  // ----- where the disc sits -----
  const disc = { x: 0, y: 0, r: 100 }, SLIME_SCALE = 0.5, bgx = bg.getContext('2d'), sx = slimeCv.getContext('2d'), fx = fg.getContext('2d');
  let W = 0, H = 0, DPR = 1, coverImg = null;
  function resize() {
    const box = host.getBoundingClientRect(), s = stage.getBoundingClientRect(); if (!box.width || !s.width) return;
    DPR = api.light?.() ? 1 : Math.min(2, window.devicePixelRatio || 1); W = box.width; H = box.height;
    for (const c of [bg, fg]) { c.width = W * DPR; c.height = H * DPR; } slimeCv.width = Math.ceil(W * SLIME_SCALE); slimeCv.height = Math.ceil(H * SLIME_SCALE);
    disc.x = s.left - box.left + s.width / 2; disc.y = s.top - box.top + s.height / 2; const avail = Math.max(120, Math.min(s.height, s.width));
    disc.r = api.big() ? avail * 0.38 : Math.min(50 + Math.min(W, H) * 0.14, avail * 0.42); disc.r *= api.feel?.('size') ?? 1; computeWalls(); buildArt(); initParticles();
  }
  // ----- Palette: k-means on the cover, sorted dark → light -----
  let pal = { dark: [20, 40, 36], mid: [70, 120, 105], light: [200, 235, 225] };
  const rgb = (c, a = 1) => `rgba(${c[0] | 0},${c[1] | 0},${c[2] | 0},${a})`;
  const lum = (c) => 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
  function liftTo(c, minL) {   // brighten a colour (keeping its hue) until its luminance >= minL
    const L = lum(c); if (L >= minL) return c;
    if (L < 1) return [minL, minL, minL];
    const k = minL / L; return c.map((v) => Math.min(255, v * k));
  }
  function pickPalette(img) {
    const S = 48, c = document.createElement('canvas'); c.width = c.height = S;
    const g = c.getContext('2d'); g.drawImage(img, 0, 0, S, S);
    const d = g.getImageData(0, 0, S, S).data, px = [];
    for (let i = 0; i < d.length; i += 4) px.push([d[i], d[i + 1], d[i + 2]]);
    const K = 5;
    const sorted = px.slice().sort((a, b) => lum(a) - lum(b));   // seed across the brightness range
    let cent = Array.from({ length: K }, (_, k) => sorted[Math.floor((k + 0.5) * sorted.length / K)].slice());
    const cnt = new Array(K).fill(0);
    for (let it = 0; it < 10; it++) {
      const sum = Array.from({ length: K }, () => [0, 0, 0]); cnt.fill(0);
      for (const p of px) {
        let b = 0, bd = 1e9;
        for (let k = 0; k < K; k++) { const q = cent[k], dd = (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 + (p[2] - q[2]) ** 2; if (dd < bd) { bd = dd; b = k; } }
        sum[b][0] += p[0]; sum[b][1] += p[1]; sum[b][2] += p[2]; cnt[b]++;
      }
      for (let k = 0; k < K; k++) if (cnt[k]) cent[k] = sum[k].map((v) => v / cnt[k]);
    }
    const cl = cent.map((c, k) => ({ c, n: cnt[k] })).filter((o) => o.n > px.length * 0.04).sort((a, b) => lum(a.c) - lum(b.c));
    if (!cl.length) return;
    const pick = (f) => cl[Math.min(cl.length - 1, Math.round(f * (cl.length - 1)))].c;
    pal = { dark: liftTo(pick(0), 45), mid: liftTo(pick(0.5), 110), light: liftTo(pick(1), 200) };
  }

  // Thumbnails often put the real artwork as a square in the middle of a
  // plain backdrop. Find it: the bounding box of pixels that differ from the
  // border colour. Falls back to the centre square.
  let artBox = null;
  function detectArtBox(img) {
    const S = 160, sc = S / Math.max(img.width, img.height);
    const w = Math.round(img.width * sc), h = Math.round(img.height * sc);
    const c = document.createElement('canvas'); c.width = w; c.height = h;
    const g = c.getContext('2d'); g.drawImage(img, 0, 0, w, h);
    const d = g.getImageData(0, 0, w, h).data;
    const at = (x, y) => { const i = (y * w + x) * 4; return [d[i], d[i + 1], d[i + 2]]; };
    const diff = (a, b) => Math.abs(a[0] - b[0]) + Math.abs(a[1] - b[1]) + Math.abs(a[2] - b[2]);
    const isArt = (x, y) => {   // differs from the nearest border pixel on its row and column
      const p = at(x, y);
      return diff(p, at(0, y)) > 60 && diff(p, at(w - 1, y)) > 60 && diff(p, at(x, 0)) > 60 && diff(p, at(x, h - 1)) > 60;
    };
    const rows = new Array(h).fill(0), cols = new Array(w).fill(0);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (isArt(x, y)) { rows[y]++; cols[x]++; }
    const span = (arr, len, other) => {
      let a = 0, b = len - 1;
      while (a < len && arr[a] < other * 0.15) a++;
      while (b > a && arr[b] < other * 0.15) b--;
      return [a, b];
    };
    const [x0, x1] = span(cols, w, h), [y0, y1] = span(rows, h, w);
    const bw = x1 - x0, bh = y1 - y0;
    if (bw < w * 0.25 || bh < h * 0.25 || (bw > w * 0.95 && bh > h * 0.95)) return null;
    const side = Math.min(bw, bh) / sc, cx = (x0 + x1) / 2 / sc, cy = (y0 + y1) / 2 / sc;
    return { x: cx - side / 2, y: cy - side / 2, side };
  }

  let bgArt = null, discArt = null;
  function buildArt() {
    if (!W) return;
    const own = api.back?.(W, H);   // the user's choice of background; without one it is the cover, as ever
    bgArt = own || document.createElement('canvas');
    const bw = Math.ceil(W / 2), bh = Math.ceil(H / 2);
    if (!own) { bgArt.width = bw; bgArt.height = bh; }
    const b = bgArt.getContext('2d');
    if (own) { } else if (coverImg) {
      const s = Math.max(bw / coverImg.width, bh / coverImg.height) * 1.15;
      b.filter = 'blur(14px)';
      b.drawImage(coverImg, (bw - coverImg.width * s) / 2, (bh - coverImg.height * s) / 2, coverImg.width * s, coverImg.height * s);
      b.filter = 'none';
    } else { b.fillStyle = rgb(pal.dark); b.fillRect(0, 0, bw, bh); }
    const v = b.createRadialGradient(bw / 2, bh / 2, 0, bw / 2, bh / 2, Math.hypot(bw, bh) / 2);
    v.addColorStop(0, 'rgba(0,0,0,.35)'); v.addColorStop(1, 'rgba(0,0,0,.8)');
    if (!own) { b.fillStyle = v; b.fillRect(0, 0, bw, bh); }

    // Disc: the picture itself, centre-cropped square, clipped round. No rim.
    const R = disc.r, S = Math.ceil(R * 2 * DPR);
    discArt = document.createElement('canvas'); discArt.width = discArt.height = S;
    const g = discArt.getContext('2d');
    g.beginPath(); g.arc(S / 2, S / 2, S / 2, 0, Math.PI * 2); g.clip();
    if (coverImg) {
      if (artBox === undefined || artBox === null || artBox.img !== coverImg) {
        const box = detectArtBox(coverImg);
        const side = Math.min(coverImg.width, coverImg.height);
        artBox = box || { x: (coverImg.width - side) / 2, y: (coverImg.height - side) / 2, side };
        artBox.img = coverImg;
      }
      // inset slightly so rounded art corners / edge anti-aliasing never show
      const ins = artBox.side * 0.03;
      g.drawImage(coverImg, artBox.x + ins, artBox.y + ins, artBox.side - 2 * ins, artBox.side - 2 * ins, 0, 0, S, S);
    } else { g.fillStyle = rgb(pal.dark); g.fillRect(0, 0, S, S); }
  }


  // ----- what is heard right now -----
  const FFT = 2048, BINS = FFT / 2, snapQ = [], freq = new Float32Array(BINS);
  function sampleAudio(nowMs) {
    if (!analyser) return false; const s = snapQ.length > 24 ? snapQ.shift() : { freq: new Float32Array(BINS) }; analyser.getFloatFrequencyData(s.freq); s.t = nowMs; snapQ.push(s);
    const lat = ((audioCtx.outputLatency || 0) + (audioCtx.baseLatency || 0)) * 1000; let pick = snapQ[0]; for (const q of snapQ) { if (q.t <= nowMs - lat) pick = q; else break; } freq.set(pick.freq); return true;
  }
  const fluxHist = [];
  let prevBass = 0, kick = 0, bassLevel = 0, beatCount = 0, lastBeat = 0;

  let lastHeard = null; const heardPosition = () => now() - (on ? (audioCtx.outputLatency || 0) : 0);
  function lowerBound(arr, x) { let lo = 0, hi = arr.length; while (lo < hi) { const m = (lo + hi) >> 1; if (arr[m] < x) lo = m + 1; else hi = m; } return lo; }
  function fireKicks(nowMs) {
    if (!state.kicks) return;
    const h = heardPosition(nowMs), K = state.kicks;
    if (lastHeard !== null && Math.abs(h - lastHeard) < 0.4) {
      const a = Math.min(h, lastHeard), b = Math.max(h, lastHeard);
      let best = 0;
      for (let i = lowerBound(K.pos, a); i < K.pos.length && K.pos[i] < b; i++) best = Math.max(best, K.str[i]);
      if (best > 0) { kick = Math.max(kick, best); lastBeat = nowMs; beatCount++; onBeat(best); }
    }
    lastHeard = h;
  }
  const mag = (db) => (db === -Infinity ? 0 : Math.pow(10, db / 20));
  function binOf(hz) { return Math.max(1, Math.min(BINS - 1, Math.round(hz / (audioCtx.sampleRate / FFT)))); }
  function analyse(nowMs, dt) {
    const b0 = binOf(35), b1 = binOf(130);
    let bass = 0; for (let i = b0; i <= b1; i++) bass += mag(freq[i]); bass /= (b1 - b0 + 1);
    const flux = Math.max(0, bass - prevBass); prevBass = bass;
    fluxHist.push(flux); if (fluxHist.length > 60) fluxHist.shift();
    let m = 0; for (const f of fluxHist) m += f; m /= fluxHist.length;
    let v = 0; for (const f of fluxHist) v += (f - m) ** 2; v = Math.sqrt(v / fluxHist.length);
    if (state.kicks) fireKicks(nowMs);
    else if (flux > m + 1.5 * v && flux > 0.004 && nowMs - lastBeat > 110) {   // fallback until the kick map is ready
      kick = Math.min(1, 0.55 + flux * 25); lastBeat = nowMs; beatCount++; onBeat(kick);
    }
    kick *= Math.exp(-dt / 0.14);
    const bl = Math.min(1, bass * 9);
    bassLevel = bl > bassLevel ? bl : bassLevel + (bl - bassLevel) * (1 - Math.exp(-dt / 0.12));   // instant attack
  }

  // ----- the liquid ring -----
  const N = 144, P = 24;   // P = spectrum bands across half a wave
  const disp = new Float32Array(N), vel = new Float32Array(N);
  const raw = new Float32Array(N), drive = new Float32Array(N), band = new Float32Array(P + 1);
  const wallLim = new Float32Array(N), splashCool = new Float32Array(N), room = new Float32Array(N).fill(1e9), room1 = new Float32Array(N); let texts = [];
  const drops = [];
  const waves = [];   // { a: centre angle on the ring (rad), hw: half-width (rad), gain, env, live }
  let wallHits = 0, lastWaveAt = 0;
  let power = 1;   // how strong the wave is: the user's choice, and calmer beside lyrics
  let ringRot = 0;   // follows the platter, slower — scratching drags the wave round too
  const TAU = Math.PI * 2;
  const nodeAngle = (i) => (i / N) * TAU - Math.PI / 2 + ringRot;
  const ringAngle = (i) => (i / N) * TAU;   // angle in the ring's own frame (waves live here)
  function baseR() { return disc.r; }
  function computeWalls() {   // distance from the disc edge to the screen edge along each node's ray
    for (let i = 0; i < N; i++) {
      const a = nodeAngle(i), cx = Math.cos(a), cy = Math.sin(a);
      const tx = cx > 1e-6 ? (W - disc.x) / cx : cx < -1e-6 ? -disc.x / cx : Infinity;
      const ty = cy > 1e-6 ? (H - disc.y) / cy : cy < -1e-6 ? -disc.y / cy : Infinity;
      wallLim[i] = Math.min(tx, ty) - 2 - baseR();
      // Words beside the disc: how far the ring may come towards them on this ray. It bends away there, it never splats against them.
      let near = 1e9; for (const t of texts) { const [t0, t1] = through(t, cx, cy); if (t1 > 0 && t0 <= t1) near = Math.min(near, Math.max(0, t0)); }
      room1[i] = near >= 1e9 ? 1e9 : Math.max(baseR() * 0.035, near - baseR() * 1.14);
    }
    // no steps where a text begins: the free side eases into the narrow one
    for (let i = 0; i < N; i++) { let m = 1e9; for (let j = -9; j <= 9; j++) m = Math.min(m, room1[(i + j + N) % N] + Math.abs(j) * baseR() * 0.045); room[i] = m; }
  }
  function through(t, cx, cy) { let a = -1e9, b = 1e9; for (const [o, d, lo, hi] of [[disc.x, cx, t[0], t[2]], [disc.y, cy, t[1], t[3]]]) { if (Math.abs(d) < 1e-6) { if (o < lo || o > hi) return [1, 0]; continue; } const p = (lo - o) / d, q = (hi - o) / d; a = Math.max(a, Math.min(p, q)); b = Math.min(b, Math.max(p, q)); } return [a, b]; }
  const held1 = (i) => { const d = disp[i], m = room[i]; return m > 1e8 || d <= 0 ? d : m * Math.tanh(d / m); };
  function nodePos(i, scale = 1, add = 0) {
    const a = nodeAngle(i), r = baseR() + add + held1(i) * scale;
    return [disc.x + Math.cos(a) * r, disc.y + Math.sin(a) * r, a];
  }
  const angDist = (a, b) => { let d = (a - b) % TAU; if (d > Math.PI) d -= TAU; if (d < -Math.PI) d += TAU; return d; };

  // Kick-size classes from the track's own kick map: top 10% → 3 waves, next 20% → 2.
  let kickP70 = 2, kickP90 = 2, kickRef = null;
  function kickClasses() {
    if (!state.kicks || kickRef === state.kicks) return;
    kickRef = state.kicks;
    const s = Array.from(state.kicks.str).sort((a, b) => a - b);
    if (s.length) { kickP70 = s[Math.floor(s.length * 0.7)]; kickP90 = s[Math.floor(s.length * 0.9)]; }
  }
  function spawnWaves(count, big) {
    for (const w of waves) w.live = false;   // old waves let go and fade out
    const taken = waves.filter((w) => w.env > 0.3).map((w) => w.a);
    const placed = [];
    for (let n = 0; n < count; n++) {
      let a = 0;
      for (let tries = 0; tries < 30; tries++) {   // random spot, kept apart from the others
        a = Math.random() * TAU;
        const minSep = placed.length ? TAU / (count + 1.5) : 0.9;
        if (placed.every((p) => Math.abs(angDist(a, p)) > minSep) && taken.every((p) => Math.abs(angDist(a, p)) > 0.6)) break;
      }
      placed.push(a);
      waves.push({ a, hw: (big ? 0.7 : 0.6) + Math.random() * 0.2, gain: big ? 1.15 : 1, env: 1, live: true });
    }
    if (waves.length > 12) waves.splice(0, waves.length - 12);
    lastWaveAt = performance.now();
  }
  function waveWindow(i, w) {   // 0..1 Hann window of wave w at node i, plus position across it (0 crest → 1 flank)
    const d = Math.abs(angDist(ringAngle(i), w.a));
    if (d >= w.hw) return null;
    const u = d / w.hw;
    return [0.5 * (1 + Math.cos(Math.PI * u)), u];
  }

  const GK = [0.1, 0.2, 0.4, 0.2, 0.1];   // light ring blur — kills single-node spikes
  function computeDrive(dt) {
    // One log-spaced spectrum, 40 Hz → 14 kHz, across P+1 bands.
    const lo = Math.log(40), hi = Math.log(14000);
    for (let k = 0; k <= P; k++) {
      const f0 = Math.exp(lo + (hi - lo) * (k / P)), f1 = Math.exp(lo + (hi - lo) * ((k + 1) / P));
      const b0 = binOf(f0), b1 = Math.max(b0, binOf(f1));
      let s = -Infinity; for (let i = b0; i <= b1; i++) s = Math.max(s, freq[i]);
      const v = Math.max(0, Math.min(1, (s + 62 + (k / P) * 22) / 48));   // dB → 0..1, tilted so highs live
      band[k] = v * v * v;
    }
    // No kicks for a while (intro, breakdown)? Drift the wave somewhere new anyway.
    if (!waves.some((w) => w.live) || performance.now() - lastWaveAt > 2600) spawnWaves(1, false);
    // Envelopes: the current wave holds at a floor so it keeps playing the
    // spectrum; replaced ones fade out.
    for (let k = waves.length - 1; k >= 0; k--) {
      const w = waves[k];
      const floor = w.live ? 0.6 : 0;
      w.env = floor + (w.env - floor) * Math.exp(-dt / (w.live ? 0.35 : 0.12));
      if (!w.live && w.env < 0.01) waves.splice(k, 1);
    }
    raw.fill(0);
    for (const w of waves) {
      for (let i = 0; i < N; i++) {
        const win = waveWindow(i, w); if (!win) continue;
        const v = band[Math.round(win[1] * P)] * win[0] * w.env * w.gain;
        if (v > raw[i]) raw[i] = v;
      }
    }
    const rel = 1 - Math.exp(-dt / 0.09);
    for (let i = 0; i < N; i++) {
      let s = 0; for (let j = 0; j < GK.length; j++) s += raw[(i + j - 2 + N) % N] * GK[j];
      drive[i] = s > drive[i] ? s : drive[i] + (s - drive[i]) * rel;   // instant attack, quick release
    }
  }
  function onBeat(strength) {
    kickClasses();
    const count = strength >= kickP90 ? 3 : strength >= kickP70 ? 2 : 1;
    spawnWaves(count, count > 1);
    // Small swell of the whole circle, big shove where the new waves are.
    for (let i = 0; i < N; i++) {
      let win = 0;
      for (const w of waves) if (w.live) { const ww = waveWindow(i, w); if (ww) win = Math.max(win, ww[0]); }
      vel[i] += strength * disc.r * power * (0.5 + (count > 1 ? 4.2 : 3.2) * win);
    }
  }
  function spawnSplash(i, speed) {
    const [x, y, a] = nodePos(i);
    const count = 2 + Math.floor(Math.random() * 3);
    for (let c = 0; c < count; c++) {
      const tang = (Math.random() * 2 - 1) * speed * 0.9;
      drops.push({
        x, y, anchor: i,
        vx: -Math.sin(a) * tang - Math.cos(a) * speed * (0.1 + Math.random() * 0.25),
        vy:  Math.cos(a) * tang - Math.sin(a) * speed * (0.1 + Math.random() * 0.25),
        r: disc.r * (0.04 + Math.random() * 0.05), age: 0, life: 0.18 + Math.random() * 0.25,
        wob: Math.random() * 6.28,
      });
    }
    if (drops.length > 90) drops.splice(0, drops.length - 90);
  }
  function stepSlime(dt) {
    const steps = 4, h = dt / steps;
    const K = 55, C = 8, T = 3400, PUSH = 190;
    for (let i = 0; i < N; i++) splashCool[i] -= dt;
    for (let s = 0; s < steps; s++) {
      for (let i = 0; i < N; i++) {
        const l = disp[(i + N - 1) % N], r = disp[(i + 1) % N];
        const target = (drive[i] * disc.r + bassLevel * disc.r * 0.1) * power;
        let acc = -K * disp[i] - C * vel[i] + T * (l + r - 2 * disp[i]) / 4;
        if (target > disp[i]) acc += PUSH * (target - disp[i]) * 6;   // music pushes outward only
        vel[i] += acc * h;
      }
      for (let i = 0; i < N; i++) {
        disp[i] += vel[i] * h;
        if (disp[i] > wallLim[i]) {   // reached the screen edge: splat
          if (vel[i] > disc.r * 0.8 && splashCool[i] <= 0) { spawnSplash(i, vel[i]); splashCool[i] = 0.3; wallHits++; }
          disp[i] = wallLim[i]; vel[i] = -vel[i] * 0.15;
        }
        if (disp[i] < -disc.r * 0.01) { disp[i] = -disc.r * 0.01; vel[i] *= -0.3; }
      }
    }
    // Droplets: brief free flight + slide along the screen edge, then the tendril reels them home.
    for (let k = drops.length - 1; k >= 0; k--) {
      const d = drops[k];
      d.age += dt;
      const [ax, ay] = nodePos(d.anchor);
      if (d.age > d.life) {
        const pull = 38 * Math.min(1, (d.age - d.life) * 3);   // grip strengthens like it's alive
        d.vx += (ax - d.x) * pull * dt; d.vy += (ay - d.y) * pull * dt;
        d.vx *= Math.exp(-dt * 6); d.vy *= Math.exp(-dt * 6);
        d.wob += dt * 9;
      } else {
        d.vx *= Math.exp(-dt * 4); d.vy *= Math.exp(-dt * 4);
      }
      d.x += d.vx * dt; d.y += d.vy * dt;
      if (d.x < 0) { d.x = 0; if (d.vx < 0) d.vx *= -0.2; }
      if (d.x > W) { d.x = W; if (d.vx > 0) d.vx *= -0.2; }
      if (d.y < 0) { d.y = 0; if (d.vy < 0) d.vy *= -0.2; }
      if (d.y > H) { d.y = H; if (d.vy > 0) d.vy *= -0.2; }
      for (const t of texts) if (d.x > t[0] && d.x < t[2] && d.y > t[1] && d.y < t[3]) { const o = [d.x - t[0], t[2] - d.x, d.y - t[1], t[3] - d.y], m = Math.min(...o); if (m === o[0]) { d.x = t[0]; d.vx *= -0.3; } else if (m === o[1]) { d.x = t[2]; d.vx *= -0.3; } else if (m === o[2]) { d.y = t[1]; d.vy *= -0.3; } else { d.y = t[3]; d.vy *= -0.3; } }
      if (d.age > d.life + 0.1 && Math.hypot(d.x - ax, d.y - ay) < d.r + 4) {
        vel[d.anchor] += disc.r * 1.2;   // reabsorbed — a ripple where it lands
        drops.splice(k, 1);
      } else if (d.age > 4) drops.splice(k, 1);
    }
  }
  function ringPath(scale, add) {
    sx.beginPath();
    const pts = []; for (let i = 0; i < N; i++) pts.push(nodePos(i, scale, add));
    sx.moveTo((pts[N - 1][0] + pts[0][0]) / 2, (pts[N - 1][1] + pts[0][1]) / 2);
    for (let i = 0; i < N; i++) {
      const p = pts[i], q = pts[(i + 1) % N];
      sx.quadraticCurveTo(p[0], p[1], (p[0] + q[0]) / 2, (p[1] + q[1]) / 2);
    }
    sx.closePath();
  }
  function drawSlime() {
    const S = SLIME_SCALE, R = disc.r;
    sx.setTransform(1, 0, 0, 1, 0, 0);
    sx.clearRect(0, 0, slimeCv.width, slimeCv.height);
    sx.setTransform(S, 0, 0, S, 0, 0);
    // Three nested layers in the cover's colours, light outside → dark inside.
    sx.fillStyle = rgb(pal.light);
    ringPath(1.0, R * 0.11); sx.fill();
    for (const d of drops) {   // droplets + tendrils belong to the outer layer
      const [ax, ay] = nodePos(d.anchor);
      const dist = Math.hypot(d.x - ax, d.y - ay);
      const thick = Math.max(R * 0.014, d.r * 0.55 * Math.min(1, R * 0.5 / (dist + 1)));
      const n = Math.max(2, Math.ceil(dist / (thick * 1.1)));
      const nxp = -(d.y - ay) / (dist + 1e-3), nyp = (d.x - ax) / (dist + 1e-3);
      const sway = Math.sin(d.wob) * dist * 0.18;
      if (d.age > d.life * 0.5) for (let j = 1; j < n; j++) {
        const u = j / n, bend = Math.sin(u * Math.PI) * sway;
        sx.beginPath();
        sx.arc(ax + (d.x - ax) * u + nxp * bend, ay + (d.y - ay) * u + nyp * bend, thick * (1 - 0.35 * Math.sin(u * Math.PI)), 0, Math.PI * 2);
        sx.fill();
      }
      sx.beginPath(); sx.arc(d.x, d.y, d.r * (1 + 0.15 * Math.sin(d.wob * 1.7)), 0, Math.PI * 2); sx.fill();
    }
    sx.fillStyle = rgb(pal.mid);  ringPath(0.7, R * 0.07); sx.fill();
    sx.fillStyle = rgb(pal.dark); ringPath(0.42, R * 0.035); sx.fill();
  }

  // ----- Particles drifting out from the disc -----
  let parts = [];
  function initParticles() {
    parts = [];
    const n = Math.round((W * H) / 9000 * (api.feel?.('dots') ?? 1) * (api.light?.() ? 0.5 : 1));
    for (let i = 0; i < n; i++) parts.push(newParticle(true));
  }
  function newParticle(anywhere) {
    const a = Math.random() * Math.PI * 2;
    const d = anywhere ? Math.random() * Math.hypot(W, H) * 0.5 : disc.r * (1 + Math.random() * 0.5);
    return { a, d, s: 20 + Math.random() * 60, z: 0.3 + Math.random() * 0.7, tw: Math.random() * 6.28 };
  }
  function drawBg(dt) {
    bgx.setTransform(DPR, 0, 0, DPR, 0, 0);
    bgx.fillStyle = '#000'; bgx.fillRect(0, 0, W, H);
    if (bgArt) {
      const z = 1.03 + kick * 0.035 + bassLevel * 0.01, w = W * z, h = H * z;
      bgx.globalAlpha = 0.85 + kick * 0.15;
      bgx.drawImage(bgArt, (W - w) / 2, (H - h) / 2, w, h);
      bgx.globalAlpha = 1;
    }
    const boost = 1 + bassLevel * 6 + kick * 10;
    bgx.globalCompositeOperation = 'lighter';
    for (let i = 0; i < parts.length; i++) {
      const p = parts[i];
      p.d += p.s * p.z * boost * dt; p.tw += dt * 3;
      if (p.d > Math.hypot(W, H) * 0.6) { parts[i] = newParticle(false); continue; }
      const x = disc.x + Math.cos(p.a) * p.d, y = disc.y + Math.sin(p.a) * p.d;
      const r = (0.6 + p.z * 1.6) * (1 + kick * 0.8);
      bgx.fillStyle = rgb(i & 1 ? pal.light : pal.mid, (0.2 + 0.4 * p.z) * (0.7 + 0.3 * Math.sin(p.tw)));
      bgx.beginPath(); bgx.arc(x, y, r, 0, Math.PI * 2); bgx.fill();
    }
    bgx.globalCompositeOperation = 'source-over';
  }

  // ----- Disc: the picture, spinning with the platter physics -----
  function drawDisc() {
    fx.setTransform(DPR, 0, 0, DPR, 0, 0);
    fx.clearRect(0, 0, W, H);
    if (!discArt) return;
    const R = disc.r, pulse = 1 + kick * 0.045 + bassLevel * 0.02;
    fx.save();
    fx.translate(disc.x, disc.y); fx.scale(pulse, pulse); fx.rotate(state.angle * Math.PI / 180);
    fx.drawImage(discArt, -R, -R, R * 2, R * 2);
    fx.restore();
  }


  // ----- the hand on the record -----
  const bearing = (e) => { const b = host.getBoundingClientRect(); return Math.atan2(e.clientY - b.top - disc.y, e.clientX - b.left - disc.x) * 180 / Math.PI; };
  const onDisc = (e) => { const b = host.getBoundingClientRect(), dx = e.clientX - b.left - disc.x, dy = e.clientY - b.top - disc.y; return dx * dx + dy * dy <= disc.r * disc.r; };
  const grab = (how) => { take(); state.held = how; hand.length = 0; hand.push([performance.now(), 0]); host.classList.add('held'); api.draw(); };
  const drop = () => { state.speed = handSpeed(); state.held = ''; state.letGo = state.playing; handed = -1; host.classList.remove('held'); api.draw(); };
  const pull = (by) => { state.angle += by; hand.push([performance.now(), hand.at(-1)[1] + by]); if (node) node.parameters.get('speed').value = state.speed = handSpeed(); };
  let at0 = 0, rest = 0;
  host.addEventListener('pointerdown', (e) => {
    if (e.button || !api.hands() || e.target.closest('button,.ly') || !onDisc(e)) return;
    host.setPointerCapture(e.pointerId); clearTimeout(rest); at0 = bearing(e); grab('hand');
  });
  host.addEventListener('pointermove', (e) => {
    host.classList.toggle('over', api.hands() && onDisc(e)); if (state.held !== 'hand') return;
    const now0 = bearing(e); pull(((now0 - at0) % 360 + 540) % 360 - 180); at0 = now0;   // the short way round
  });
  for (const k of ['pointerup', 'pointercancel', 'lostpointercapture']) host.addEventListener(k, () => { if (state.held === 'hand') drop(); });
  host.addEventListener('wheel', (e) => {   // two fingers on a touchpad, or the wheel
    if (e.ctrlKey || !api.hands() || e.target.closest('.ly') || state.held === 'hand' || (!state.held && !onDisc(e))) return; e.preventDefault(); e.stopPropagation();
    if (!state.held) grab('wheel'); const px = [1, 18, 600][e.deltaMode]; pull((e.deltaX + e.deltaY / 2) * px * 0.7);
    clearTimeout(rest); rest = setTimeout(() => { if (state.held === 'wheel') drop(); }, 120);
  }, { passive: false });
  // ----- one frame, called by the player's own loop. True while something still moves -----
  let lastT = 0, size0 = '';
  function frame(t) {
    const dt = Math.min(0.05, lastT ? (t - lastT) / 1000 : 0.016); lastT = t; const s = stage.getBoundingClientRect(), z = [host.clientWidth, host.clientHeight, s.left, s.top, s.width, s.height, +api.big()].map(Math.round).join(); if (z !== size0) { size0 = z; resize(); } if (!W) return true;
    step(dt); if ((on || !a.paused) && sampleAudio(t)) { analyse(t, dt); computeDrive(dt); } else { kick *= 0.9; bassLevel *= 0.9; for (let i = 0; i < N; i++) drive[i] *= 0.9; }
    texts = api.texts?.() || []; power = api.wave?.() ?? 1;
    ringRot = state.angle * 0.12 * Math.PI / 180; computeWalls(); stepSlime(dt);
    const shake = kick > 0.6 ? (kick - 0.6) * 6 * (api.feel?.('shake') ?? 1) : 0, ox = (Math.random() - 0.5) * shake, oy = (Math.random() - 0.5) * shake; for (const c of [bg, slimeCv, fg]) c.style.transform = shake ? `translate(${ox}px,${oy}px)` : '';
    drawBg(dt); drawSlime(); drawDisc(); let m = Math.abs(state.speed); if (m < 0.0015) for (const v of vel) if (Math.abs(v) > 0.6) { m = 1; break; } return on || m >= 0.0015 || drops.length > 0 || kick > 0.02; }
  // another disc is drawn elsewhere: only the record's turning is kept here. How far the hand has turned it, in degrees, and whether it still moves
  function turn(t, x, y, r) { const dt = Math.min(0.05, lastT ? (t - lastT) / 1000 : 0.016); lastT = t; disc.x = x; disc.y = y; disc.r = r; size0 = ''; const was = state.angle, free = !on; step(dt); return { by: free ? 0 : state.angle - was, more: on || Math.abs(state.speed) >= 0.0015 }; }
  return { get disc() { return disc; }, redo: resize, frame, turn, load, learnBeats, now,
    beats(f) { state.kicks = { pos: Float64Array.from(f.k), str: Float32Array.from(f.s, (v) => v / 99) }; lastHeard = null; state.baseBpm = f.b || null; },
    free() { if (node) node.port.postMessage({ type: 'free' }); loadedFor = null; },
    // another song from here: the record lets go at once
    fresh() { giving++; handed = giving; if (on) { on = false; ramp(deckGain, 0, TAIL); ramp(api.song(), 1, TAIL); node.parameters.get('speed').value = 0; } state.playing = false; state.held = ''; state.letGo = false; state.kicks = null; state.baseBpm = null; lastHeard = null; this.free(); },
    get on() { return on; }, get playing() { return state.playing; }, get ready() { return !!node && loadedFor === api.name; }, get bpm() { return state.baseBpm; }, state,
    start(ctx, tap) { audioCtx = ctx; analyser = ctx.createAnalyser(); analyser.fftSize = FFT; analyser.smoothingTimeConstant = 0; tap(analyser); },
    cover(img) { coverImg = img; if (img) { try { pickPalette(img); } catch {} } buildArt(); },
    toggle() { if (!on && !take()) return false; state.playing = !state.playing; state.letGo = false; handed = -1; api.changed(); api.draw(); return true; },   // the record slows to a stop, and gets back up to speed
    seek(t) { if (!on) return false; state.position = t * state.sourceSR; state.posAt = performance.now(); lastHeard = null; giving++; handed = -1; node.port.postMessage({ type: 'seek', position: state.position }); return true; },
    halt() { if (on) { state.playing = false; state.speed = 0; give(); } }, wake() { lastT = 0; } };
};
