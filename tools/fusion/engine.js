// Demon fusion of Shin Megami Tensei II (PS1), ported from the game's own code (BIN/UNITE.BIN, 0x801e4270 and up).
// validate.py runs the original MIPS code next to this file and compares every pair and a large sample of triples.
"use strict";
function makeEngine(data) {
  const T = data.t, N = 255, FAIL = 255, SLIME = 251, RANDOM = 254, HUMAN = 11, GNOME = 53;
  const ELEMENT = 8, DEMONOID = 22, DARK = 27, EL = 50; // races count from 1, as in the game; elements are ids 50 to 57
  const race = new Uint8Array(256), lvl = new Uint8Array(256), tribe = new Uint8Array(256), lc = new Uint8Array(256);
  data.demons.forEach(d => { race[d.id] = d.race; lvl[d.id] = d.lvl; tribe[d.id] = T.tribe[d.race]; lc[d.id] = d.lc; });
  const first = r => T.first[r - 1], end = r => T.first[r];
  const top = r => first(r) + (r === 1 || r === 35 ? 1 : 0); // Satan and Lucifer are never found by level

  // Conditions: story flags the game checks. `need` collects (as bits) the ones a fusion depends on.
  const FLAGS = [...new Set([...Object.values(T.lockIn), ...Object.values(T.lockOut)])].filter(f => f).sort((a, b) => a - b);
  const ALL = 2 ** FLAGS.length - 1, bit = {};
  FLAGS.forEach((f, i) => { bit[f] = 1 << i; });
  const lockIn = new Int32Array(256), lockOut = new Int32Array(256); // 0 free, -1 never, else flag bit
  for (const [t, o] of [[T.lockIn, lockIn], [T.lockOut, lockOut]])
    for (const id in t) o[id] = t[id] ? bit[t[id]] : -1;

  const PAIR = new Uint8Array(65536).fill(FAIL); // special pairs; the first entry of the table wins
  for (const [x, y, z] of [...T.pairs].reverse()) PAIR[x * 256 + y] = PAIR[y * 256 + x] = z;
  const TRIOS = T.trios.map(p => [...p.slice(0, 3).sort((x, y) => x - y), p[3]]);
  let have = ALL, need = 0, hero = 99, rand = null;
  let oa = 0, ob = 0, oc = 0;      // the demons as picked: results are compared with these
  let any = false, random = false; // the game's flags 0x80 (accept any result) and 8 (chance involved)
  let order = false;               // the pick order may matter
  const ok = (lock, id) => {
    const l = lock[id];
    if (!l) return true;
    if (l < 0) return false;
    need |= l;
    return (have & l) !== 0;
  };
  const dark = id => race[id] >= DARK, isElem = id => id >= EL && id < EL + 8;

  // The demon of race r that the game finds for level L, trying L, L+1, L+2... : the lowest one at or above L, or the
  // strongest one when none is that high. FIND[r * 128 + L]
  const FIND = new Uint8Array(48 * 128);
  for (let r = 1; r < T.first.length; r++) for (let L = 0; L < 128; L++) {
    let b = top(r);
    if (lvl[b] >= L) for (let i = top(r); i < end(r); i++) if (lvl[i] >= L && lvl[i] < lvl[b]) b = i;
    FIND[r * 128 + L] = b;
  }
  const find = (L, r) => FIND[r * 128 + Math.min(L, 127)];
  const up = (id, n) => Math.max(id - n, first(race[id])), down = (id, n) => Math.min(id + n, end(race[id]) - 1);

  // The checks at the end of a pair, and of a triple.
  function done2(r) {
    if (!ok(lockOut, r)) return FAIL;
    if (any) return r;
    if (r === oa || r === ob) { order = true; return FAIL; }
    if (r === oc) order = true;
    return r;
  }
  function done3(r) {
    any = false;
    return ok(lockOut, r) && r !== oa && r !== ob && r !== oc ? r : FAIL;
  }
  const bad3 = () => random ? done3(SLIME) : FAIL;

  function two(a, b) {
    if (a === FAIL || b === FAIL || !ok(lockIn, a) || !ok(lockIn, b)) return FAIL;
    const sp = PAIR[a * 256 + b];
    if (sp !== FAIL) return done2(sp);
    if (a === SLIME || b === SLIME) { any = true; return done2(a === SLIME ? b : a); }
    const ra = race[a], rb = race[b], ta = tribe[a], tb = tribe[b], half = (lvl[a] + lvl[b]) >> 1;
    if (ra === rb) {
      const c = T.same[ra];
      if (ra >= DARK) {
        if (c === 255) return FAIL;
        return half + 2 < 99 ? done2(find(half + 2, c)) : done3(SLIME);
      }
      if (c === 0) return elements(a, b);
      return c === 255 ? FAIL : done2(c);
    }
    if (ta === tb) {
      if (ra >= DARK || rb >= DARK) return darkness(a, b);
      return family(half + 3, ta);
    }
    if (ta === HUMAN || tb === HUMAN) return human(a, b);
    if (ra === ELEMENT || rb === ELEMENT) {
      const e = ra === ELEMENT ? a : b, o = ra === ELEMENT ? b : a, n = nibble(o, e);
      if (n < 0) return FAIL;
      return done2(n ? up(o, n) : down(o, 1));
    }
    if (ra >= DARK || rb >= DARK) return darkness(a, b);
    const r = T.race2[ra * 26 + rb];
    return r === 255 ? FAIL : done2(find(half + 3, r));
  }
  function nibble(o, e) { // ranks an element moves a demon up; 0: one rank down; -1: cannot
    const b = T.elem[race[o] * 4 + ((e - EL) >> 1)];
    return b === 255 ? -1 : (e & 1 ? b : b >> 4) & 3;
  }
  function elements(a, b) { // the race is fixed, and the search goes down from the hero's level
    const r = T.elemPair[(a - EL) * 8 + b - EL];
    if (r === 255) return FAIL;
    if (lvl[top(r)] < hero) return done2(top(r));
    for (let L = hero; L > 0; L--) for (let i = top(r); i < end(r); i++) if (lvl[i] === L) return done2(i);
    return done3(SLIME);
  }
  function family(L, t) {
    const c = T.tribeRaces[t].map(r => find(L, r));
    // stable sort by level; the first one that reaches the level wins
    c.sort((x, y) => lvl[x] - lvl[y]);
    if (c.length === 1) return done2(c[0]);
    for (const id of c) if (lvl[id] >= L) return done2(id);
    return c.length === 2 ? done2(c[0]) : FAIL;
  }
  function darkness(a, b) {
    if (dark(a) && dark(b)) return done2(up(lvl[a] >= lvl[b] ? a : b, 1));
    const D = dark(a) ? a : b, L = dark(a) ? b : a, s = lvl[a] + lvl[b];
    if (lvl[L] < lvl[D]) return s & 1 ? done3(SLIME) : done2(up(D, 1));
    if (s % 7 === 0) return done2(up(L, 2));
    if (s % 5 === 0) return done2(up(L, 1));
    if (s % 3 === 0) return done2(down(L, 1));
    return s & 1 ? done3(SLIME) : done2(up(D, 1));
  }
  // What a pair with a human can give: the level limit and the alignment.
  function humanRule(a, b) {
    const h = tribe[a] === HUMAN ? a : b, o = h === a ? b : a;
    return { below: ((lvl[a] + lvl[b] + hero) / 3 | 0) + 4, lc: T.human[(lc[h] ? 3 : 0) + lc[o]] & 3 };
  }
  function human(a, b) {
    random = true;
    if (!rand) return RANDOM;
    const q = humanRule(a, b);
    for (let i = 0; i < 32; i++) {
      let r;
      for (let k = 0; k < 1000; k++) {
        r = rand() & 255;
        if (r !== 255 && ok(lockOut, r) && r !== a && r !== b) break;
      }
      if (lvl[r] < q.below && lc[r] === q.lc) return done2(r);
    }
    return done3(SLIME);
  }

  function three(a, b, c) {
    if (a === FAIL || b === FAIL || c === FAIL) return FAIL;
    let t;
    if (b < a) { t = a; a = b; b = t; }
    if (c < a) { t = a; a = c; c = t; }
    if (c < b) { t = b; b = c; c = t; }
    if (!ok(lockIn, a) || !ok(lockIn, b) || !ok(lockIn, c)) return FAIL;
    for (const p of TRIOS) if (p[0] === a && p[1] === b && p[2] === c) return done2(p[3]);
    const el = isElem(a) + isElem(b) + isElem(c);
    if (el) return el === 1 ? elem1(a, b, c) : el === 2 ? elem2(a, b, c) : elem3(a, b, c);
    const da = dark(a), db = dark(b), dc = dark(c); // sorted ids: dark ones come last
    if (da) return done3(up(lvl[a] < lvl[b] ? (lvl[b] < lvl[c] ? c : b) : (lvl[a] < lvl[c] ? c : a), 3));
    if (db) return chain(c, b, a, 1, 0);
    if (dc) return chain(a, b, c, 1, 0);
    if (tribe[a] === HUMAN || tribe[b] === HUMAN || tribe[c] === HUMAN) return human3(a, b, c);
    const n = (race[a] === DEMONOID) + (race[b] === DEMONOID) + (race[c] === DEMONOID);
    if (n === 3) return done3(GNOME);
    if (n === 2) {
      if (race[b] !== DEMONOID) { t = a; a = b; b = t; } else if (race[c] !== DEMONOID) { t = a; a = c; c = t; }
      if (lvl[b] < lvl[c]) { t = b; b = c; c = t; }
      return chain(a, b, c, 0, 1);
    }
    if (n === 1) {
      if (race[a] === DEMONOID) { t = a; a = c; c = t; } else if (race[b] === DEMONOID) { t = b; b = c; c = t; }
      return chain(a, b, c, 0, 1);
    }
    return normal3(a, b, c);
  }
  // Fuse x with y, move the result up, fuse it with z, move it up again.
  function chain(x, y, z, mid, last) {
    let r = two(x, y);
    if (r === FAIL) return bad3();
    r = two(up(r, mid), z);
    return r === FAIL ? bad3() : done3(up(r, last));
  }
  function elem1(a, b, c) {
    let t;
    if (isElem(a)) { t = a; a = c; c = t; } else if (isElem(b)) { t = b; b = c; c = t; }
    return chain(a, b, c, 1, 0);
  }
  function elem2(a, b, c) {
    let t;
    if (!isElem(b)) { t = a; a = b; b = t; } else if (!isElem(c)) { t = a; a = c; c = t; }
    if (((b - EL) & 3) !== ((c - EL) & 3)) return chain(c, b, a, 1, 0);
    const v = e => { const x = T.elem[race[a] * 4 + ((e - EL) >> 1)], n = (e & 1 ? x : x >> 4) & 15; return n || -1; };
    const s = v(b) + v(c) + 1;
    return done3(s < 0 ? down(a, -s) : up(a, s));
  }
  function elem3(a, b, c) {
    if (c < EL + 4 || a >= EL + 4) { // three of one group: decided by the one that is missing
      const g = c < EL + 4 ? 0 : 4;
      for (let i = g; i < g + 4; i++) if (a !== EL + i && b !== EL + i && c !== EL + i) return done3(T.elem3[i]);
    }
    if (b < EL + 4) return chain(a, b, c, 0, 1);
    let r = two(c, b);
    if (r !== FAIL) r = two(r, a);
    return r === FAIL || up(r, 1) === r ? bad3() : done3(up(r, 1)); // unlike the others, it fails at the top of the race
  }
  function human3(a, b, c) {
    const h = (tribe[a] === HUMAN) + (tribe[b] === HUMAN) + (tribe[c] === HUMAN);
    let t;
    if (h > 1) return bad3();
    random = true;
    if (!rand) return RANDOM;
    if (tribe[a] !== HUMAN) { if (tribe[b] === HUMAN) { t = a; a = b; b = t; } else { t = a; a = c; c = t; } }
    if (lvl[b] >= lvl[c]) { t = b; b = c; c = t; }
    let r;
    do r = two(a, b); while (r === FAIL);
    r = two(r, c);
    return r === FAIL ? done3(SLIME) : human3End(r);
  }
  function human3End(r) {
    r = up(r, 1);
    return r === oa || r === ob || r === oc || !ok(lockOut, r) ? done3(SLIME) : done3(r);
  }
  function normal3(a, b, c) {
    const light = (race[a] < 13) + (race[b] < 13) + (race[c] < 13);
    const L = ((lvl[a] + lvl[b] + lvl[c]) / 3 | 0) + 4 * (light - 1);
    let t; // highest level first
    if (lvl[a] < lvl[b]) { t = a; a = b; b = t; }
    if (lvl[b] < lvl[c]) { t = b; b = c; c = t; }
    if (lvl[a] < lvl[b]) { t = a; a = b; b = t; }
    const p = T.tribePair[tribe[b] * 12 + tribe[c]];
    if (p === 255 || (tribe[a] === tribe[b] && tribe[b] === tribe[c])) return chain(c, b, a, 0, 1);
    const q = T.triRace[tribe[a] * 22 + p];
    if (q !== 255) return done3(find(Math.max(L, 0), q));
    random = true;
    if (!rand) return RANDOM;
    for (;;) { const r = rand() & 255; if (r !== 255 && ok(lockOut, r) && lvl[r] < hero) return done3(r); }
  }

  // Skills the new demon inherits: `known` are the ingredients' skill lists, in the order picked.
  function inherit(id, ids, known) {
    const type = T.inherit[id], st = s => T.skillType[s], own = [], main = [];
    for (const s of T.skills[id]) if (s !== 255) (s < 0x40 && st(s) !== 15 && st(s) === type ? main : own).push(s);
    const A = [], B = [];
    for (let i = ids.length - 1; i >= 0; i--) {
      if (T.inherit[ids[i]] === type) for (const s of known[i]) if (s < 0x40 && st(s) === type && !A.includes(s)) A.push(s);
      for (const s of known[i]) if (s >= 0x24 && s < 0x3a && !own.includes(s) && !B.includes(s)) B.push(s);
    }
    const desc = x => [...new Set(x)].sort((p, q) => q - p);
    let out = [...new Set(own.concat(A.length ? [] : main))];
    if (A.length) for (const s of desc(A.concat(main))) if (out.length < 6 && !out.includes(s)) out.push(s);
    // here the game does not look for repeated skills, so one can waste a place
    for (const s of desc(B)) if (out.length < 6) out.push(s);
    return [...new Set(out)].sort((p, q) => p - q);
  }

  // Public: each call returns the result id. `needs()` says which story flags it depended on; `ordered()` whether the
  // order the demons are picked in can change it. Without opt.rand, a result that depends on chance is RANDOM.
  const start = (a, b, c, opt) => {
    need = 0; any = random = order = false; oa = a; ob = b; oc = c;
    have = opt && opt.have !== undefined ? opt.have : ALL; rand = opt && opt.rand || null;
    if (opt && opt.hero) hero = opt.hero;
  };
  const pick2 = (a, b) => a < b ? two(a, b) : two(b, a);
  const pool = f => data.demons.filter(d => d.id < N && lockOut[d.id] >= 0 && !(lockOut[d.id] & ~have) && f(d.id)).map(d => d.id);
  const api = {
    FAIL, SLIME, RANDOM, FLAGS, ALL, race, lvl, tribe, lc, lockIn, lockOut, N, HUMAN, DARK, isElem, find, top, nibble, inherit,
    setHero: h => { hero = h; },
    two: (a, b, opt) => { start(a, b, 0xffff, opt); return pick2(a, b); },
    three: (a, b, c, opt) => { start(a, b, c, opt); return three(a, b, c); },
    fast2: (a, b) => { start(a, b, 0xffff); return pick2(a, b); },
    fast3: (a, b, c) => { start(a, b, c); return three(a, b, c); },
    needs: () => need, ordered: () => order,
    isRandom2: (a, b) => a !== SLIME && b !== SLIME && (tribe[a] === HUMAN) !== (tribe[b] === HUMAN) &&
      PAIR[a * 256 + b] === FAIL,
    /** Exact chances of a pair with a human: {id: 0..1}. The game draws up to 32 times, then gives up with a Slime. */
    odds2(a, b) {
      start(a, b, 0xffff);
      const o = {};
      if (!ok(lockIn, a) || !ok(lockIn, b)) return { [FAIL]: 1 };
      const q = humanRule(a, b), P = pool(r => r !== a && r !== b), S = P.filter(r => lvl[r] < q.below && lc[r] === q.lc);
      const miss = (1 - S.length / P.length) ** 32;
      for (const r of S) o[r] = (1 - miss) / S.length;
      if (miss > 1e-9) o[SLIME] = (o[SLIME] || 0) + miss;
      return o;
    },
    /** The same for a triple with one human. */
    odds3(x, y, z) {
      const h = [x, y, z].find(i => tribe[i] === HUMAN), o = [x, y, z].filter(i => i !== h);
      let [b, c] = o[0] < o[1] ? o : [o[1], o[0]];
      // the game swaps the human with the first demon of the id order, then puts the lower level first
      const s = [x, y, z].sort((p, q) => p - q);
      if (s[0] !== h) { if (s[1] === h) { b = s[0]; c = s[2]; } else { b = s[1]; c = s[0]; } }
      if (lvl[b] >= lvl[c]) [b, c] = [c, b];
      const D = api.odds2(h, b), res = {};
      let sum = 0;
      for (const r in D) if (+r !== FAIL && +r !== x && +r !== y) sum += D[r];
      for (const r in D) {
        if (+r === FAIL || +r === x || +r === y) continue; // drawn again
        start(x, y, z); random = true;
        const m = Math.min(+r, c), n = Math.max(+r, c);
        let v = two(+r, c);
        if (v === RANDOM) { // another human came out: chance decides again
          for (const [k, p] of Object.entries(api.odds2(m, n))) {
            start(x, y, z); random = true;
            const w = +k === FAIL || +k === x || +k === y ? done3(SLIME) : human3End(+k);
            res[w] = (res[w] || 0) + D[r] / sum * p;
          }
          continue;
        }
        v = v === FAIL ? done3(SLIME) : human3End(v);
        res[v] = (res[v] || 0) + D[r] / sum;
      }
      return res;
    },
    /** Demons a "random" triple can give, all equally likely. */
    randomPool: () => { have = ALL; return pool(r => lvl[r] < hero); },
  };
  return api;
}
if (typeof module !== "undefined") module.exports = { makeEngine };
