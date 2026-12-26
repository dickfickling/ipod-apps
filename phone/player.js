// The page: the emulator's core, the screen, the keys and wheel, the sound, and the disk kept between visits.
import { make, files, patched, firmwareOf, Disk } from './disk.js';
import { WASM, PATCH, BUNDLED } from './assets.js';
const $ = id => document.getElementById(id), unbase = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));

// ---- the disk, kept in the browser in 64 KB pieces
const db = new Promise((ok, no) => {
  const r = indexedDB.open('ipodapps', 1);
  r.onupgradeneeded = () => r.result.createObjectStore('disk');
  r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error);
}).catch(() => null);
async function store(mode, work) {
  const d = await db;
  if (!d) return;
  return new Promise((ok, no) => { const t = d.transaction('disk', mode), r = work(t.objectStore('disk')); t.oncomplete = () => ok(r); t.onerror = t.onabort = () => no(t.error); });
}
async function loadDisk() {
  const keys = { r: null }, vals = { r: null };
  await store('readonly', s => { s.getAllKeys().onsuccess = e => keys.r = e.target.result; s.getAll().onsuccess = e => vals.r = e.target.result; }).catch(() => {});
  if (!keys.r?.length) return null;
  const d = new Disk(new Map(keys.r.map((k, i) => [k, vals.r[i]])));
  d.dirty.clear();
  return d;
}
let saving = false;
async function save(fresh) {
  if (!disk || saving && !fresh || !fresh && !disk.dirty.size) return;
  saving = true;
  const some = [...disk.dirty]; disk.dirty.clear();
  try { await store('readwrite', s => { if (fresh) s.clear(); for (const b of some) s.put(disk.blocks.get(b), b); }); }
  catch { some.forEach(b => disk.dirty.add(b)); }
  saving = false;
}
setInterval(save, 1500);
addEventListener('pagehide', () => save());

// ---- the iPod
let disk = null, core = null, memory, now = 0;
const module = WebAssembly.compile(unbase(WASM));
async function start() {
  core = null;
  const d = disk, mem = () => new Uint8Array(x.memory.buffer);
  let x;
  ({ exports: x } = await WebAssembly.instantiate(await module, { host: {
    disk_len: () => d.len(),
    disk_read: (off, p, n) => d.read(off, mem().subarray(p, p + n)),
    disk_write: (off, p, n) => d.write(off, mem().subarray(p, p + n)),
  } }));
  if (x.init(1, -1, 0)) throw Error("The iPod's software didn't load.");
  if (!$('phones').checked) x.phones(0);
  if ($('hold').checked) x.hold(1);
  memory = x.memory; now = due = 0; asked = 1; steps = 0; next = 0; core = x;
}

// ---- time: the iPod follows the clock, and waits rather than hurries when the phone can't keep up
let steps = 0, due = 0, last = 0, spent = 0, did = 0, since = 0;
const LANGUAGE = 1366652591, BOOT = 4e6, SLICE = 2000;
function frame(t) {
  requestAnimationFrame(frame);
  const dt = Math.min(100, t - last); last = t;
  if (!core || document.hidden) return;
  const began = performance.now(), booting = now < BOOT, from = now;
  // a slice can run past its end, so keep count of where the clock is; lean 1% to keep the sound's queue even
  const queue = ctx?.state === 'running' && core.audio_on() ? next - ctx.currentTime : .06;
  due = Math.max(due + dt * 1000 * (queue > .09 ? .99 : queue < .04 ? 1.01 : 1), now - 5e4);
  const goal = booting ? now + 5e5 : due;
  while (now < goal) {
    if (steps) { const d = Math.sign(steps); core.wheel(d); steps -= d; }
    now = Math.max(now, core.now_us()) + SLICE; core.run_until(now);
    if (performance.now() - began > (booting ? 14 : 30)) break;
  }
  if (booting || due > now + 1e5) due = now;
  sound(); draw(dt); english();
  if (booting) return;
  spent += performance.now() - began; did += now - from; since += dt;
  if (since > 1000) {
    const s = Math.round(did / since / 10), l = Math.round(spent / since * 100);
    $('speed').textContent = (s < 97 ? 'Running at ' + s + '%, ' : 'Full speed, ') + l + '% busy';
    spent = did = since = 0;
  }
}

// A new iPod asks for a language each time until it has slept once. Answer English.
let asked = 0;
const title = () => new Uint8Array(memory.buffer, core.screen_ptr(), 160 * 15).reduce((h, x) => (h * 31 + x) >>> 0, 7);
function english() {
  if (asked === 1 && now > 1.5e6 && title() === LANGUAGE) { asked = 2; const c = core; c.key(0, 1); setTimeout(() => c.key(0, 0), 120); }
  if (now > 1e7) asked = 2;
}

// ---- the screen
const lcd = $('lcd').getContext('2d'), image = lcd.createImageData(160, 128), px = new Uint32Array(image.data.buffer);
const shown = new Float32Array(160 * 128), look = [[], []];
[[[188, 198, 176], [28, 34, 32]], [[222, 238, 240], [14, 26, 34]]].forEach(([a, b], k) => {
  for (let i = 0; i < 256; i++) look[k][i] = [0, 1, 2].reduce((v, c) => v | Math.round(a[c] + (b[c] - a[c]) * i / 255) << 8 * c, 255 << 24) >>> 0;
});
let settling = true, wasLit = -1;
function draw(dt) {
  const changed = core.screen_changed(), lit = core.backlight();
  if (lit !== wasLit) { $('player').classList.toggle('lit', !!lit); wasLit = lit; settling = true; }
  if (!changed && !settling) return;
  const p = new Uint8Array(memory.buffer, core.screen_ptr(), 20480), smear = +$('smear').value, k = smear ? 1 - Math.exp(-dt / smear * 1.5) : 1, c = look[lit];
  settling = false;
  for (let i = 0; i < 20480; i++) {
    const want = p[i] * 85, d = want - shown[i];
    if (Math.abs(d) < 2) shown[i] = want; else { shown[i] += d * k; if (k < 1) settling = true; }
    px[i] = c[shown[i] | 0];
  }
  lcd.putImageData(image, 0, 0);
}

// ---- sound: the headphones' samples, and the little speaker's square waves
let ctx = null, next = 0;
function wake() {
  try {
    if (navigator.audioSession) navigator.audioSession.type = 'playback';   // iPhone: play with the ringer off
    ctx ??= new (self.AudioContext || self.webkitAudioContext)({ sampleRate: 44100, latencyHint: 'interactive' });
    if (ctx.state !== 'running') ctx.resume().catch(() => {});
  } catch {}
}
function sound() {
  const n = core.audio_take(), tones = core.tones_take();
  if (!ctx || ctx.state !== 'running') return;
  if (n >= 4 && $('phones').checked) {
    const s = new Int16Array(memory.buffer.slice(core.audio_ptr(), core.audio_ptr() + n)), len = n >> 2, b = ctx.createBuffer(2, len, 44100);
    const l = b.getChannelData(0), r = b.getChannelData(1);
    for (let i = 0; i < len; i++) { l[i] = s[i * 2] / 32768; r[i] = s[i * 2 + 1] / 32768; }
    if (next < ctx.currentTime + .005 || next > ctx.currentTime + .4) next = ctx.currentTime + .06;
    const q = ctx.createBufferSource(); q.buffer = b; q.connect(ctx.destination); q.start(next); next += len / 44100;
  }
  if (tones) for (const v = new Float64Array(memory.buffer, core.tones_ptr(), tones * 3), a = [...v]; a.length;) {
    const [at, hz, len] = a.splice(0, 3), t = ctx.currentTime + .02 + Math.max(0, at - now + 17000) / 1e6;
    const o = ctx.createOscillator(), g = ctx.createGain();
    o.type = 'square'; o.frequency.value = Math.min(hz, 18000); g.gain.value = .05; o.connect(g).connect(ctx.destination); o.start(t); o.stop(t + len / 1e6);
  }
}

// ---- keys and wheel
const key = (k, down) => { core?.key(k, down ? 1 : 0); };
for (const b of document.querySelectorAll('[data-k]')) {
  const k = +b.dataset.k; let held = false;
  const up = () => { if (held) { held = false; b.classList.remove('on'); key(k, 0); } };
  b.addEventListener('pointerdown', e => { e.preventDefault(); e.stopPropagation(); wake(); try { b.setPointerCapture(e.pointerId); } catch {} held = true; b.classList.add('on'); key(k, 1); });
  b.addEventListener('pointerup', up); b.addEventListener('pointercancel', up);
}
const wheel = $('wheel'), dot = $('dot'), STEPS = 96;
let finger = null, angle = 0, turned = 0;
const where = e => { const r = wheel.getBoundingClientRect(); return Math.atan2(e.clientY - r.top - r.height / 2, e.clientX - r.left - r.width / 2); };
const mark = a => { dot.style.transform = `translate(${Math.cos(a) * 465}%,${Math.sin(a) * 465}%)`; };
mark(-Math.PI / 2);
wheel.addEventListener('pointerdown', e => { if (finger !== null) return; e.preventDefault(); wake(); finger = e.pointerId; try { wheel.setPointerCapture(finger); } catch {} angle = where(e); mark(angle); });
wheel.addEventListener('pointermove', e => {
  if (e.pointerId !== finger) return;
  const a = where(e); let d = a - angle; d -= Math.round(d / 2 / Math.PI) * 2 * Math.PI; angle = a; mark(a);
  turn(d / 2 / Math.PI * STEPS);
});
const turn = n => { turned += n; const w = Math.trunc(turned); turned -= w; steps = Math.max(-60, Math.min(60, steps + w)); };
for (const n of ['pointerup', 'pointercancel']) wheel.addEventListener(n, e => { if (e.pointerId === finger) finger = null; });
wheel.addEventListener('wheel', e => { e.preventDefault(); turn(e.deltaY / 12); }, { passive: false });
const BOARD = { Enter: 0, Escape: 1, m: 1, ' ': 2, ArrowRight: 3, ArrowLeft: 4 };
for (const [n, down] of [['keydown', 1], ['keyup', 0]]) addEventListener(n, e => {
  if ($('box').open || e.metaKey || e.ctrlKey) return;
  if (e.key in BOARD) { e.preventDefault(); wake(); if (!e.repeat) key(BOARD[e.key], down); }
  else if (down && (e.key === 'ArrowDown' || e.key === 'ArrowUp')) { e.preventDefault(); turn(e.key === 'ArrowDown' ? 6 : -6); }
});
document.addEventListener('contextmenu', e => e.preventDefault());
document.addEventListener('touchmove', e => { if (!e.target.closest('dialog')) e.preventDefault(); }, { passive: false });
document.addEventListener('visibilitychange', () => { if (document.hidden) save(); else wake(); });

// ---- files and settings
const box = $('box'), say = t => { $('say').textContent = t; };
const place = n => /\.wad$/i.test(n) ? '/Apps/Data/Doom/doom1.wad' : /\.app$/i.test(n) ? '/Apps/' + n : null;
const bundled = () => Object.entries(BUNDLED).map(([p, b]) => [p, unbase(b)]);
function show() {
  $('first').hidden = !!disk; $('later').hidden = $('more').hidden = !disk;
  $('picklabel').textContent = disk ? 'Add files' : 'Choose files';
  if (disk) {
    const mine = [...files(disk).keys()].filter(p => p.startsWith('/Apps/') && !p.includes('/System/') && /\.(app|wad)$/i.test(p)).sort();
    $('list').replaceChildren(...mine.map(p => {
      const li = document.createElement('li'), b = document.createElement('button');
      li.append(p.slice(6)); b.textContent = 'Remove'; b.setAttribute('aria-label', 'Remove ' + p.slice(6));
      b.onclick = () => change(m => m.delete(p), p.slice(6) + ' removed.');
      li.append(b); return li;
    }));
  }
  if (!box.open) box.showModal();
}
async function change(edit, done, firmware) {
  try {
    const m = disk ? files(disk) : new Map();
    if (firmware) for (const [p, b] of bundled()) m.set(p, b);
    edit(m);
    const d = make(firmware || firmwareOf(disk), m);
    disk = d; await save(true); await start(); show(); say(done);
  } catch (e) { say(e.message); }
}
$('pick').onchange = async e => {
  const picked = [...e.target.files], add = []; e.target.value = '';
  if (!picked.length) return;
  wake(); say('Reading…');
  try {
    let firmware = null;
    for (const f of picked) {
      const b = new Uint8Array(await f.arrayBuffer()), p = place(f.name);
      if (p) add.push([p, b]); else firmware = await patched(b, PATCH);
    }
    if (!firmware && !disk) throw Error('Add iPod_2.2.3.ipsw first.');
    await change(m => {
      for (const [p, b] of add) {
        const n = p.split('/').pop().toLowerCase(), old = [...m.keys()].find(q => q.startsWith('/Apps/') && q.split('/').pop().toLowerCase() === n);
        m.set(old || p, b);                                  // a new build of an app goes where the old one was
      }
    }, add.length ? add.map(a => a[0].split('/').pop()).join(', ') + ' added.' : 'Ready.', firmware);
    if (firmware) box.close();
  } catch (err) { say(err.message); }
};
$('open').onclick = () => { wake(); say(''); show(); };
$('close').onclick = () => box.close();
$('restart').onclick = () => { box.close(); start(); };
box.addEventListener('cancel', e => { if (!disk) e.preventDefault(); });
$('phones').onchange = e => core?.phones(e.target.checked ? 1 : 0);
$('hold').onchange = e => core?.hold(e.target.checked ? 1 : 0);
const SET = 'ipodapps-smear';
try { $('smear').value = localStorage.getItem(SET) || 0; } catch {}
$('smear').onchange = e => { try { localStorage.setItem(SET, e.target.value); } catch {} };

// On an iPhone the Home Screen copy has its own storage, so suggest that before the files are picked.
$('home').hidden = navigator.standalone !== false || self !== top;
if (self === top) navigator.serviceWorker?.register('sw.js').catch(() => {});
navigator.storage?.persist?.().catch(() => {});

requestAnimationFrame(frame);
try {
  disk = await loadDisk();
  if (disk) {
    // newer copies of what comes with the page
    const m = files(disk), stale = bundled().filter(([p, b]) => { const o = m.get(p); return p.includes('/System/') && (!o || o.length !== b.length || o.some((x, i) => x !== b[i])); });
    if (stale.length) { bundled().forEach(([p, b]) => m.set(p, b)); disk = make(firmwareOf(disk), m); await save(true); }
    await start();
  } else show();
} catch (e) { disk = null; show(); say(e.message); }
