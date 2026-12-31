// Screen and controls only: every game rule lives in core/ (C++).
const KEY = 'isla-brisa-v2', T = 32, VW = 15, VH = 10;
const GROUPS = [['Tranqui', '#3f9d5a'], ['Chispa', '#e8b51e'], ['Líder', '#d9483f'], ['Soñador', '#3b72c4']];
const BONDS = ['desconocidos', 'enemigos', 'conocidos', 'amigos', 'mejores amigos', 'pareja'];
const ITEMS = [ // [name, level, tile, kind, width, height, colour]
  ['Pasto', 1, 0], ['Camino', 1, 1], ['Agua', 1, 2], ['Arena', 2, 3],
  ['Árbol', 1, null, 0, 1, 1], ['Banca', 1, null, 1, 1, 1], ['Casa', 1, null, 2, 3, 2, '#d9644a'],
  ['Tienda', 1, null, 3, 5, 3, '#4a8fd9'], ['Fuente', 2, null, 4, 2, 2], ['Café', 3, null, 5, 6, 3, '#9b6a45'],
  ['Taller', 3, null, 6, 4, 2, '#7a67b8']];
const ERRORS = ['', 'Se desbloquea en un nivel mayor.', 'Se sale de la isla.', '', 'Ese espacio está ocupado.',
  'No se puede construir sobre agua.', 'Alguna puerta o personaje quedaría aislado.', 'Nada que deshacer.'];
const FOODS = ['Arroz', 'Sopa', 'Pan', 'Fruta', 'Pizza', 'Ensalada', 'Helado', 'Pescado', 'Pollo', 'Pasta', 'Queso', 'Torta'];
const $ = id => document.getElementById(id);
let api, state, mode = 'mirar', item = 1, cam = { x: 2, y: 3 }, inside = -1, selected = -1, log = [], drag = null;

const bytes = () => new Uint8Array(api.memory.buffer, api.isla_buffer(), 65536);
function write(text) {
  const data = new TextEncoder().encode(text).slice(0, 65000);
  bytes().set(data); bytes()[data.length] = 0;
}
function read(pointer) {
  const all = new Uint8Array(api.memory.buffer, pointer);
  return new TextDecoder().decode(all.subarray(0, all.indexOf(0)));
}
const say = text => { $('msg').textContent = text; };
function save() {
  try { localStorage.setItem(KEY, JSON.stringify({ at: Date.now(), data: read(api.isla_save()) })); } catch (e) {}
}

function newsText([type, a, b]) {
  const n = i => state.people[i] ? state.people[i].name : '';
  return [`${n(a)} y ${n(b)} se conocieron`, `${n(a)} y ${n(b)} ya son mejores amigos`, `${n(a)} y ${n(b)} pelearon`,
    `${n(a)} y ${n(b)} se amistaron`, `${n(a)} quiere declararse a ${n(b)}`, `${n(b)} no correspondió a ${n(a)}`,
    `${n(a)} y ${n(b)} son pareja`, `${n(a)} y ${n(b)} están en crisis`, `${n(a)} y ${n(b)} terminaron`,
    `${n(a)} tiene una preocupación`, `${n(a)} se fue de viaje`, `${n(a)} volvió de su viaje`][type];
}
function refresh() {
  state = JSON.parse(read(api.isla_state()));
  track();
  state.news.forEach(e => log.unshift(newsText(e)));
  log = log.slice(0, 6);
  $('news').textContent = log.join(' · ');
  draw(); hud(); panel(); list();
}
function hud() {
  const need = [200, 600][state.level - 1];
  $('hud').textContent = `Nivel ${state.level} · ${state.xp} exp${need ? ' / ' + need : ''} · Día ${1 + Math.floor(state.hour / 24)}, ${state.hour % 24}:00`;
}

const canvas = $('c'), ctx = canvas.getContext('2d');
const rect = (x, y, w, h, colour) => { ctx.fillStyle = colour; ctx.fillRect(x, y, w, h); };
function label(text, x, y, colour) { ctx.fillStyle = colour; ctx.font = 'bold 11px system-ui'; ctx.textAlign = 'center'; ctx.fillText(text, x, y); }

// Sprites are optional: every drawing has a plain-shapes fallback.
const art = {};
function loadArt() {
  return Promise.all(Object.entries(ART).map(([key, url]) => new Promise(done => {
    const image = new Image();
    image.onload = () => { art[key] = image; done(); };
    image.onerror = done;
    image.src = url;
  })));
}
const STEP = 700; // milliseconds between two game ticks
let moves = [], tickedAt = 0;
const FACING = { right: 0, up: 1, left: 2, down: 3 };
// Remembers where each character came from, to slide and animate the walk.
function track() {
  state.people.forEach((p, i) => {
    const m = moves[i] || { x: p.x, y: p.y, facing: 'down' };
    const dx = p.x - m.x, dy = p.y - m.y, near = Math.abs(dx) + Math.abs(dy) === 1;
    if (dx || dy) m.facing = dx > 0 ? 'right' : dx < 0 ? 'left' : dy < 0 ? 'up' : 'down';
    moves[i] = { x: p.x, y: p.y, fromX: near ? m.x : p.x, fromY: near ? m.y : p.y, facing: m.facing };
  });
}
function sprite(p, x, y, facing, walking) { // x, y: top-left of the 32x32 cell
  const image = art['person' + p.look];
  if (image) {
    const frame = walking ? Math.floor(performance.now() / 110) % 6 : 0;
    ctx.drawImage(image, (FACING[facing] * 6 + frame) * 16, walking ? 64 : 32, 16, 32, x, y - 32, 32, 64);
  } else {
    rect(x + 11, y + 17, 10, 11, GROUPS[p.group][1]); rect(x + 11, y + 28, 4, 3, '#333'); rect(x + 17, y + 28, 4, 3, '#333');
    rect(x + 8, y + 3, 16, 15, '#e9b991'); rect(x + 8, y + 1, 16, 6, '#4a3027'); rect(x + 12, y + 10, 2, 3, '#222'); rect(x + 18, y + 10, 2, 3, '#222');
  }
}
function person(x, y, p, facing = 'down', walking = false) {
  sprite(p, x, y, facing, walking);
  const top = art['person' + p.look] ? y - 14 : y - 1;
  ctx.lineWidth = 3; ctx.strokeStyle = '#fff'; ctx.font = 'bold 11px system-ui'; ctx.textAlign = 'center'; ctx.strokeText(p.name.slice(0, 10), x + 16, top);
  label(p.name.slice(0, 10), x + 16, top, '#17323f');
  rect(x + 13, y + 33, 6, 3, GROUPS[p.group][1]); // group colour under the feet
  if (p.worried) { rect(x + 26, y - 8, 9, 14, '#fff'); label('!', x + 30, y + 3, '#d9483f'); }
}
const spriteOf = (id, kind) => art[kind === 2 ? 'house' + id % 3 : ['tree', 'bench', null, 'shop', 'fountain', 'cafe', 'workshop'][kind]];
function building([id, kind, ox, oy]) {
  const it = ITEMS.find(i => i[3] === kind), x = (ox - cam.x) * T, y = (oy - cam.y) * T;
  const image = spriteOf(id, kind);
  if (image) { // standing on the bottom edge of its cells, centred
    const left = x + it[4] * T / 2 - image.width, top = y + it[5] * T - image.height * 2;
    // See-through while someone walks behind it.
    const behind = state.people.some(p => {
      if (p.inside >= 0 || p.away || p.y >= oy + it[5]) return false;
      const px = (p.x - cam.x) * T, py = (p.y - cam.y) * T;
      return px + 28 > left && px + 4 < left + image.width * 2 && py + T > top && py - 24 < top + image.height * 2;
    });
    ctx.globalAlpha = behind ? 0.45 : 1;
    ctx.drawImage(image, left, top, image.width * 2, image.height * 2);
    ctx.globalAlpha = 1;
    return;
  }
  if (kind === 0) { rect(x + 13, y + 18, 6, 12, '#7a4f2c'); rect(x + 4, y + 3, 24, 19, '#2f7d46'); }
  else if (kind === 1) { rect(x + 3, y + 13, 26, 7, '#a56b3f'); rect(x + 5, y + 20, 3, 9, '#5b3a22'); rect(x + 24, y + 20, 3, 9, '#5b3a22'); }
  else if (kind === 4) { rect(x + 4, y + 24, 56, 34, '#b9c3c9'); rect(x + 10, y + 30, 44, 22, '#5bc0de'); rect(x + 28, y + 10, 8, 32, '#dfe6ea'); }
  else {
    const w = it[4] * T, h = it[5] * T;
    rect(x + 4, y + 24, w - 8, h - 24, '#f3e3c3'); rect(x, y, w, 28, it[6]); rect(x + T + 6, y + h - 28, 20, 28, '#6b4128');
    label(it[0], x + w / 2, y + 18, '#fff');
  }
}
// Grass cells draw the edge of the dirt or water next to them, quarter by quarter.
function ground(tx, ty, px, py) {
  const at = (x, y) => x < 0 || y < 0 || x >= state.w || y >= state.h ? 0 : +state.tiles[y * state.w + x];
  const tile = at(tx, ty);
  if (!art.dirt22) {
    rect(px, py, T, T, ['#7cc45f', '#d8b47a', '#4aa3d8', '#f0dc9a'][tile]);
    if (tile === 0) rect(px + 7, py + 10, 3, 5, '#5fa847');
    return;
  }
  const full = { 1: 'dirt21', 2: 'water22' }[tile];
  if (full) return ctx.drawImage(art[full], px, py, T, T);
  if (tile === 3) return rect(px, py, T, T, '#e8c878');
  ctx.drawImage(art.dirt22, px, py, T, T);
  for (const [sx, sy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
    const v = at(tx, ty + sy), h = at(tx + sx, ty), d = at(tx + sx, ty + sy);
    for (const [other, name] of [[1, 'dirt'], [2, 'water']]) {
      const col = sx < 0 ? 0 : 1, row = sy < 0 ? 0 : 1;
      let piece = 0;
      if (v === other && h === other) piece = [[1, 3], [7, 5]][row][col];
      else if (v === other) piece = sy < 0 ? 2 : 6;
      else if (h === other) piece = sx < 0 ? 8 : 4;
      else if (d === other && v === 0 && h === 0) piece = [[11, 12], [10, 9]][row][col];
      if (piece) ctx.drawImage(art[name + piece], col * 8, row * 8, 8, 8, px + col * 16, py + row * 16, 16, 16);
    }
  }
}
function bubble(x, y, p) {
  rect(x, y, 26, 24, '#fff'); rect(x + 10, y + 24, 6, 4, '#fff'); rect(x, y + 22, 26, 2, GROUPS[p.group][1]);
  const image = art['person' + p.look];
  if (image) ctx.drawImage(image, 18 * 16, 32 + 8, 16, 16, x + 1, y - 2, 24, 24);
  else { rect(x + 6, y + 5, 14, 13, '#e9b991'); rect(x + 9, y + 11, 2, 3, '#222'); rect(x + 15, y + 11, 2, 3, '#222'); }
}
// One balloon over a building for each character inside it.
function balloons() {
  const out = [];
  state.objects.forEach(([id, kind, ox, oy]) => {
    const it = ITEMS.find(i => i[3] === kind);
    state.people.map((p, who) => ({ p, who })).filter(e => e.p.inside === id).forEach((e, i, all) => out.push({
      house: id, who: e.who, p: e.p, x: (ox - cam.x) * T + it[4] * T / 2 - all.length * 14 + i * 28,
      y: Math.max(0, (oy + it[5] - cam.y) * T - (spriteOf(id, kind) ? spriteOf(id, kind).height * 2 : it[5] * T) - 28) }));
  });
  return out;
}
function draw() {
  const house = state.objects.find(o => o[0] === inside);
  if (!house) inside = -1;
  if (house) {
    const room = art['room' + house[1]];
    if (room) {
      ctx.imageSmoothingEnabled = false;
      ctx.drawImage(room, 0, 0, 480, 320);
      state.people.filter(p => p.inside === inside).forEach((p, i) => person(130 + i * 90, 180, p));
      return;
    }
    rect(0, 0, 480, 320, '#e9d3a7'); rect(0, 0, 480, 64, '#c9e3da'); rect(208, 288, 64, 32, '#6b4128');
    rect(40, 80, 110, 50, ITEMS.find(i => i[3] === house[1])[6]); rect(320, 90, 110, 44, '#a56b3f');
    label(ITEMS.find(i => i[3] === house[1])[0] + ' por dentro', 240, 36, '#17323f');
    label('Toca la puerta para salir', 240, 276, '#17323f');
    state.people.filter(p => p.inside === inside).forEach((p, i) => person(130 + i * 90, 190, p));
    return;
  }
  cam.x = Math.max(0, Math.min(cam.x, state.w - VW)); cam.y = Math.max(0, Math.min(cam.y, state.h - VH));
  ctx.imageSmoothingEnabled = false;
  for (let j = 0; j < VH; j++) for (let i = 0; i < VW; i++) ground(cam.x + i, cam.y + j, i * T, j * T);
  const t = Math.min(1, (performance.now() - tickedAt) / STEP);
  state.objects.map(o => ({ y: o[3] + ITEMS.find(i => i[3] === o[1])[5], paint: () => building(o) }))
    .concat(state.people.map((p, i) => ({ p, m: moves[i] })).filter(e => e.p.inside < 0 && !e.p.away).map(({ p, m }) => {
      const x = m.fromX + (p.x - m.fromX) * t, y = m.fromY + (p.y - m.fromY) * t;
      return { y: y + 1.01, paint: () => person((x - cam.x) * T, (y - cam.y) * T, p, m.facing, t < 1 && (m.fromX !== p.x || m.fromY !== p.y)) };
    }))
    .sort((a, b) => a.y - b.y).forEach(thing => thing.paint());
  balloons().forEach(b => bubble(b.x, b.y, b.p));
}

function button(parent, text, action, on, off) {
  const b = document.createElement('button');
  b.textContent = text; b.disabled = !!off; if (on) b.className = 'on';
  b.onclick = () => { action(); save(); refresh(); };
  parent.append(b);
}
function goTo(i) {
  const p = state.people[i];
  selected = i; mode = 'mirar'; listOpen = false;
  if (p.away) { inside = -1; say(`${p.name} está de viaje.`); }
  else if (p.inside >= 0) inside = p.inside;
  else { inside = -1; cam = { x: p.x - 7, y: p.y - 5 }; }
}
let listOpen = false, listShown = '';
function list() {
  const where = p => p.away ? '✈️ de viaje' : p.inside >= 0 ? '🏠 adentro' : '🌿 afuera';
  const key = JSON.stringify([listOpen, state.people.map(p => [p.name, where(p)])]);
  if (key === listShown) return;
  listShown = key;
  $('list').textContent = ''; $('list').hidden = !listOpen;
  state.people.forEach((p, i) => button($('list'), `${p.name} · ${where(p)}`, () => goTo(i)));
  $('who').textContent = `👥 ${state.people.length} ${listOpen ? '▾' : '▴'}`;
}
$('who').onclick = () => { listOpen = !listOpen; list(); };
let shown = '';
// Rebuilt only when what it shows changes, so taps are not lost.
function panel() {
  const p = state.people[selected];
  const key = JSON.stringify([mode, item, selected, state.level, p && [p.worried, p.away, p.hunger >> 3, p.happiness >> 3], state.pairs, state.recipes, state.people.map(x => [x.name, x.away > 0])]);
  if (key === shown) return;
  shown = key;
  for (const id of ['modes', 'items', 'info', 'choices']) $(id).textContent = '';
  [['mirar', '👆 Mirar'], ['construir', '🔨 Construir'], ['borrar', '🧽 Borrar']].forEach(([k, t]) =>
    button($('modes'), t, () => { mode = k; inside = -1; }, mode === k));
  button($('modes'), '↩ Deshacer', () => say(ERRORS[api.isla_undo()] || 'Deshecho.'));
  if (mode === 'construir') ITEMS.forEach((it, i) =>
    button($('items'), (it[1] > state.level ? '🔒 ' : '') + it[0], () => { item = i; }, item === i, it[1] > state.level));
  if (p) {
    const bonds = state.pairs.filter(x => x.a === selected || x.b === selected)
      .map(x => `${state.people[x.a === selected ? x.b : x.a].name}: ${BONDS[x.bond]}${x.fight ? ' (peleados)' : ''}`);
    $('info').textContent = `${p.name} · ${GROUPS[p.group][0]} · hambre ${p.hunger} · ánimo ${p.happiness}. ${bonds.join(' · ')}`;
    if (p.away) $('info').textContent = `${p.name} está de viaje y volverá en unas horas.`;
    if (!p.away) button($('choices'), '✈️ Enviar de viaje', () => say(api.isla_travel(selected) ? `${p.name} se fue de viaje.` : 'Ya viajó hoy.'));
    if (p.worried && !p.away) button($('choices'), 'Escuchar su preocupación', () => api.isla_worry(selected));
    if (!p.away) FOODS.concat(state.recipes).forEach((food, i) => button($('choices'), food, () => say(api.isla_feed(selected, i) ? `${p.name} comió ${food.toLowerCase()}.` : 'Ya comió suficiente hoy.')));
  }
  state.pairs.forEach(x => {
    const a = state.people[x.a].name, b = state.people[x.b].name;
    if (x.fight) button($('choices'), `🤝 Amistar a ${a} y ${b}`, () => api.isla_reconcile(x.a, x.b));
    if (x.confess >= 0) {
      const from = x.confess, to = from === x.a ? x.b : x.a;
      button($('choices'), `💌 Animar a ${state.people[from].name}`, () => api.isla_confession(from, to, 1));
      button($('choices'), `Que ${state.people[from].name} espere`, () => api.isla_confession(from, to, 0));
    }
    if (x.breakup) {
      button($('choices'), `Ayudar a ${a} y ${b}`, () => api.isla_breakup(x.a, x.b, 1));
      button($('choices'), `Dejar que terminen`, () => api.isla_breakup(x.a, x.b, 0));
    }
  });
}

function tap(tx, ty, px, py) {
  if (inside >= 0) { if (ty >= 8 && tx >= 6 && tx <= 8) inside = -1; return refresh(); }
  const x = tx + cam.x, y = ty + cam.y, it = ITEMS[item];
  const hit = mode === 'mirar' && balloons().find(b => px >= b.x && px < b.x + 26 && py >= b.y && py < b.y + 28);
  if (hit) { selected = hit.who; inside = hit.house; return refresh(); }
  if (mode === 'construir') say(ERRORS[it[2] === null ? api.isla_place(x, y, it[3]) : api.isla_paint(x, y, it[2])]);
  else if (mode === 'borrar') say(ERRORS[api.isla_erase(x, y)]);
  else {
    const who = state.people.findIndex(p => p.inside < 0 && !p.away && p.x === x && (p.y === y || p.y === y + 1));
    const house = state.objects.find(o => { const i = ITEMS.find(k => k[3] === o[1]); return i[6] && x >= o[2] && x < o[2] + i[4] && y >= o[3] - 1 && y < o[3] + i[5]; });
    selected = who;
    if (who < 0 && house) inside = house[0];
  }
  save(); refresh();
}
const point = e => { const r = canvas.getBoundingClientRect(); return { x: (e.clientX - r.left) * 480 / r.width, y: (e.clientY - r.top) * 320 / r.height }; };
canvas.onpointerdown = e => { canvas.setPointerCapture(e.pointerId); drag = { ...point(e), cx: cam.x, cy: cam.y, moved: false }; };
canvas.onpointermove = e => {
  if (!drag || mode !== 'mirar' || inside >= 0) return;
  const p = point(e);
  if (Math.hypot(p.x - drag.x, p.y - drag.y) > 14) drag.moved = true;
  if (drag.moved) { cam.x = drag.cx - Math.round((p.x - drag.x) / T); cam.y = drag.cy - Math.round((p.y - drag.y) / T); draw(); }
};
canvas.onpointerup = e => { if (drag && !drag.moved) { const p = point(e); tap(Math.floor(p.x / T), Math.floor(p.y / T), p.x, p.y); } drag = null; };
canvas.onpointercancel = () => { drag = null; };

FOODS.forEach((food, i) => { for (const id of ['first', 'second']) $(id).add(new Option(food, i)); });
$('second').value = 1;
$('invent').onclick = () => {
  write($('dish').value.trim());
  const made = api.isla_invent(+$('first').value, +$('second').value);
  say(made < 0 ? 'Ponle un nombre corto y usa dos comidas distintas (máximo 8 platos).' : 'Plato creado.');
  if (made >= 0) $('dish').value = '';
  save(); refresh();
};
function readCard(i) {
  const v = k => +$(k + i).value;
  write($('name' + i).value.trim() || `Vecino ${i + 1}`);
  return [v('energy'), v('talk'), v('expression'), v('decision'), v('gender'),
    $('f' + i).checked | ($('m' + i).checked << 1) | ($('n' + i).checked << 2), v('look')];
}
function exportCode() {
  api.isla_draft_clear();
  for (let i = 0; i < 3; i++) api.isla_draft_add(...readCard(i));
  $('code').value = read(api.isla_encode()); $('code').select();
  say('Código listo: cópialo del recuadro.');
}
function importCode() {
  write($('code').value.trim());
  const text = read(api.isla_decode());
  if (!text) return say('El código no es válido. Revisa que esté completo.');
  JSON.parse(text).slice(0, 3).forEach(({ name, values }, i) => {
    $('name' + i).value = name;
    ['energy', 'talk', 'expression', 'decision', 'gender'].forEach((k, j) => { $(k + i).value = values[j]; });
    ['f', 'm', 'n'].forEach((k, j) => { $(k + i).checked = !!(values[5] & (1 << j)); });
    $('look' + i).value = values[6]; face(i);
  });
  say('Personajes cargados.');
}
function face(i) {
  const c = $('face' + i).getContext('2d'), image = art['person' + $('look' + i).value];
  c.clearRect(0, 0, 16, 32);
  if (image) c.drawImage(image, 18 * 16, 32, 16, 32, 0, 0, 16, 32);
  else { c.fillStyle = '#fff'; c.fillText(+$('look' + i).value + 1, 2, 20); }
}
function creator() {
  $('create').hidden = false;
  const sliders = [['energy', 'Movimiento'], ['talk', 'Habla'], ['expression', 'Expresión'], ['decision', 'Decisión']];
  for (let i = 0; i < 3; i++) {
    const box = document.createElement('fieldset');
    box.innerHTML = `<legend>Personaje ${i + 1}</legend><input id="name${i}" maxlength="12" placeholder="Nombre">` +
      `<div class="row"><button id="prev${i}" aria-label="Apariencia anterior">‹</button><canvas class="face" id="face${i}" width="16" height="32"></canvas><button id="next${i}" aria-label="Apariencia siguiente">›</button><input type="hidden" id="look${i}" value="${i * 4}"></div>` +
      sliders.map(([k, t]) => `<label>${t}<input type="range" id="${k}${i}" min="1" max="8" value="${2 + (i * 3 + k.length) % 6}"></label>`).join('') +
      `<label>Género<select id="gender${i}"><option value="0">Femenino</option><option value="1">Masculino</option><option value="2">No binario</option></select></label>` +
      `<div>Romance con: <label><input type="checkbox" id="f${i}">mujeres</label> <label><input type="checkbox" id="m${i}">hombres</label> <label><input type="checkbox" id="n${i}">no binarios</label></div>`;
    $('cards').append(box);
    for (const [id, step] of [['prev', 19], ['next', 1]]) $(id + i).onclick = () => { $('look' + i).value = (+$('look' + i).value + step) % 20; face(i); };
    face(i);
  }
  $('export').onclick = exportCode; $('import').onclick = importCode;
  $('start').onclick = () => {
    api.isla_new(Date.now() >>> 0);
    for (let i = 0; i < 3; i++) api.isla_add(...readCard(i));
    play(); save();
  };
}
function play() {
  $('create').hidden = true; $('game').hidden = false;
  refresh();
  let ticks = 0;
  setInterval(() => { api.isla_tick(); tickedAt = performance.now(); refresh(); if (++ticks % 10 === 0) save(); }, STEP);
  const frame = () => { if (!document.hidden) draw(); requestAnimationFrame(frame); };
  requestAnimationFrame(frame);
}
$('reset').onclick = () => {
  if ($('reset').dataset.sure) { try { localStorage.removeItem(KEY); } catch (e) {} location.reload(); }
  $('reset').dataset.sure = 1; $('reset').textContent = 'Toca otra vez para borrar la isla';
};

async function boot() {
  const binary = Uint8Array.from(atob(WASM_BASE64), ch => ch.charCodeAt(0));
  // The C++ runtime may ask for WASI functions; the game needs none of them.
  const module = await WebAssembly.compile(binary);
  const imports = {};
  for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0;
  await loadArt();
  api = (await WebAssembly.instantiate(module, imports)).exports;
  if (api._initialize) api._initialize();
  api.isla_new(1);
  let stored = null;
  try { stored = JSON.parse(localStorage.getItem(KEY)); } catch (e) {}
  if (stored) {
    write(stored.data);
    if (api.isla_load()) {
      const hours = Math.floor((Date.now() - stored.at) / 3600000);
      if (hours > 0) { api.isla_catch_up(hours); say('Mientras no estabas pasaron cosas. Mira las noticias.'); }
      return play();
    }
    say('No se pudo leer la partida guardada.');
  }
  creator();
}
boot().catch(error => say('No se pudo iniciar el juego: ' + error.message));
