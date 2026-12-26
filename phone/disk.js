// An iPod's disk in memory: only the blocks that hold something. Makes one from the firmware and a set of files,
// and reads the files back out of one. The layout is mkdisk.py's: a map, the firmware partition, FAT32.
const S = 512, SPC = 8, FWS = 63, FWN = 32 * 2048, DATA = FWS + FWN, TOTAL = 300 * 2048, RES = 32;
const FATSZ = Math.ceil(Math.floor((TOTAL - RES) / SPC) * 4 / S) + 1;
const CLUSTER = SPC * S, HEAP = (DATA + RES + 2 * FATSZ) * S;
export const BLOCK = 65536;

export class Disk {
  constructor(blocks = new Map()) { this.blocks = blocks; this.dirty = new Set(blocks.keys()); }
  len() { return (DATA + TOTAL) * S; }
  read(off, out) {
    for (let i = 0; i < out.length;) {
      const b = Math.floor((off + i) / BLOCK), at = (off + i) % BLOCK, n = Math.min(BLOCK - at, out.length - i);
      const d = this.blocks.get(b);
      if (d) out.set(d.subarray(at, at + n), i); else out.fill(0, i, i + n);
      i += n;
    }
  }
  write(off, data) {
    for (let i = 0; i < data.length;) {
      const b = Math.floor((off + i) / BLOCK), at = (off + i) % BLOCK, n = Math.min(BLOCK - at, data.length - i);
      let d = this.blocks.get(b);
      if (!d) this.blocks.set(b, d = new Uint8Array(BLOCK));
      d.set(data.subarray(i, i + n), at);
      this.dirty.add(b);
      i += n;
    }
  }
  bytes(off, n) { const o = new Uint8Array(n); this.read(off, o); return o; }
}

const view = b => new DataView(b.buffer, b.byteOffset, b.byteLength);
const ascii = s => Uint8Array.from(s, c => c.charCodeAt(0));

// ---- names: every file gets a long name unless its short one says it all
function short(name, used) {
  const up = [...name.toUpperCase()].map(c => c < '\x80' ? c : '_').join('');
  const dot = up.indexOf('.'), b = (dot < 0 ? up : up.slice(0, dot)).replaceAll(' ', ''), e = dot < 0 ? '' : up.slice(dot + 1);
  let r;
  if (name === name.toUpperCase() && !/[^\0-\x7f]/.test(name) && b.length <= 8 && e.length <= 3) r = b.padEnd(8) + e.padEnd(3);
  else for (let i = 1; ; i++) { const t = '~' + i; r = b.slice(0, 8 - t.length).padEnd(8 - t.length, '_') + t + e.slice(0, 3).padEnd(3); if (!used.has(r)) break; }
  used.add(r);
  return ascii(r);
}
function long(name, s) {
  if (name === name.toUpperCase() && !/[^\0-\x7f]/.test(name) && name.length <= 12) return new Uint8Array(0);
  let sum = 0;
  for (const x of s) sum = ((sum & 1) << 7) + (sum >> 1) + x & 255;
  const k = Math.ceil(name.length / 13), o = new Uint8Array(k * 32), u = new Uint8Array(k * 26).fill(255);
  for (let i = 0; i <= name.length && i < k * 13; i++) { const c = i < name.length ? name.charCodeAt(i) : 0; u[i * 2] = c; u[i * 2 + 1] = c >> 8; }
  for (let i = k; i > 0; i--) {
    const e = o.subarray((k - i) * 32), p = u.subarray((i - 1) * 26, i * 26);
    e[0] = i | (i === k ? 0x40 : 0); e.set(p.subarray(0, 10), 1); e[11] = 15; e[13] = sum; e.set(p.subarray(10, 22), 14); e.set(p.subarray(22), 28);
  }
  return o;
}
function entry(s, attr, cluster, size) {
  const e = new Uint8Array(32), v = view(e);
  e.set(s); e[11] = attr; v.setUint16(16, 0x3521, true); v.setUint16(18, 0x3521, true); v.setUint16(20, cluster >> 16, true);
  v.setUint16(24, 0x3521, true); v.setUint16(26, cluster & 0xffff, true); v.setUint32(28, size, true);
  return e;
}

/** A disk with `firmware` and `files`: a Map from '/Path/Name' to its bytes. */
export function make(firmware, files) {
  const d = new Disk(), fat = [0x0ffffff8, 0x0fffffff];
  d.write(FWS * S, firmware);
  const alloc = n => {
    const k = Math.max(1, Math.ceil(n / CLUSTER)), c = fat.length;
    for (let i = 1; i < k; i++) fat.push(c + i);
    fat.push(0x0fffffff);
    if (HEAP + fat.length * CLUSTER > d.len()) throw Error("Those files don't fit on the pretend iPod.");
    return c;
  };
  const put = (c, data) => d.write(HEAP + (c - 2) * CLUSTER, data);
  const tree = new Map();
  const folder = path => { let t = tree; for (const p of path) { if (!(t.get(p) instanceof Map)) t.set(p, new Map()); t = t.get(p); } return t; };
  for (const p of ['iPod_Control/iTunes', 'iPod_Control/Device', 'iPod_Control/Music/F00', 'Notes', 'Contacts', 'Calendars']) folder(p.split('/'));
  for (const [path, data] of files) { const p = path.split('/').filter(Boolean), n = p.pop(); folder(p).set(n, data); }
  const names = t => { const used = new Set(); return [...t].map(([n, v]) => { const s = short(n, used); return { s, l: long(n, s), v }; }); };
  const fill = (t, me, parent) => {
    const list = names(t), parts = me === 2 ? [entry(ascii('IPOD       '), 8, 0, 0)]
      : [entry(ascii('.          '), 16, me, 0), entry(ascii('..         '), 16, parent === 2 ? 0 : parent, 0)];
    for (const { s, l, v } of list) {
      if (v instanceof Map) { const c = alloc(v.need = (2 + names(v).reduce((n, x) => n + 1 + x.l.length / 32, 0)) * 32); fill(v, c, me); parts.push(l, entry(s, 16, c, 0)); }
      else { const c = v.length ? alloc(v.length) : 0; if (c) put(c, v); parts.push(l, entry(s, 32, c, v.length)); }
    }
    let at = HEAP + (me - 2) * CLUSTER;
    for (const p of parts) { d.write(at, p); at += p.length; }
  };
  alloc((1 + names(tree).reduce((n, x) => n + 1 + x.l.length / 32, 0)) * 32);
  fill(tree, 2, 2);

  const mbr = new Uint8Array(S), m = view(mbr);
  const part = (at, boot, kind, start, n) => { mbr.set([boot, 0xfe, 0xff, 0xff, kind, 0xfe, 0xff, 0xff], at); m.setUint32(at + 8, start, true); m.setUint32(at + 12, n, true); };
  part(446, 0x80, 0, FWS, FWN); part(462, 0, 0x0b, DATA, TOTAL); mbr.set([0x55, 0xaa], 510); d.write(0, mbr);
  const bs = new Uint8Array(S), v = view(bs);
  bs.set([0xeb, 0x58, 0x90]); bs.set(ascii('MSWIN4.1'), 3);
  v.setUint16(11, S, true); bs[13] = SPC; v.setUint16(14, RES, true); bs[16] = 2; bs[21] = 0xf8; v.setUint16(24, 63, true); v.setUint16(26, 255, true);
  v.setUint32(28, DATA, true); v.setUint32(32, TOTAL, true); v.setUint32(36, FATSZ, true); v.setUint32(44, 2, true); v.setUint16(48, 1, true); v.setUint16(50, 6, true);
  bs[64] = 0x80; bs[66] = 0x29; bs.set(ascii('IPOD'), 67); bs.set(ascii('IPOD       FAT32   '), 71); bs.set([0x55, 0xaa], 510);
  d.write(DATA * S, bs); d.write((DATA + 6) * S, bs);
  const fi = new Uint8Array(S), f = view(fi);
  fi.set(ascii('RRaA')); fi.set(ascii('rrAa'), 484); f.setUint32(488, Math.floor((TOTAL - RES - 2 * FATSZ) / SPC) + 2 - fat.length, true); f.setUint32(492, fat.length, true); fi.set([0x55, 0xaa], 510);
  d.write((DATA + 1) * S, fi);
  const table = new Uint8Array(fat.length * 4), tv = view(table);
  fat.forEach((x, i) => tv.setUint32(i * 4, x, true));
  for (const i of [0, 1]) d.write((DATA + RES + i * FATSZ) * S, table);
  return d;
}

/** The files on a disk made by `make`, as the iPod left them. */
export function files(d) {
  const next = c => view(d.bytes((DATA + RES) * S + c * 4, 4)).getUint32(0, true) & 0x0fffffff;
  const chain = c => { const r = []; while (c >= 2 && c < 0x0ffffff7 && r.length < 1e5) { r.push(c); c = next(c); } return r; };
  const load = (c, size) => {
    const cs = chain(c), o = new Uint8Array(size ?? cs.length * CLUSTER);
    cs.forEach((x, i) => { const at = i * CLUSTER; if (at < o.length) d.read(HEAP + (x - 2) * CLUSTER, o.subarray(at, Math.min(at + CLUSTER, o.length))); });
    return o;
  };
  const out = new Map();
  const walk = (c, path, deep) => {
    const b = load(c), v = view(b);
    let name = '';
    for (let i = 0; i < b.length && b[i]; i += 32) {
      if (b[i] === 0xe5) { name = ''; continue; }
      const attr = b[i + 11];
      if (attr === 15) {
        let s = '';
        for (const j of [1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30]) { const x = v.getUint16(i + j, true); if (!x || x === 0xffff) break; s += String.fromCharCode(x); }
        name = s + name; continue;
      }
      const t = (a, z) => String.fromCharCode(...b.subarray(i + a, i + z)).trimEnd();
      const n = name || t(0, 8) + (t(8, 11) ? '.' + t(8, 11) : ''), at = v.getUint16(i + 20, true) << 16 | v.getUint16(i + 26, true);
      name = '';
      if (attr & 8 || n === '.' || n === '..') continue;
      if (attr & 16) { if (deep < 12) walk(at, path + '/' + n, deep + 1); }
      else { const size = v.getUint32(i + 28, true); out.set(path + '/' + n, size ? load(at, size) : new Uint8Array(0)); }
    }
  };
  walk(2, '', 0);
  return out;
}

export const firmwareOf = d => d.bytes(FWS * S, FWN * S);

// ---- Apple's software 2.3, and our changes to it (firmware/patch.py)
const SHA = 'b44e91c02ecb604e57bf1d57edbb8ed9e4508db21fbebe2ff49b0f6abe465c97', DIR = 0x4200;

async function unzip(b) {
  const v = view(b);
  let e = b.length - 22;
  while (e >= 0 && v.getUint32(e, true) !== 0x06054b50) e--;
  if (e < 0) throw Error("That file isn't a whole .ipsw.");
  let at = v.getUint32(e + 16, true);
  for (let n = v.getUint16(e + 10, true); n--;) {
    const name = String.fromCharCode(...b.subarray(at + 46, at + 46 + v.getUint16(at + 28, true)));
    if (name.startsWith('Firmware')) {
      const how = v.getUint16(at + 10, true), size = v.getUint32(at + 20, true), h = v.getUint32(at + 42, true);
      const from = h + 30 + v.getUint16(h + 26, true) + v.getUint16(h + 28, true), data = b.subarray(from, from + size);
      if (!how) return data.slice();
      return new Uint8Array(await new Response(new Blob([data]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer());
    }
    at += 46 + v.getUint16(at + 28, true) + v.getUint16(at + 30, true) + v.getUint16(at + 32, true);
  }
  throw Error('There is no iPod firmware in that file.');
}

/** The firmware with the Apps menu, from the bytes of iPod_2.2.3.ipsw (or the Firmware file inside it). */
export async function patched(file, patch) {
  const fw = file[0] === 0x50 && file[1] === 0x4b ? await unzip(file) : file.slice();
  if (String.fromCharCode(...fw.subarray(DIR, DIR + 8)) !== '!ATAsoso') throw Error("That isn't firmware for a third generation iPod.");
  const v = view(fw), off = v.getUint32(DIR + 12, true), os = fw.subarray(off, off + v.getUint32(DIR + 16, true));
  const sha = [...new Uint8Array(await crypto.subtle.digest('SHA-256', os.slice()))].map(x => x.toString(16).padStart(2, '0')).join('');
  if (sha !== SHA) throw Error('That isn\'t software 2.3 (iPod_2.2.3.ipsw), the one the apps are made for.');
  for (const [addr, hex] of patch) os.set(hex.match(/../g).map(x => parseInt(x, 16)), addr);
  v.setUint32(DIR + 28, os.reduce((a, x) => a + x, 0) >>> 0, true);
  return fw;
}
