// Pages of the fusion calculator. make_html.py puts engine.js, the data and this file into app.html.
"use strict";
const E = makeEngine(DATA), T = DATA.t, $ = (q, r = document) => r.querySelector(q), app = $("#app");
const BY = {}, SK = {};
DATA.demons.forEach(d => { BY[d.id] = d; });
DATA.skills.forEach(s => { SK[s.id] = s; });
// The Android app's page has <html class="touch">: cards instead of tables, a bar at the bottom, taps instead of hover.
const TOUCH = document.documentElement.classList.contains("touch");
const LIST = DATA.demons.filter(d => d.site), IDS = LIST.map(d => d.id);

let mode = "game", hero = 99;
const setting = k => { try { return (window.SETTINGS && window.SETTINGS[k]) || localStorage.getItem(k); } catch (e) { return null; /* no storage */ } };
mode = setting("names") === "site" ? "site" : "game";
const level = v => Math.max(1, Math.min(99, Math.round(+v) || 99));
E.setHero(hero = level(setting("hero")));
const esc = s => String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const nm = d => d[mode] || d.game, N = id => esc(nm(BY[id])), rn = r => DATA.races[r][mode], RN = r => esc(rn(r));
const other = d => d[mode === "game" ? "site" : "game"];
const fold = s => s.toLowerCase().replace(/[^a-z0-9]/g, "");
const hit = (d, q) => !q || fold(d.game).includes(q) || fold(d.site || "").includes(q) ||
  fold(DATA.races[d.race].game).includes(q) || fold(DATA.races[d.race].site).includes(q);
const LC = ["law", "neu", "cha"], LCN = ["Law", "Neutral", "Chaos"];
const num = n => n.toLocaleString("en"), pct = p => (p * 100).toFixed(p < 0.1 ? 1 : 0) + "%";
const drop = d => (mode === "game" ? d.drop : d.dropSite || d.drop) || "None";
const ab = r => rn(r).slice(0, 4);
const pool = () => E.randomPool(); // depends on the hero's level

/* ---------- story conditions: what each flag the game checks stands for ---------- */
const COND = {
  13: { t: "Mercurius defeated", h: "Defeat Mercurius in the Valhalla slums." },
  23: { t: "Betelgeuse defeated", h: "Defeat Betelgeuse at the Factory's excavation site." },
  24: { t: "Demi-Nandi defeated", h: "Defeat Demi-Nandi in the event on the Factory's field map." },
  35: { t: "Hiroko rescued", h: "Free Hiroko from the prison camp. It counts even if Nadja is not with you." },
  38: { t: "Cerberus rejoined", h: "Meet Cerberus again in Valhalla, after Abaddon swallows it." },
  44: { t: "Hiroko cured", h: "Bring Hiroko back to her senses with the Fickle Dew." },
  48: { t: "Baphomet defeated", h: "Defeat Baphomet at Okuninushi's shrine." },
  53: { t: "Masakado's body restored", h: "Put Masakado's body back together. Freeing or defeating the three Kunitsu gods is not enough." },
  56: { t: "Amatsu gods freed", h: "Break the seal at the Sealed Rock Cave." },
  57: { t: "Amatsu gods freed", h: "Break the seal at the Sealed Rock Cave." },
  58: { t: "Amatsu gods freed", h: "Break the seal at the Sealed Rock Cave." },
  59: { t: "Amatsu gods freed", h: "Break the seal at the Sealed Rock Cave." },
  60: { t: "Amatsu gods freed", h: "Break the seal at the Sealed Rock Cave." },
  113: { t: "Hecate defeated", h: "Defeat Hecate in the Yetzirah corridor." },
  114: { t: "Atavaka defeated", h: "Defeat Atavaka at the Geburah fortress." },
  120: { t: "Astaroth defeated", h: "Defeat Astaroth on the Tiphareth field map." },
  126: { t: "Tiamat defeated", h: "Defeat Tiamat in Hod." },
  143: { t: "Astaroth split in two", h: "Split Astaroth into Ishtar and Ashtar in Binah." },
  147: { t: "Mara faced", h: "Defeat Mara at the Chokmah tower. <b>Chaos:</b> talking to Mara is enough." },
  154: { t: "Beelzebub faced", h: "Defeat Beelzebub at the Kether castle. <b>Chaos:</b> talking to Beelzebub is enough." },
  192: { t: "Virocana faced", h: "Defeat Virocana at the Chesed temple. <b>Chaos:</b> talking to Virocana is enough." },
  193: { t: "Ouyamatsumi rescued", h: "Rescue Ouyamatsumi from Ouyamatsumi's shrine." },
  194: { t: "Sukuna-Hikona rescued", h: "Rescue Sukuna-Hikona from Sukuna-Hikona's shrine." },
};
const C = f => { // the condition's text, with the demons' names as the user wants to read them
  const x = COND[f];
  if (mode === "game") return x;
  const y = s => LIST.reduce((t, d) => d.game !== d.site && d.game.length > 4 ? t.split(d.game).join(d.site) : t, s);
  return { t: y(x.t), h: y(x.h) };
};
const needList = m => E.FLAGS.filter((f, i) => m >> i & 1);
const uniq = L => L.filter((f, i) => L.findIndex(g => COND[g].h === COND[f].h) === i); // some flags stand for the same event
const tags = m => uniq(needList(m)).map(f => `<span class="tag w" title="${esc(C(f).h.replace(/<[^>]+>/g, ""))}">Needs: ${C(f).t}</span>`).join(" ");
const ul = x => `<ul>${x.map(y => `<li>${y}</li>`).join("")}</ul>`;
function general(d, dark3) {
  const L = [dark3 ? `Your hero must be at least <b>level ${Math.max(1, d.lvl - 9)}</b>. Three dark demons can give a demon up to 9 levels above your hero.` : `Your hero must be at least <b>level ${d.lvl}</b>.`];
  if (d.lc === 0) L.push("Your hero cannot be <b>Chaos</b>, because this is a Law demon.");
  if (d.lc === 2) L.push("Your hero cannot be <b>Law</b>, because this is a Chaos demon.");
  L.push("You must not already have this demon.");
  return L;
}

/* ---------- recipes ---------- */
const isEl = E.isElem, isHu = i => E.tribe[i] === E.HUMAN, usable = IDS.filter(i => E.lockIn[i] !== -1);
const lockBits = id => Math.max(0, E.lockIn[id]);
function pairs(target) { // every pair that can give `target`
  const R = [];
  for (let i = 0; i < usable.length; i++) for (let j = i + 1; j < usable.length; j++) {
    const a = usable[i], b = usable[j];
    if (E.isRandom2(a, b)) {
      const p = E.odds2(a, b)[target];
      if (p) R.push({ i: [a, b], m: E.lockOut[target] | lockBits(a) | lockBits(b), p });
    } else if (E.fast2(a, b) === target) R.push({ i: [a, b], m: E.needs() });
  }
  return R;
}
/** Every triple whose result passes `test`; `fix`: one ingredient is given. Packed: a | b<<8 | c<<16, sign: the third one
 *  has to be picked last (the game compares the first step's result only with the first two demons picked). */
function trios(test, fix) {
  const R = [], M = [], O = [], U = usable, n = U.length;
  const add = (a, b, c, r, m, o) => { if (test(r, a, b, c)) { R.push(a | b << 8 | c << 16 | (o ? 1 << 31 : 0)); M.push(m); O.push(r); } };
  const one = (a, b, c) => {
    const r = E.fast3(a, b, c), m = E.needs();
    if (!E.ordered()) return add(a, b, c, r, m, 0);
    const s = E.fast3(a, c, b), n = E.needs(), t = E.fast3(b, c, a), k = E.needs();
    if (r === s && s === t) return add(a, b, c, r, m | n | k, 0);
    add(a, b, c, r, m, 1); add(a, c, b, s, n, 1); add(b, c, a, t, k, 1);
  };
  if (fix !== undefined) {
    for (let i = 0; i < n; i++) for (let j = i + 1; j < n; j++) if (U[i] !== fix && U[j] !== fix) one(fix, U[i], U[j]);
  } else {
    for (let i = 0; i < n; i++) for (let j = i + 1; j < n; j++) for (let k = j + 1; k < n; k++) one(U[i], U[j], U[k]);
  }
  return { R, M, O };
}

/* ---------- navigation ---------- */
const PAGES = [["demons", "Demons"], ["calc", "Calculator"], ["skills", "Skills"], ["races", "Race Chart"], ["triple", "Triple Chart"], ["rules", "How Fusion Works"]];
const ICON = { // bottom bar of the touch version
  demons: "M4 6h16M4 12h16M4 18h10", calc: "M12 5v14M5 12h14", skills: "M13 3 5 14h6l-1 7 8-11h-6z",
  races: "M4 4h16v16H4zM4 10h16M10 4v16", rules: "M6 4h11a1 1 0 0 1 1 1v15H7a2 2 0 0 1-2-2V5a1 1 0 0 1 1-1zM9 8h6M9 12h6",
};
const BAR = [["demons", "Demons", ["demon"]], ["calc", "Calculator", []], ["skills", "Skills", []], ["races", "Charts", ["triple"]], ["rules", "Rules", []]];
const V = { page: "demons", demon: null, list: { q: "", sort: "race", race: "", lc: "", cond: false }, calc: [null, null, null], tab: "f2", sq: "", sel: "", ssort: "element" };
const back = [], main = $("#main");
function go(p, x = {}) {
  back.push({ page: V.page, demon: V.demon, tab: V.tab, y: main.scrollTop });
  if (back.length > 200) back.shift();
  Object.assign(V, { page: p }, x);
  draw(); main.scrollTop = 0;
}
function goBack() { // false: nothing to go back to
  if (TOUCH) {
    hideTip();
    if (sheet) { closeSheet(); return true; }
  }
  const b = back.pop();
  if (!b) return false;
  V.page = b.page; V.demon = b.demon; V.tab = b.tab;
  draw(); main.scrollTop = b.y;
  return true;
}
window.appBack = goBack; // Android's back button (MainActivity.java)
$("#back").onclick = goBack;
addEventListener("keydown", e => {
  if (e.altKey && e.key === "ArrowLeft") { e.preventDefault(); goBack(); }
  if (e.ctrlKey && e.key === "f" && $("input[type=search]")) { e.preventDefault(); $("input[type=search]").focus(); }
  if (e.key === "Enter" && e.target.matches("tr[data-d]")) e.target.click();
});
addEventListener("mouseup", e => { if (e.button === 3) { e.preventDefault(); goBack(); } });
if (TOUCH) [...$("#names").options].forEach((o, i) => { o.textContent = ["Game", "Site"][i]; });
$("#names").value = mode;
$("#names").onchange = e => {
  mode = e.target.value;
  save();
};
$("#hero").value = hero;
$("#hero").onchange = e => { E.setHero(hero = level(e.target.value)); e.target.value = hero; cache = {}; save(); };
function save() {
  try { localStorage.setItem("names", mode); localStorage.setItem("hero", hero); } catch (x) { /* no storage */ }
  if (window.saveSettings) window.saveSettings(JSON.stringify({ names: mode, hero }));
  draw();
}
document.addEventListener("click", e => {
  const b = e.target.closest("[data-d]");
  if (b) go("demon", { demon: +b.dataset.d, tab: "f2" });
});
const link = id => {
  const d = BY[id];
  return `<button class="lnk" ${d.site ? `data-d="${id}"` : ""}><span class="nm ${LC[d.lc]}">${esc(nm(d))}</span><small>${RN(d.race)}${d.lvl ? " " + d.lvl : ""}</small></button>`;
};
function seg(el, cur, set) {
  el.querySelectorAll("button").forEach(b => {
    b.onclick = () => { el.querySelectorAll("button").forEach(x => x.classList.toggle("on", x === b)); set(b.dataset.s); };
    b.classList.toggle("on", b.dataset.s === cur);
  });
}
const segHtml = (id, L) => `<label>Sort by <span class="seg" id="${id}">${L.map(([k, t]) => `<button data-s="${k}">${t}</button>`).join("")}</span></label>`;
/* ---------- touch version: hints on tap, full-screen demon picker ---------- */
let tip = null, tipTm = 0, sheet = null;
function hideTip() { if (tip) { tip.remove(); tip = null; clearTimeout(tipTm); } }
function showTip(text) {
  hideTip();
  tip = document.createElement("div"); tip.className = "tip"; tip.setAttribute("role", "status"); tip.textContent = text;
  document.body.append(tip);
  tipTm = setTimeout(hideTip, 6000);
}
function closeSheet() { if (sheet) { sheet.remove(); sheet = null; } }
function pickSheet(title, list, done) {
  closeSheet();
  sheet = document.createElement("div"); sheet.className = "sheet";
  sheet.innerHTML = `<div class="shead"><button class="btn" aria-label="Close">&#8592;</button><input type="search" placeholder="${title}: name or race" aria-label="Search" autocomplete="off" autocapitalize="off" spellcheck="false"></div><div class="slist"></div>`;
  const inp = $("input", sheet), box = $(".slist", sheet);
  const fill = () => {
    const q = fold(inp.value);
    box.innerHTML = list.filter(d => hit(d, q)).map(d => `<button data-k="${d.id}"><span class="lv">${d.lvl || "–"}</span><span><b class="${LC[d.lc]}">${esc(nm(d))}</b><small>${RN(d.race)}</small></span></button>`).join("") || '<div class="empty">No demon found.</div>';
    box.scrollTop = 0;
  };
  inp.oninput = fill;
  $(".btn", sheet).onclick = closeSheet;
  box.onclick = e => { const b = e.target.closest("[data-k]"); if (b) { closeSheet(); done(+b.dataset.k); } };
  fill();
  document.body.append(sheet);
}
if (TOUCH) {
  document.addEventListener("click", e => {
    const t = e.target.closest("[title]");
    if (t && !e.target.closest("[data-d],select,input,header")) showTip(t.title); else hideTip();
  });
  main.addEventListener("scroll", hideTip, { passive: true });
}
function drawTouchNav() {
  $("#nav").innerHTML = BAR.map(([k, t, more]) => `<button data-p="${k}" class="${V.page === k || more.includes(V.page) ? "on" : ""}"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="${ICON[k]}"/></svg>${t}</button>`).join("");
  $("#ttl").textContent = V.page === "demon" ? nm(BY[V.demon]) : V.page === "races" ? "Race Chart" : V.page === "triple" ? "Triple Chart" : PAGES.find(p => p[0] === V.page)[1];
}
const chartTabs = () => TOUCH ? `<div class="seg wide">${[["races", "Two demons"], ["triple", "Three demons"]].map(([k, t]) => `<button class="${V.page === k ? "on" : ""}" onclick="V.page='${k}';draw();main.scrollTop=0">${t}</button>`).join("")}</div>` : "";
function draw() {
  $("#nav").innerHTML = PAGES.map(([k, t]) => `<button data-p="${k}" class="${V.page === k || (k === "demons" && V.page === "demon") ? "on" : ""}">${t}</button>`).join("");
  if (TOUCH) drawTouchNav();
  $("#nav").querySelectorAll("button").forEach(b => { b.onclick = () => go(b.dataset.p); });
  $("#back").disabled = !back.length;
  ({ demons: pDemons, demon: pDemon, calc: pCalc, skills: pSkills, races: pRaces, triple: pTriple, rules: pRules })[V.page]();
}

/* ---------- demon list ---------- */
const SPECIAL = new Set([...T.pairs.map(p => p[2]), ...T.trios.map(p => p[3])]);
const outNeed = id => E.lockOut[id] > 0 ? needList(E.lockOut[id]) : [];
const inNeed = id => E.lockIn[id] > 0 ? needList(E.lockIn[id]) : [];
const hasCond = d => E.lockOut[d.id] !== 0 || E.lockIn[d.id] !== 0 || SPECIAL.has(d.id);
function badge(d) {
  if (E.lockOut[d.id] === -1) return '<span class="tag w">Story only</span>';
  const f = outNeed(d.id);
  if (f.length) return `<span class="tag w" title="${esc(C(f[0]).h.replace(/<[^>]+>/g, ""))}">${C(f[0]).t}</span>`;
  return SPECIAL.has(d.id) ? '<span class="tag">Special recipe</span>' : "";
}
const RES = { d: "Drain", D: "Drain 50%", r: "Repel", R: "Repel 50%", n: "Null", 1: "12%", 2: "25%", 3: "37%", s: "50%", 5: "62%", 6: "75%", 7: "87%", "-": "100%", w: "150%", W: "200%", x: "250%", X: "300%" };
const RS = { d: "Dr", D: "Dr", r: "Rp", R: "Rp", n: "Nu", 1: "12", 2: "25", 3: "37", s: "50", 5: "62", 6: "75", 7: "87", "-": "·", w: "150", W: "200", x: "250", X: "300" };
const rc = c => "dDrRn123s".includes(c) ? "good" : "wWxX".includes(c) ? "bad" : "";
const RE = ["Sword", "Gun", "Fire", "Ice", "Elec", "Force", "Nerve", "Expel", "Death", "Curse", "Bind", "Rush", "Punch", "Kick", "Flying", "Alm."];
const ST = ["St", "In", "Ma", "Vi", "Ag", "Lu"];
function pDemons() {
  const o = V.list;
  app.innerHTML = `<div class="bar"><input type="search" id="q" placeholder="Search by name or race" value="${esc(o.q)}" class="q" style="width:210px" aria-label="Search demons">
  ${segHtml("sort", [["race", "Race"], ["lvl", "Level"], ["name", "Name"]])}
  <select id="race" aria-label="Race"><option value="">All races</option>${[...new Set(LIST.map(d => d.race))].sort((a, b) => a - b).map(i => `<option value="${i}" ${o.race === String(i) ? "selected" : ""}>${RN(i)}</option>`).join("")}</select>
  <select id="lc" aria-label="Alignment"><option value="">All alignments</option>${LCN.map((t, i) => `<option value="${i}" ${o.lc === String(i) ? "selected" : ""}>${t}</option>`).join("")}</select>
  <label><input type="checkbox" id="cond" ${o.cond ? "checked" : ""}> Only with special conditions</label><span class="count" id="cnt"></span></div>
  <table class="cards dl"><thead><tr><th>Race</th><th class="n">Lvl</th><th>Name</th><th>Condition</th><th class="n">HP</th><th class="n">MP</th>${ST.map(x => `<th class="n hide">${x}</th>`).join("")}${RE.map(x => `<th class="n res14" title="Damage taken: ${x === "Alm." ? "Almighty" : x}">${x.slice(0, 3)}</th>`).join("")}</tr></thead><tbody id="rows"></tbody></table>`;
  const fill = () => {
    const q = fold(o.q), byName = (a, b) => nm(a).localeCompare(nm(b));
    const L = LIST.filter(d => hit(d, q) && (o.race === "" || d.race === +o.race) && (o.lc === "" || d.lc === +o.lc) && (!o.cond || hasCond(d)));
    L.sort(o.sort === "race" ? (a, b) => a.race - b.race || b.lvl - a.lvl || byName(a, b) : o.sort === "lvl" ? (a, b) => a.lvl - b.lvl || a.race - b.race || byName(a, b) : byName);
    let last = -1, h = "";
    for (const d of L) {
      if (o.sort === "race" && d.race !== last) {
        last = d.race;
        const n = L.filter(x => x.race === last).length;
        h += `<tr class="race"><td colspan="28">${RN(last)}<small>${n} demon${n > 1 ? "s" : ""}</small></td></tr>`;
      }
      h += `<tr class="go" tabindex="0" data-d="${d.id}"><td class="c-race">${RN(d.race)}</td><td class="n c-lvl">${d.lvl}</td><td class="c-name"><b class="${LC[d.lc]}" title="${LCN[d.lc]}">${esc(nm(d))}</b></td><td class="c-cond">${badge(d)}</td><td class="n c-hp">${d.hp}</td><td class="n c-hp">${d.mp}</td>${d.stats.map(x => `<td class="n hide">${x}</td>`).join("")}${[...d.resists].map((c, i) => `<td class="n res14 ${rc(c)}" title="${RE[i]}: ${RES[c]}">${RS[c]}</td>`).join("")}</tr>`;
    }
    $("#rows").innerHTML = h || '<tr><td colspan="28" class="empty">No demon matches these filters.</td></tr>';
    $("#cnt").textContent = `${L.length} of ${LIST.length} demons`;
  };
  seg($("#sort"), o.sort, s => { o.sort = s; fill(); });
  $("#q").oninput = e => { o.q = e.target.value; fill(); };
  $("#race").onchange = e => { o.race = e.target.value; fill(); };
  $("#lc").onchange = e => { o.lc = e.target.value; fill(); };
  $("#cond").onchange = e => { o.cond = e.target.checked; fill(); };
  fill();
}

/* ---------- demon page ---------- */
function condCard(d) {
  if (E.lockOut[d.id] === -1) return `<div class="card cond"><h3>Cannot be made by fusion</h3>${esc(nm(d))} only joins you in a story event, and can never be an ingredient.</div>`;
  const L = outNeed(d.id).map(f => `<b>${C(f).t}.</b> ${C(f).h}`);
  for (const p of T.pairs) if (p[2] === d.id) L.push(`<b>Special pair:</b> ${N(p[0])} + ${N(p[1])}.`);
  for (const p of T.trios) if (p[3] === d.id) L.push(`<b>Special triple:</b> ${p.slice(0, 3).map(N).join(" + ")}.`);
  if (d.id === 53) L.push(`<b>Special triple:</b> any three ${RN(22)} demons.`);
  if (E.lockIn[d.id] === -1) L.push(`${esc(nm(d))} can never be used as an ingredient.`);
  inNeed(d.id).forEach(f => L.push(`<b>As an ingredient:</b> ${C(f).h}`));
  return (L.length ? `<div class="card cond"><h3>Special conditions, besides the recipe</h3>${ul(L)}</div>` : "") +
    `<div class="card"><h3>Always required</h3>${ul(general(d))}</div>`;
}
const cost = s => s.cost > 1000 ? s.cost - 1000 + " MP" : "–";
const INH = { 2: "Fire", 3: "Ice", 4: "Electricity", 5: "Force", 6: "Nerve", 7: "Expel", 8: "Death", 9: "Curse", 10: "Bind", 15: "Almighty and support" };
/** Skills that demon `d` may get from its ingredients, by the rules of E.inherit and the free places it has. */
function heritable(d) {
  if (E.lockOut[d.id] === -1) return [];
  const type = T.inherit[d.id], st = s => T.skillType[s], S = new Set();
  const main = d.sk.filter(s => s < 0x40 && st(s) !== 15 && st(s) === type), free = 6 - d.sk.length;
  for (const p of LIST) if (E.lockIn[p.id] !== -1) for (const s of p.sk) {
    if (d.sk.includes(s)) continue;
    if (free && s >= 0x24 && s < 0x3a) S.add(s);
    if (T.inherit[p.id] === type && s < 0x40 && st(s) === type && (free || main.some(x => x < s))) S.add(s);
  }
  return [...S].sort((a, b) => a - b);
}
const gains = (d, ids) => E.inherit(d.id, ids, ids.map(x => BY[x].sk)).filter(s => !d.sk.includes(s));
function heritCard(d) {
  if (E.lockOut[d.id] === -1) return "";
  const H = heritable(d), free = 6 - d.sk.length;
  return `<h3 style="margin-top:16px">Skills it can inherit</h3><p class="sub" style="margin:0 0 8px">${free ? `${free} of its 6 skill places ${free > 1 ? "are" : "is"} free. A fused ${esc(nm(d))} fills ${free > 1 ? "them" : "it"} with skills from its ingredients, so in the game it can know more than the list above.` : "All its 6 skill places are taken" + (H.length ? ", but a skill of its type can replace a weaker one." : ", so it inherits nothing.")}${H.length ? " Select a skill to see the recipes that give it." : ""}</p>
  <div class="chips">${H.map(k => `<button class="tag w inh" data-s="${k}" title="${esc(SK[k].effect || SK[k].element)}">${esc(SK[k][mode])}</button>`).join("")}</div>`;
}
const box = (k, v, c = "") => `<div class="st"><small>${k}</small><span class="${c}">${v}</span></div>`;
let cache = {};
function pDemon() {
  const d = BY[V.demon], o = other(d), ld = { l: "Light", n: "Neutral", d: "Dark" }[d.align[0].toLowerCase()];
  app.innerHTML = `<h2 class="${LC[d.lc]}">${esc(nm(d))}</h2><div class="sub">${RN(d.race)} · Level ${d.lvl} · ${ld === LCN[d.lc] ? ld : ld + "-" + LCN[d.lc]}${o !== nm(d) ? ` · also called ${esc(o)}` : ""}</div>
  ${TOUCH && E.lockOut[d.id] !== -1 ? `<button class="btn jump" onclick="$('#tabs').scrollIntoView({behavior:'smooth'})">See the recipes &#8595;</button>` : ""}<div class="grid"><div>${condCard(d)}</div>
  <div class="card"><h3>Stats</h3><div class="stats">${box("HP", d.hp)}${box("MP", d.mp)}${box("CP", d.cp)}${ST.map((k, i) => box(k, d.stats[i])).join("")}</div>
  <div class="stats" style="margin-top:8px">${["Attack", "Min hits", "Max hits", "Phys. atk", "Phys. hit", "Defense", "Evasion", "Mag. atk", "Mag. hit"].map((k, i) => box(k, d.atks[i])).join("")}</div><div class="sub" style="margin:10px 0 0">Drop: ${esc(drop(d))} · Inherits: ${INH[T.inherit[d.id]]}</div></div>
  <div class="card"><h3>Damage taken</h3><div class="stats">${[...d.resists].map((c, i) => box(RE[i], RES[c], rc(c))).join("")}</div></div></div>
  <div class="card"><h3>Its own skills</h3>${d.sk.length ? `<table class="cards ds"><tbody>${d.sk.map(k => { const s = SK[k]; return `<tr><td><b>${esc(s[mode])}</b></td><td>${s.element}</td><td>${cost(s)}</td><td>${s.power ? "Power " + s.power : ""}</td><td>${esc(s.effect || "")}</td><td>${esc(s.target || "")}</td></tr>`; }).join("")}</tbody></table>` : '<span class="sub">No skills.</span>'}${heritCard(d)}</div>
  <div class="tabs" id="tabs" role="tablist"></div><div id="rec"></div>`;
  const no = E.lockOut[d.id] === -1, nouse = E.lockIn[d.id] === -1;
  const TB = [["f2", "How to fuse: 2 demons", no], ["f3", "How to fuse: 3 demons", no], ["fr", "Random 3-demon", !pool().includes(d.id)],
    ["u2", "Use with 1 demon", nouse], ["u3", "Use with 2 demons", nouse]].filter(x => !x[2]);
  if (!TB.length) return;
  V.inh = "";
  app.querySelectorAll(".inh").forEach(b => { b.onclick = () => { V.inh = b.dataset.s; if (V.tab !== "f3") V.tab = "f2"; show(); $("#tabs").scrollIntoView({ behavior: "smooth" }); }; });
  if (!TB.some(t => t[0] === V.tab)) V.tab = TB[0][0];
  const show = () => {
    $("#tabs").innerHTML = TB.map(([k, t]) => `<button role="tab" data-t="${k}" class="${V.tab === k ? "on" : ""}">${t}</button>`).join("");
    $("#tabs").querySelectorAll("button").forEach(b => { b.onclick = () => { V.tab = b.dataset.t; show(); }; });
    if (TOUCH) { const on = $("#tabs .on"); $("#tabs").scrollLeft = on.offsetLeft - 16; }
    $("#rec").innerHTML = '<div class="empty">Working out the recipes…</div>';
    const t = V.tab;
    const work = () => { if (V.page === "demon" && V.demon === d.id && V.tab === t) table(d, t, recipes(d, t)); };
    if (TOUCH) requestAnimationFrame(() => setTimeout(work, 0)); else setTimeout(work, 0); // phones: paint the message first
  };
  show();
}
function recipes(d, tab) {
  const key = d.id + tab;
  if (cache[key]) return cache[key];
  if (Object.keys(cache).length > 12) cache = {};
  let rows, fails = 0;
  if (tab === "f2") rows = pairs(d.id);
  else if (tab === "f3") rows = trios(r => r === d.id);
  else if (tab === "fr") rows = trios((r, a, b, c) => r === E.RANDOM && !isHu(a) && !isHu(b) && !isHu(c) && a !== d.id && b !== d.id && c !== d.id);
  else if (tab === "u3") rows = trios(r => { if (r === E.FAIL) fails++; return r !== E.FAIL; }, d.id);
  else {
    rows = [];
    for (const b of usable) if (b !== d.id) {
      if (E.isRandom2(d.id, b)) { rows.push({ i: [d.id, b], m: lockBits(d.id) | lockBits(b), odds: E.odds2(d.id, b), r: 0 }); continue; }
      const r = E.fast2(d.id, b);
      if (r === E.FAIL) fails++; else rows.push({ i: [d.id, b], m: E.needs(), r });
    }
  }
  rows.fails = fails;
  return (cache[key] = rows);
}
const unpack = (R, x) => { const v = R.R[x]; return { i: [v & 255, v >> 8 & 255, v >> 16 & 255], m: R.M[x], r: R.O[x], o: v < 0 }; };
const chance = p => p < 0.001 ? "<0.1%" : pct(p);
const oddsHtml = (odds, max = 8) => { // the likeliest results; the rest opens on a click
  const L = Object.entries(odds).sort((a, b) => b[1] - a[1] || E.lvl[+b[0]] - E.lvl[+a[0]]);
  const one = ([k, p]) => (+k === E.FAIL ? '<span class="tag">Cannot fuse</span>' : link(+k)) + `<span class="tag">${chance(p)}</span>`;
  return `<div class="chips">${L.slice(0, max).map(one).join("")}${L.length > max ? `<button class="btn more" data-more="${esc(L.slice(max).map(one).join(""))}">+${L.length - max} more</button>` : ""}</div>`;
};
document.addEventListener("click", e => { const b = e.target.closest("[data-more]"); if (b) b.outerHTML = b.dataset.more; });
function table(d, tab, R) {
  const tri = !!R.R, use = tab[0] === "u", n = tri ? R.R.length : R.length, get = x => tri ? unpack(R, x) : R[x];
  const o = { q: "", max: "", sort: use ? "res" : "sum", cond: false, inh: "" }, PP = 100, lv = E.lvl;
  const H = tab === "f2" || tab === "f3" ? heritable(d) : [];
  if (H.includes(+V.inh)) o.inh = V.inh;
  let page = 0, ix = [];
  const intro = {
    f2: "", f3: "The order of the three demons does not matter, unless a recipe says so. Triples with a human can also give this demon by chance: try them in the Calculator.",
    fr: `These triples give a random demon below your hero's level. At level ${hero}, all ${num(pool().length)} possible demons are equally likely, so each try has about a <b>1 in ${num(pool().length)}</b> chance of giving ${esc(nm(d))}.`,
    u2: "What you get by adding one more demon.", u3: "What you get by adding two more demons.",
  }[tab];
  $("#rec").innerHTML = `${intro ? `<div class="sub" style="margin-bottom:10px">${intro}${R.fails ? ` ${num(R.fails)} combination${R.fails > 1 ? "s" : ""} cannot be fused and ${R.fails > 1 ? "are" : "is"} not listed.` : ""}</div>` : ""}
  <div class="bar"><input type="search" id="rq" placeholder="Filter: ingredient${use ? " or result" : ""}" class="q" style="width:220px" aria-label="Filter recipes" title="Separate several demons with a comma">
  <label>Ingredients up to level <input id="rm" type="number" min="1" max="99" style="width:74px"></label>
  <label>Sort by <select id="rs">${use ? '<option value="res">Result level, high to low</option><option value="resl">Result level, low to high</option>' : ""}<option value="sum">Lowest total level</option><option value="max">Lowest top level</option><option value="race">Ingredient race</option></select></label>
  ${H.length ? `<label>Inherits <select id="ri"><option value="">Any skill</option>${H.map(k => `<option value="${k}">${esc(SK[k][mode])}</option>`).join("")}</select></label>` : ""}
  <label><input type="checkbox" id="rc"> Hide recipes with story conditions</label><span class="count" id="rn"></span></div>
  <table class="cards rec"><thead id="rh"></thead><tbody id="rb"></tbody></table><div class="pager" id="rp"></div>`;
  const top = r => r.odds ? Math.max(...Object.keys(r.odds).map(x => +x === E.FAIL ? 0 : lv[+x])) : r.r === E.RANDOM ? -1 : lv[r.r];
  const filter = () => {
    const S = o.q.split(/[,+]/).map(fold).filter(Boolean).map(t => {
      const s = new Uint8Array(512);
      LIST.forEach(x => { if (hit(x, t)) s[x.id] = 1; });
      return s;
    });
    const mx = +o.max || 999, K = new Float64Array(n);
    ix = [];
    for (let x = 0; x < n; x++) {
      const r = get(x), I = use ? r.i.filter(y => y !== d.id) : r.i;
      if ((o.cond && r.m) || I.some(y => lv[y] > mx)) continue;
      if (S.length && !S.every(s => I.some(y => s[y]) || (use && (r.odds ? Object.keys(r.odds).some(y => s[+y]) : s[r.r])))) continue;
      if (o.inh && !gains(d, r.i).includes(+o.inh)) continue;
      let sum = 0, m = 0, race = 0;
      for (const y of I) { sum += lv[y]; if (lv[y] > m) m = lv[y]; race = race * 256 + y; }
      const t = use ? top(r) : 0;
      K[x] = o.sort === "sum" ? sum * 1000 + m : o.sort === "max" ? m * 1000 + sum : o.sort === "race" ? race : (o.sort === "res" ? 200 - t : t < 0 ? 999 : t) * 1000 + sum;
      ix.push(x);
    }
    ix.sort((a, b) => K[a] - K[b] || a - b);
    page = 0; show();
  };
  const result = r => r.odds ? oddsHtml(r.odds) : r.r === E.RANDOM ? `<span class="tag">${r.i.some(isHu) ? "Random: see the Calculator" : `Random: 1 of ${pool().length} demons`}</span>` : link(r.r);
  const show = () => {
    const odd = tab === "f2" && R.some(r => r.p), k = (tri ? 3 : 2) - (use ? 1 : 0);
    $("#rh").innerHTML = `<tr>${Array.from({ length: k }, (_, i) => `<th>${use ? "Add" : "Ingredient " + (i + 1)}</th>`).join("")}${use ? "<th>Result</th>" : ""}${odd ? "<th>Chance</th>" : ""}${H.length ? "<th>Inherits</th>" : ""}<th>Notes</th></tr>`;
    $("#rb").innerHTML = ix.slice(page * PP, page * PP + PP).map(x => {
      const r = get(x), L = use ? r.i.filter(y => y !== d.id) : r.i;
      return `<tr>${L.map(y => `<td class="c-ing">${link(y)}</td>`).join("")}${use ? `<td class="c-res">${result(r)}</td>` : ""}${odd ? `<td class="c-pct${r.p ? "" : " sure"}">${r.p ? chance(r.p) : "Always"}</td>` : ""}${H.length ? `<td class="c-inh">${gains(d, r.i).map(s => `<span class="tag w">${esc(SK[s][mode])}</span>`).join(" ")}</td>` : ""}<td class="c-note">${tags(r.m)}${r.o ? ` <span class="tag" title="The game checks the first step of this fusion only against the first two demons picked">Pick ${N(r.i[2])} last</span>` : ""}${!tri && isEl(r.i[0]) && isEl(r.i[1]) && r.i[0] !== r.i[1] ? ` <span class="tag" title="Two elements give the best demon of a race near your hero's level">For a level ${hero} hero</span>` : ""}</td></tr>`;
    }).join("") || `<tr><td colspan="6" class="empty">${n && o.inh ? "No recipe here gives this skill when each ingredient knows only its own skills. An ingredient that inherited it before can still pass it on." : n ? "No recipe matches these filters." : "No recipe gives this demon."}</td></tr>`;
    $("#rn").textContent = ix.length === n ? `${num(n)} recipe${n === 1 ? "" : "s"}` : `${num(ix.length)} of ${num(n)} recipes`;
    const P = Math.ceil(ix.length / PP);
    $("#rp").innerHTML = P > 1 ? `<button class="btn" data-g="0">First</button><button class="btn" data-g="${page - 1}">Previous</button>Page ${num(page + 1)} of ${num(P)}<button class="btn" data-g="${page + 1}">Next</button><button class="btn" data-g="${P - 1}">Last</button>` : "";
    $("#rp").querySelectorAll("button").forEach((b, i) => {
      b.disabled = i < 2 ? page === 0 : page === P - 1;
      b.onclick = () => { page = +b.dataset.g; show(); $("#tabs").scrollIntoView(); };
    });
  };
  let tm;
  const later = () => { clearTimeout(tm); tm = setTimeout(filter, n > 2e5 ? 350 : 60); };
  $("#rq").oninput = e => { o.q = e.target.value; later(); };
  $("#rm").oninput = e => { o.max = e.target.value; later(); };
  $("#rs").value = o.sort;
  $("#rs").onchange = e => { o.sort = e.target.value; filter(); };
  if (H.length) { $("#ri").value = o.inh; $("#ri").onchange = e => { V.inh = o.inh = e.target.value; filter(); }; }
  $("#rc").onchange = e => { o.cond = e.target.checked; filter(); };
  filter();
}

/* ---------- calculator ---------- */
function pCalc() {
  app.innerHTML = `<h2>Calculator</h2><div class="sub">Pick two or three demons to see what they become.</div><div class="calc">${[0, 1, 2].map(i => `<div class="slot"><label for="s${i}">Demon ${i + 1}${i > 1 ? " (optional)" : ""}</label><div class="in"><div class="pickwrap"><input id="s${i}" autocomplete="off" placeholder="Type a name"></div><button class="btn" data-x="${i}" aria-label="Clear demon ${i + 1}">✕</button></div><div class="sub" id="i${i}" style="margin:5px 2px 0"></div></div>`).join("")}</div><div id="out"></div>`;
  const opts = LIST.slice().sort((a, b) => nm(a).localeCompare(nm(b)));
  [0, 1, 2].forEach(i => {
    const inp = $("#s" + i);
    let drop = null, cur = 0, L = [];
    const text = () => V.calc[i] === null ? "" : nm(BY[V.calc[i]]);
    const close = () => { if (drop) { drop.remove(); drop = null; } };
    const set = id => { V.calc[i] = id; inp.value = text(); close(); out(); };
    const open = all => {
      const q = all ? "" : fold(inp.value);
      L = opts.filter(d => hit(d, q) && !V.calc.some((x, j) => j !== i && x === d.id));
      cur = 0;
      if (!drop) { drop = document.createElement("div"); drop.className = "pick"; inp.parentNode.append(drop); }
      drop.innerHTML = L.map((d, k) => `<div data-k="${k}" class="${k ? "" : "on"}"><span class="${LC[d.lc]}">${esc(nm(d))}</span><small>${RN(d.race) + " " + d.lvl}</small></div>`).join("") || "<div>No demon found</div>";
      drop.onmousedown = e => { e.preventDefault(); const t = e.target.closest("[data-k]"); if (t) set(L[+t.dataset.k].id); };
    };
    inp.value = text();
    if (TOUCH) {
      inp.readOnly = true; inp.placeholder = "Tap to choose";
      inp.onclick = () => pickSheet("Demon " + (i + 1), opts.filter(d => !V.calc.some((x, j) => j !== i && x === d.id)), set);
      $(`[data-x="${i}"]`).onclick = () => set(null);
      return;
    }
    inp.onfocus = () => { inp.select(); open(true); };
    inp.oninput = () => open(false);
    inp.onblur = () => { close(); inp.value = text(); };
    inp.onkeydown = e => {
      if (!drop) return;
      if (e.key === "ArrowDown" || e.key === "ArrowUp") {
        e.preventDefault();
        cur = Math.max(0, Math.min(L.length - 1, cur + (e.key === "ArrowDown" ? 1 : -1)));
        [...drop.children].forEach((c, k) => c.classList.toggle("on", k === cur));
        drop.children[cur].scrollIntoView({ block: "nearest" });
      }
      if (e.key === "Enter" && L[cur]) { set(L[cur].id); if (i < 2) $("#s" + (i + 1)).focus(); }
      if (e.key === "Escape") close();
    };
    $(`[data-x="${i}"]`).onclick = () => set(null);
  });
  function out() {
    [0, 1, 2].forEach(i => {
      const d = V.calc[i] === null ? null : BY[V.calc[i]];
      $("#i" + i).textContent = d ? `${rn(d.race)} · Level ${d.lvl} · ${LCN[d.lc]}` : "";
    });
    const P = V.calc.filter(x => x !== null);
    if (P.length < 2) { $("#out").innerHTML = '<div class="card empty">Choose at least two demons.</div>'; return; }
    const R = calc(P), fl = needList(R.m);
    $("#out").innerHTML = `<div class="card"><h3>Result</h3><div class="res">${R.html}</div><p class="sub" style="margin:8px 0 0">${R.why}</p></div>` +
      (fl.length ? `<div class="card cond"><h3>Special conditions, besides the recipe</h3>${ul(uniq(fl).map(f => `<b>${C(f).t}.</b> ${C(f).h}`))}</div>` : "") +
      (R.req ? `<div class="card"><h3>Always required</h3>${ul(R.req)}</div>` : "") + (R.skills || "");
  }
  out();
}
const RANDOM_REQ = ["The usual limits apply to the demon you get: level, alignment and not having it already."];
function skillCard(r, P) {
  const L = E.inherit(r, P, P.map(x => BY[x].sk)), own = BY[r].sk;
  return `<div class="card"><h3>Skills of the new ${esc(nm(BY[r]))}</h3><div class="chips">${L.map(k => `<span class="tag${own.includes(k) ? "" : " w"}" title="${esc(SK[k].effect || SK[k].element)}">${esc(SK[k][mode])}</span>`).join("")}</div><p class="sub" style="margin:8px 0 0">${L.some(k => !own.includes(k)) ? '<span style="color:var(--warn)">Yellow</span> skills are inherited. ' : "Nothing new is inherited. "}This assumes each ingredient knows only its own initial skills. Skills it inherited before can pass on too.</p></div>`;
}
function calc(P) {
  const two = P.length === 2, dark = P.filter(x => E.race[x] >= E.DARK).length, el = P.filter(isEl).length, hu = P.filter(isHu).length;
  const fail = why => ({ m: 0, html: "Cannot be fused", why });
  const bad = P.find(x => E.lockIn[x] === -1);
  if (bad !== undefined) return fail(`${N(bad)} can never be used as an ingredient.`);
  const how = "At most 32 draws decide the result: it needs the right alignment and a level below the limit";
  if (two && E.isRandom2(P[0], P[1])) return { m: lockBits(P[0]) | lockBits(P[1]), html: `<div class="odds">${oddsHtml(E.odds2(P[0], P[1]), 24)}</div>`, req: RANDOM_REQ, why: `Fusion with a human: the result is random. ${how}. These are the exact chances for a level ${hero} hero.` };
  const r = two ? E.two(P[0], P[1]) : E.three(P[0], P[1], P[2]), m = E.needs(), late = !two && E.ordered();
  if (r === E.RANDOM && hu) return { m, html: `<div class="odds">${oddsHtml(E.odds3(P[0], P[1], P[2]), 24)}</div>`, req: RANDOM_REQ, why: `Triple with a human: the human first fuses with the lower-level demon, at random. Then the result fuses with the other one. These are the exact chances for a level ${hero} hero.` };
  if (r === E.RANDOM) return { m, html: `Random: 1 of ${pool().length} demons`, req: RANDOM_REQ, why: `These families give a random demon below your hero's level (${hero}), all equally likely. A demon's page has a "Random 3-demon" tab when it can come out of these fusions.` };
  let why = "";
  if (late) { // the third demon picked can change the result
    const other = [[P[0], P[2], P[1]], [P[1], P[2], P[0]]].map(q => [q, E.three(...q)]).filter(x => x[1] !== r && x[1] !== E.RANDOM);
    if (other.length) why = ` The order matters here: ${other.map(([q, x]) => `picking ${N(q[2])} last ${x === E.FAIL ? "fails" : `gives ${N(x)}`}`).join(", and ")}.`;
  }
  if (r === E.FAIL) return Object.assign(fail((!two && hu > 1 ? "A triple can have only one human." : two && E.race[P[0]] === E.race[P[1]] ? "Two demons of this race have no result." : "The game has no result for this fusion, or the result would be one of the ingredients.") + why), {});
  const same = two && E.tribe[P[0]] === E.tribe[P[1]], sp = two ? T.pairs.some(p => p[2] === r && P.includes(p[0]) && P.includes(p[1])) : T.trios.some(p => p[3] === r && P.every(x => p.slice(0, 3).includes(x)));
  let w;
  if (sp) w = two ? "Special pair." : "Special triple.";
  else if (two && P.includes(E.SLIME)) w = `${N(E.SLIME)} always gives the other demon back.`;
  else if (r === E.SLIME && dark) w = "The levels of these demons do not match, according to the dark fusion rule.";
  else if (two && el === 2) w = `Two elements choose the race. The demon is the best one near your hero's level (${hero}): change the level at the top to see others.`;
  else if (two && E.race[P[0]] === E.race[P[1]] && isEl(r)) w = "Two demons of the same race give an element.";
  else if (two && E.race[P[0]] === E.race[P[1]]) w = "Two dark demons of the same race have a fixed result race.";
  else if (same && !dark) w = "Two races of the same family: the result stays in the family.";
  else if (two && el) w = `The element moved the demon ${E.lvl[r] > E.lvl[P.find(x => !isEl(x))] ? "up" : "down"} inside its race.`;
  else if (el) w = `Triple with ${["", "one element", "two elements", "three elements"][el]}.`;
  else if (dark) w = dark === 3 ? "Three dark demons: the highest-level one moves up to three ranks up." : "Dark fusion rule.";
  else if (two) w = `${RN(E.race[r])} from the Race Chart, at level ${((E.lvl[P[0]] + E.lvl[P[1]]) >> 1) + 3} or above if there is one.`;
  else if (P.some(x => E.race[x] === 22)) w = `Triple with ${RN(22)} demons.`;
  else w = "Found from the families and the average level of the three demons.";
  return { m, html: link(r), why: w + why, req: general(BY[r], dark === 3), skills: skillCard(r, P) };
}

/* ---------- skills ---------- */
function pSkills() {
  const els = [...new Set(DATA.skills.map(s => s.element).filter(Boolean))].sort(), who = {};
  LIST.forEach(d => d.sk.forEach(k => (who[k] = who[k] || []).push(d)));
  app.innerHTML = `<div class="bar"><input type="search" id="q" placeholder="Search skills or demons" value="${esc(V.sq)}" class="q" style="width:210px" aria-label="Search skills"><select id="el" aria-label="Element"><option value="">All elements</option>${els.map(e => `<option ${V.sel === e ? "selected" : ""}>${e}</option>`).join("")}</select>
  ${segHtml("so", [["element", "Element"], ["name", "Name"], ["cost", "Cost"], ["power", "Power"]])}<span class="count" id="cnt"></span></div>
  <table class="cards sk"><thead><tr><th>Element</th><th>Name</th><th>Cost</th><th class="n">Power</th><th>Effect</th><th>Target</th><th>Known by</th></tr></thead><tbody id="rows"></tbody></table>`;
  const fill = () => {
    const q = fold(V.sq), byName = (a, b) => a[mode].localeCompare(b[mode]);
    const L = DATA.skills.filter(s => (!V.sel || s.element === V.sel) && (!q || fold(s.game).includes(q) || fold(s.site).includes(q) || (who[s.id] || []).some(d => fold(d.game).includes(q) || fold(d.site).includes(q))));
    L.sort({ name: byName, cost: (a, b) => (a.cost || 0) - (b.cost || 0) || byName(a, b), power: (a, b) => (b.power || 0) - (a.power || 0) || byName(a, b), element: (a, b) => (a.element || "~").localeCompare(b.element || "~") || byName(a, b) }[V.ssort]);
    $("#rows").innerHTML = L.map(s => `<tr><td class="s-el">${s.element || "–"}</td><td class="s-nm"><b>${esc(s[mode])}</b></td><td class="s-co" style="white-space:nowrap">${cost(s)}</td><td class="n s-po">${s.power || "–"}</td><td class="s-ef">${esc(s.effect || "")}</td><td class="s-ta">${esc(s.target || "")}</td><td class="s-by">${s.enemy ? '<span class="tag">Enemies only</span> ' : ""}<div class="chips">${(who[s.id] || []).sort((a, b) => a.lvl - b.lvl).map(d => link(d.id)).join("")}</div></td></tr>`).join("") || '<tr><td colspan="7" class="empty">No skill matches.</td></tr>';
    $("#cnt").textContent = `${L.length} of ${DATA.skills.length} skills`;
  };
  $("#q").oninput = e => { V.sq = e.target.value; fill(); };
  $("#el").onchange = e => { V.sel = e.target.value; fill(); };
  seg($("#so"), V.ssort, s => { V.ssort = s; fill(); });
  fill();
}

/* ---------- charts ---------- */
const FAM = ["Deities", "Icons", "Nethers", "Aerials", "Dragons", "Avians", "Beasts", "Brutes"];
function hover(t) {
  t.onmouseover = e => {
    const c = e.target.closest("td");
    t.querySelectorAll(".hi").forEach(x => x.classList.remove("hi"));
    if (!c) return;
    [...c.parentNode.cells].forEach(x => x.classList.add("hi"));
    [...t.rows].forEach(r => r.cells[c.cellIndex] && r.cells[c.cellIndex].classList.add("hi"));
  };
}
function pRaces() {
  const R = Array.from({ length: 26 }, (_, i) => i + 1), HU = r => T.tribe[r] === E.HUMAN, els = [50, 51, 52, 53, 54, 55, 56, 57];
  const cell = (a, b) => {
    const t = `${rn(a)} + ${rn(b)}: `;
    if (HU(a) !== HU(b)) return ["rnd", "?", t + "random result"];
    if (a === b) {
      const c = T.same[a];
      return c === 0 ? ["sp", "★", t + "see the table below"] : c === 255 ? ["no", "–", t + "cannot be fused"] : ["sp", nm(BY[c]).slice(0, 4), t + nm(BY[c])];
    }
    if (HU(a)) return ["no", "–", t + "cannot be fused"];
    if (T.tribe[a] === T.tribe[b]) return ["fam", "=", t + "same family, the result stays in the family"];
    if (a === 8 || b === 8) return ["sp", "↕", t + "the element moves the demon up or down in rank, see the table below"];
    const c = T.race2[a * 26 + b];
    return c === 255 ? ["no", "–", t + "cannot be fused"] : ["", ab(c), t + rn(c)];
  };
  const mv = n => n < 0 ? ["no", "–"] : n ? ["good", "▲" + n] : ["bad", "▼1"];
  const top = r => LIST.filter(d => d.race === r).sort((a, b) => a.id - b.id)[0], dk = Array.from({ length: 14 }, (_, i) => i + 27);
  app.innerHTML = `${chartTabs()}<h2>Race Chart</h2><div class="sub">Result race of two demons. ${TOUCH ? "Tap" : "Point at"} a cell to read it in full. <span class="neu">=</span> same family, <span style="color:var(--warn)">yellow</span> elements, <span style="color:var(--rnd)">?</span> random. Dark races follow other rules, at the bottom of this page.</div>
  <div class="chart"><table id="rt"><thead><tr><th></th>${R.map(r => `<th title="${RN(r)}">${ab(r)}</th>`).join("")}</tr></thead><tbody>${R.map(a => `<tr><th>${RN(a)}</th>${R.map(b => { const [k, t, h] = cell(a, b); return `<td class="${k}" title="${esc(h)}">${esc(t)}</td>`; }).join("")}</tr>`).join("")}</tbody></table></div>
  <div class="grid" style="margin-top:16px;grid-template-columns:repeat(auto-fit,minmax(min(100%,520px),1fr))"><div class="card"><h3>Element + demon</h3><div class="sub">How many ranks the demon moves inside its own race.</div><div class="chart" style="max-height:none"><table id="et"><thead><tr><th></th>${els.map(e => `<th title="${N(e)}">${esc(nm(BY[e]).slice(0, 6))}</th>`).join("")}</tr></thead><tbody>${R.concat(dk).filter(r => !HU(r) && r !== 8 && top(r) && E.lockIn[top(r).id] !== -1 || r === 1 || r === 35).map(r => `<tr><th>${RN(r)}</th>${els.map(e => { const [k, t] = mv(E.nibble(T.first[r] - 1, e)); return `<td class="${k}">${t}</td>`; }).join("")}</tr>`).join("")}</tbody></table></div></div>
  <div class="card"><h3>Element + element</h3><div class="sub">The pair chooses the race. The demon is the best one near your hero's level: these are the results at level ${hero}.</div><table><tbody>${els.flatMap((a, i) => els.slice(i + 1).map(b => { const q = T.elemPair[(a - 50) * 8 + b - 50], x = E.two(a, b); return `<tr><td>${N(a)} + ${N(b)}</td><td>${q === 255 ? "Cannot be fused" : RN(q)}</td><td>${q === 255 || x === E.FAIL ? "" : link(x)}</td></tr>`; })).join("")}</tbody></table></div></div>
  <div class="card"><h3>Dark races</h3><p class="sub">A dark demon with a light or neutral one, and two dark demons of different races, follow the rules in "How Fusion Works". Two dark demons of the same race give:</p><div class="chips">${dk.filter(r => LIST.some(d => d.race === r)).map(r => `<span class="tag">${RN(r)} × 2 → ${T.same[r] === 255 ? "nothing" : RN(T.same[r])}</span>`).join("")}</div></div>`;
  hover($("#rt")); hover($("#et"));
}
function pTriple() {
  let h = "";
  for (let a = 0; a < 8; a++) for (let b = a + 1; b < 8; b++) {
    const p = T.tribePair[a * 12 + b];
    h += `<tr><th>${FAM[a]} + ${FAM[b]}</th>${FAM.map((f, c) => { const q = T.triRace[c * 22 + p]; return `<td class="${q === 255 ? "rnd" : ""}"${TOUCH ? ` title="${FAM[a]} + ${FAM[b]}, then ${f}: ${q === 255 ? "random result" : RN(q)}"` : ""}>${q === 255 ? "Random" : RN(q)}</td>`; }).join("")}</tr>`;
  }
  app.innerHTML = `${chartTabs()}<h2>Triple Chart</h2><div class="sub">The two lowest-level demons choose the row. The highest-level demon chooses the column.</div><div class="chart"><table id="tt"><thead><tr><th>Two lowest levels</th>${FAM.map(f => `<th>${f}</th>`).join("")}</tr></thead><tbody>${h}</tbody></table></div>
  <div class="card" style="margin-top:16px"><h3>Families</h3><table><tbody>${FAM.map((f, t) => `<tr><td><b>${f}</b></td><td>${T.tribeRaces[t].map(RN).join(", ")}</td></tr>`).join("")}</tbody></table></div>`;
  hover($("#tt"));
}
function pRules() {
  const slime = N(E.SLIME), dk = [...new Set(LIST.map(d => d.race))].filter(r => r >= E.DARK).sort((a, b) => a - b), hu = [15, 26].map(RN).join(" and ");
  app.innerHTML = `<div class="rules"><h2>How Fusion Works</h2><div class="sub">These rules were read from the PlayStation game's own code.</div>
  <h3>Limits that always apply</h3>${ul(["Your hero's level must be equal to or above the result's level. With three dark demons, the result can be up to 9 levels higher.", "A Law hero cannot make Chaos demons, and a Chaos hero cannot make Law demons.", "You cannot make a demon you already have.", "If the result equals one of the ingredients, the fusion is not possible."])}
  <h3>Hero level</h3><p>Set it at the top of this window. It changes three kinds of fusion: two elements, pairs and triples with a human, and random triples.</p>
  <h3>Two demons</h3><p>The Race Chart gives the race. The result is the lowest demon of that race at or above the average level + 3, or the top demon if none is high enough.</p>
  ${ul([`<b>Same race:</b> gives an element, shown in the Race Chart. Two dark demons of the same race give another race instead, at the average level + 2 or above.`,
    "<b>Same family, other race:</b> average level + 3. The lowest match among the family's races wins.",
    "<b>Element with a demon:</b> moves the demon up or down inside its race.",
    `<b>Two different elements:</b> the pair chooses the race. You get its top demon if that one is below your hero's level. If not, you get the highest demon that is not above your hero, or a ${slime} if there is none.`,
    `<b>Dark with light or neutral, when the dark demon has the higher level:</b> add the two levels. An even total moves the dark demon one rank up. An odd total gives ${slime}.`,
    `<b>Dark with light or neutral, when it does not:</b> the total is checked in this order. Divisible by 7: the other demon moves two ranks up. By 5: one rank up. By 3: one rank down. Even: the dark demon moves one rank up. Anything else gives ${slime}.`,
    "<b>Two dark demons of different races:</b> the higher-level one moves one rank up.",
    `<b>${slime} with another demon:</b> gives the other demon back.`,
    `<b>${hu} with another demon:</b> random. The limit is a third of both demons' levels plus your hero's level, plus 4. The result is below it, and its alignment depends on the two ingredients.`])}
  <p>Dark races: ${dk.map(RN).join(", ")}.</p>
  <h3>Three demons</h3><p>The Triple Chart gives the race. The target is the average level, plus 8 if all three races are among the first twelve of the Race Chart (${RN(1)} to ${RN(12)}), plus 4 for two of them, plus 0 for one, minus 4 for none.</p>
  ${ul(["<b>Two lowest from the same family:</b> fuse those two, fuse the result with the third, then move one rank up.",
    "<b>One element:</b> fuse the other two, move one rank up, then fuse with the element.",
    `<b>Two elements:</b> opposite elements (${[50, 51, 52, 53].map(i => N(i) + " and " + N(i + 4)).join(", ")}) change the third demon's rank. Other pairs fuse together first, move one rank up, then fuse with the third demon.`,
    "<b>Three elements:</b> fixed results when all are high elements or all are low ones. Mixed ones fuse step by step.",
    "<b>One dark demon:</b> fuse the other two, move one rank up, then fuse with the dark one.",
    "<b>Two dark demons:</b> fuse those two, move one rank up, then fuse with the third.",
    "<b>Three dark demons:</b> the highest-level one moves up to three ranks up.",
    `<b>One human:</b> it fuses with the lower-level demon at random, and the result fuses with the other one. Two or more humans cannot be fused.`,
    `<b>${RN(22)}:</b> three of them give ${N(53)}. One or two fuse step by step.`,
    `<b>"Random" in the chart:</b> any demon below your hero's level, all equally likely.`,
    "<b>Pick order:</b> the game compares the first step's result only with the first two demons picked. In some triples, the demon picked last decides if the fusion works. The recipes say so."])}
  <h3>Skills</h3><p>The new demon has its own skills and inherits others until it has six.</p>
  ${ul(["First come elemental skills of its own type, from ingredients of that same type. Each demon's page shows its type.", "Then come support and healing skills from any ingredient.", "Skills that come later in the game's list go first.", "The recipes show what is inherited when each ingredient knows only its own skills. What an ingredient inherited before can pass on too."])}
  <h3>Accidents</h3><p>Each fusion has a 1 in 256 chance of going wrong and giving a random demon. With two ingredients, its level is up to 15 above your hero's. With three, up to 25 above. It never reaches level 75.</p>
  <h3>Demons with special conditions</h3>${ul(uniq(E.FLAGS).map(f => {
    const all = E.FLAGS.filter(g => COND[g].h === COND[f].h), used = LIST.filter(d => inNeed(d.id).some(g => all.includes(g))).length;
    const who = LIST.filter(d => outNeed(d.id).some(g => all.includes(g))).map(d => esc(nm(d))).join(", ");
    return `<b>${who}</b>${used ? " (as a result or an ingredient)" : ""}: ${C(f).h}`;
  }).concat([`<b>${N(0)} and ${N(222)}</b> only join you in story events. They can never be made or used in fusion.`, `<b>${[29, 30, 40].map(RN).join(", ")}</b> demons cannot be made or used either.`]))}
  <p class="sub" style="margin-top:20px">Resistances, attack values and skill descriptions come from aqiu384's megaten-fusion-tool (public domain).</p></div>`;
}
draw();
