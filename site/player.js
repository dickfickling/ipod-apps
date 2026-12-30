// The player on the page: the real apps, compiled for the browser (site/build.py), with the screen, wheel, buttons, sound and
// files that the iPod would give them. No Apple software is involved.
const base = new URL('.', import.meta.url), at = p => new URL(p, base);
const ORDER = { PREVIOUS: 0, MENU: 1, PLAY: 2, NEXT: 3, SELECT: 4 }, STEPS = 96, SLIDE = [0, 4, 16, 36, 60, 84, 108, 132, 148, 156, 160];
const LEAVE = {}, text = new TextDecoder(), bytes = new TextEncoder();
// ---- the disk
const APPS = { 'Apps': ['Games/', 'Notes.app', 'Wikipedia.app'],
  'Apps/Games': ['Block Drop', 'Doom', 'Hard Drive', 'MAC-MAN', 'Pinball', 'Simon', 'Snake', 'Spin', 'Sudoku', 'Toad Road'].map(n => n + '.app') };
const NEEDS = {
  Doom: { 'Apps/Data/Doom/doom1.wad': 'files/freedoom.bin' },
  Wikipedia: Object.fromEntries(['info', 'text000', 'index00'].map(f => ['Apps/Data/Wikipedia/' + f, 'files/Wikipedia/' + f + '.bin'])),
  Notes: Object.fromEntries(['Buttons.txt', 'Read me first.txt', 'Recipes/Tortilla.txt'].map(f => ['Notes/' + f, 'notes/' + encodeURI(f)])),
};
const disk = new Map();
const folder = p => {
  if (APPS[p]) return APPS[p];
  const o = new Set();
  for (const k of disk.keys()) if (k.startsWith(p + '/')) { const r = k.slice(p.length + 1), i = r.indexOf('/'); o.add(i < 0 ? r : r.slice(0, i + 1)); }
  return [...o].sort((a, b) => a.localeCompare(b));
};
const kept = {                                                // what apps save; for this visit only if the browser won't keep it
  now: {}, key: (a, n) => 'ipodapps/' + a + '/' + n,
  get(k) { try { return localStorage.getItem(k) ?? this.now[k]; } catch { return this.now[k]; } },
  set(k, v) { this.now[k] = v; try { localStorage.setItem(k, v); } catch {} },
};
async function get(path, progress) {
  const r = await fetch(at(path));
  if (!r.ok) throw Error(path);
  const total = +r.headers.get('content-length'), parts = []; let got = 0;
  for (const s = r.body.getReader(); ;) { const { done, value } = await s.read(); if (done) break; parts.push(value); got += value.length; if (total) progress?.(Math.min(1, got / total)); }
  let b = new Blob(parts);
  const h = new Uint8Array(await b.slice(0, 2).arrayBuffer());  // the Doom file is packed
  if (h[0] === 0x1f && h[1] === 0x8b) b = await new Response(b.stream().pipeThrough(new DecompressionStream('gzip'))).blob();
  return new Uint8Array(await b.arrayBuffer());
}

export function player({ canvas, wheel, dot, buttons, onopen, onstate }) {
  let menu, app = null, name = '', going = null, muted = false, visible = true, smear = 0;
  // ---- an app
  const compiled = {};
  async function load(n) {
    compiled[n] ??= get('apps/' + encodeURIComponent(n) + '.wasm').then(b => WebAssembly.compile(b));
    let x, clock = 0, told = 0, began = performance.now();
    const mem = () => new Uint8Array(x.memory.buffer), str = p => { const m = mem(); let e = p; while (m[e]) e++; return text.decode(m.slice(p, e)); };
    const js = {
      millis: () => told = Math.max(told, clock + Math.min(2000, performance.now() - began) | 0),
      tone, click: () => tone(0, 0), launch: p => { queued = str(p).split('/').pop(); }, slide: d => { before = d ? 1 : -1; },
      save(p, d, s) { let o = ''; for (const b of mem().subarray(d, d + s)) o += String.fromCharCode(b); kept.set(kept.key(n, str(p)), btoa(o)); return 1; },
      load(p, d, s) {
        const v = kept.get(kept.key(n, str(p))); if (v == null) return 0;
        const o = atob(v); if (o.length !== s) return 0;
        const m = mem(); for (let i = 0; i < s; i++) m[d + i] = o.charCodeAt(i); return 1;
      },
      read_file(p, off, d, s) { const f = disk.get(str(p).replace(/^\//, '')); if (!f) return -1; const b = f.subarray(off, off + s); mem().set(b, d); return b.length; },
      list_folder(p, i, d, s) {
        const e = folder(str(p).replace(/^\//, ''))[i]; if (!e) return 0;
        const dir = e.endsWith('/'), b = bytes.encode(dir ? e.slice(0, -1) : e).subarray(0, s - 1), m = mem(); m.set(b, d); m[d + b.length] = 0; return dir ? 2 : 1;
      },
      protect(f) { const sp = x.__stack_pointer.value; try { x.__indirect_function_table.get(f)(); } catch (e) { if (e !== LEAVE) throw e; x.__stack_pointer.value = sp; } },
      leave() { throw LEAVE; },
    };
    x = (await WebAssembly.instantiate(await compiled[n], { js })).exports;
    const t = bytes.encode(n), m = mem(), q = x.name(); if (n !== 'menu') m.set(t, q);
    x.start(Math.random() * 2 ** 31 | 0);
    return { x, tick() { clock += 20; began = performance.now(); x.tick(hearing() ? 1 : 0); }, pixels: () => new Uint8Array(x.memory.buffer, x.screen(), 20480) };
  }
  // ---- opening and closing
  let queued = null, before = 0, opening = 0;
  async function open(n) {
    const turn = ++opening;
    going = { n, part: 0 }; name = n; onstate?.(n, 'loading');
    try {
      const need = Object.entries(NEEDS[n] || {}).filter(([k]) => !disk.has(k)), done = need.map(() => 0);
      await Promise.all(need.map(async ([k, u], i) => disk.set(k, await get(u, p => { done[i] = p; if (going) going.part = done.reduce((a, b) => a + b, 0) / need.length; }))));
      const a = await load(n);
      if (turn !== opening) return;
      if (app) app.x.stop();
      going = null; before = 1; app = a; steps = 0; onstate?.(n, 'open');
    } catch (e) { console.error(e); if (turn === opening) { going = { n, problem: true }; onstate?.(n, 'problem'); } }
  }
  function close() {
    opening++;
    if (app) { app.x.stop(); before = -1; }
    app = going = null; name = ''; queued = null; menu.x.back(); steps = 0; onstate?.('', 'open');
  }
  // ---- the screen
  const g = canvas.getContext('2d'), image = g.createImageData(160, 128), px = new Uint32Array(image.data.buffer);
  const shown = new Float32Array(20480), want = new Uint8Array(20480).fill(3), old = new Uint8Array(20480);
  const PAPER = [[191, 202, 181], [214, 232, 232]], INK = [[34, 40, 38], [20, 32, 40]];
  let slide = 0, slid = 0, settling = true, lit = 1, touched = 0;
  const pen = document.createElement('canvas').getContext('2d', { willReadFrequently: true });
  function message() {                                        // while something is being fetched
    pen.canvas.width = 160; pen.canvas.height = 128; pen.fillStyle = '#fff'; pen.fillRect(0, 0, 160, 128); pen.fillStyle = '#000'; pen.textAlign = 'center'; pen.font = 'bold 12px Helvetica,Arial,sans-serif';
    pen.fillText(going.n, 80, 40); pen.font = '11px Helvetica,Arial,sans-serif'; pen.fillText(going.problem ? "Couldn't load. Press Menu." : 'Loading', 80, 60);
    if (!going.problem) { pen.strokeRect(30.5, 72.5, 99, 8); pen.fillRect(32, 74, 96 * going.part, 6); }
    const d = pen.getImageData(0, 0, 160, 128).data; for (let i = 0; i < 20480; i++) want[i] = d[i * 4] >> 6;
    settling = true;
  }
  function paint(dt, t) {
    const a = app || menu;
    if (before && !slide) { old.set(want); slide = before; slid = t; before = 0; a.x.draw(); want.set(a.pixels()); }
    else if (going && !app) message();
    else if (a.x.draw()) { want.set(a.pixels()); settling = true; }
    let by = 160;
    if (slide) { by = SLIDE[Math.min(10, (t - slid) / 31 | 0)]; settling = true; if (by === 160 || calm.matches) { slide = 0; by = 160; } }
    const bright = +(t - touched < 12000); if (bright !== lit) { lit = bright; settling = true; }
    if (!settling) return;
    settling = false;
    const k = smear ? 1 - Math.exp(-dt / smear * 1.5) : 1, p = PAPER[lit], q = INK[lit], look = [0, 1, 2].map(c => p[c] - q[c]);
    for (let y = 0, i = 0; y < 128; y++) for (let x = 0; x < 160; x++, i++) {
      let v = want[i];
      if (by < 160 && y >= 19) { const s = slide > 0 ? x + by : x - by; v = slide > 0 ? s < 160 ? old[y * 160 + s] : want[y * 160 + s - 160] : s >= 0 ? old[y * 160 + s] : want[y * 160 + s + 160]; }
      const e = v / 3 - shown[i]; if (Math.abs(e) < .01) shown[i] = v / 3; else { shown[i] += e * k; if (k < 1) settling = true; }
      const f = shown[i]; px[i] = 255 << 24 | (q[2] + look[2] * f) << 16 | (q[1] + look[1] * f) << 8 | (q[0] + look[0] * f);
    }
    g.putImageData(image, 0, 0);
  }
  const calm = matchMedia('(prefers-reduced-motion:reduce)');
  // ---- time
  let last = 0, owed = 0, steps = 0;
  function frame(t) {
    requestAnimationFrame(frame);
    const dt = Math.min(100, t - last); last = t;
    if (!menu || document.hidden || !visible) return;
    if (!slide) for (owed = Math.min(owed + dt, 60); owed >= 20; owed -= 20) {
      const a = app || menu;
      if (steps && !going) { const n = Math.max(-12, Math.min(12, steps)); steps -= n; a.x.wheel(n); }
      if (app) { app.tick(); if (app.x.quitting()) { close(); break; } }
    }
    if (queued && !going) { const n = queued.replace(/\.app$/, ''); queued = null; open(n); }
    feed(); paint(dt, t);
  }
  // ---- sound
  let ctx = null, next = 0, gain, tones = 0;
  const hearing = () => ctx?.state === 'running' && !muted;
  function wake() {
    try {
      if (navigator.audioSession) navigator.audioSession.type = 'playback';
      if (!ctx) { ctx = new (self.AudioContext || self.webkitAudioContext)({ latencyHint: 'interactive' }); gain = ctx.createGain(); gain.connect(ctx.destination); gain.gain.value = muted ? 0 : 1; }
      if (ctx.state !== 'running') ctx.resume().catch(() => {});
    } catch {}
  }
  function tone(hz, ms) {                                     // 0: the click of a list
    if (!hearing()) return;
    const o = ctx.createOscillator(), v = ctx.createGain(), t = hz ? Math.max(ctx.currentTime, tones) : ctx.currentTime, d = hz ? ms / 1000 : .003;
    if (hz) tones = Math.min(t + d, ctx.currentTime + 1);
    o.type = 'square'; o.frequency.value = Math.min(hz || 900, 18000); v.gain.value = .05; o.connect(v).connect(gain); o.start(t); o.stop(t + d);
  }
  function feed() {
    if (!hearing() || !app) { next = 0; return; }
    if (next < ctx.currentTime + .005) next = ctx.currentTime + .05;
    while (next < ctx.currentTime + .08) {
      const p = app.x.samples(512); if (!p) { next = 0; return; }
      const s = new Int16Array(app.x.memory.buffer, p, 512), b = ctx.createBuffer(1, 512, 22050), d = b.getChannelData(0); for (let i = 0; i < 512; i++) d[i] = s[i] / 32768;
      const q = ctx.createBufferSource(); q.buffer = b; q.connect(gain); q.start(next); next += 512 / 22050;
    }
  }
  // ---- buttons and wheel
  function press(b, down) {
    touched = last; wake();
    if (!menu) return;
    if (going) { if (down && b === 1) close(); return; }
    const a = app || menu;
    if (!down) { a.x.release(b); return; }
    if (slide) slide = 0;
    a.x.button(b);
    if (app && app.x.quitting()) close();
    onstate?.(name, 'press');
  }
  const turn = (() => { let part = 0; return n => { touched = last; part += n; const w = Math.trunc(part); part -= w; steps = Math.max(-60, Math.min(60, steps + w)); }; })();
  for (const [k, b] of Object.entries(buttons)) {
    const i = ORDER[k]; let on = false;
    const up = () => { if (on) { on = false; b.classList.remove('on'); press(i, 0); } };
    b.addEventListener('pointerdown', e => { if (e.button) return; e.preventDefault(); e.stopPropagation(); try { b.setPointerCapture(e.pointerId); } catch {} b.focus({ preventScroll: true }); on = true; b.classList.add('on'); press(i, 1); });
    for (const n of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(n, up);
    b.addEventListener('click', e => { if (!e.detail && !keyed) { press(i, 1); setTimeout(() => press(i, 0), 80); } });   // a screen reader's press
    b.addEventListener('contextmenu', e => e.preventDefault());
  }
  let finger = null, angle = 0, keyed = false;
  const where = e => { const r = wheel.getBoundingClientRect(); return Math.atan2(e.clientY - r.top - r.height / 2, e.clientX - r.left - r.width / 2); };
  const mark = a => { dot.style.transform = `rotate(${a}rad) translateX(var(--reach))`; };
  mark(-Math.PI / 2);
  wheel.addEventListener('pointerdown', e => { if (finger !== null) return; e.preventDefault(); wake(); finger = e.pointerId; try { wheel.setPointerCapture(finger); } catch {} wheel.focus({ preventScroll: true }); mark(angle = where(e)); });
  wheel.addEventListener('pointermove', e => { if (e.pointerId !== finger) return; const a = where(e); let d = a - angle; d -= Math.round(d / 2 / Math.PI) * 2 * Math.PI; mark(angle = a); turn(d / 2 / Math.PI * STEPS); });
  for (const n of ['pointerup', 'pointercancel']) wheel.addEventListener(n, e => { if (e.pointerId === finger) finger = null; });
  wheel.addEventListener('wheel', e => { e.preventDefault(); turn(e.deltaY / 12); }, { passive: false });
  // the keyboard works while the player has the focus, so that the page still scrolls otherwise
  const KEYS = { Enter: 4, Escape: 1, m: 1, M: 1, ' ': 2, ArrowRight: 3, ArrowLeft: 0 }, down = new Set();
  const keys = (e, on) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    if (e.key in KEYS) {
      e.preventDefault(); keyed = true; setTimeout(() => keyed = false, 50);
      const b = KEYS[e.key], el = buttons[Object.keys(ORDER)[b]];
      if (on && !down.has(b)) { down.add(b); el.classList.add('on'); press(b, 1); } else if (!on && down.delete(b)) { el.classList.remove('on'); press(b, 0); }
    } else if (on && (e.key === 'ArrowDown' || e.key === 'ArrowUp')) { e.preventDefault(); const n = e.key === 'ArrowDown' ? 6 : -6; turn(n); mark(angle += n / STEPS * 2 * Math.PI); }
  };
  new IntersectionObserver(e => { visible = e[0].isIntersecting; if (!visible && ctx) ctx.suspend(); else if (visible && ctx) ctx.resume(); }).observe(canvas);
  document.addEventListener('visibilitychange', () => { if (ctx) document.hidden ? ctx.suspend() : ctx.resume(); });
  return {
    keys, turn, press, get name() { return name; },
    async boot() { menu = await load('menu'); touched = performance.now(); settling = true; requestAnimationFrame(frame); },
    async open(n) {
      wake(); touched = last;
      const game = APPS['Apps/Games'].indexOf(n + '.app'), row = game < 0 ? APPS.Apps.indexOf(n + '.app') : game;
      if (app) close();
      menu.x.choose(game < 0 ? 0 : 1, row);
      await open(n);
    },
    mute(on) { muted = on; if (gain) gain.gain.value = on ? 0 : 1; },
    smear(ms) { smear = ms; },
  };
}
