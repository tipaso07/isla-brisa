// Screen and controls only: every game rule lives in core/ (C++).
const KEY = 'isla-brisa-v2', T = 32, WIDTH = 960, HEIGHT = 640;
let zoom = 1.5, playing = false;
// Reserve one tile of ocean around the largest view. Even tile sizes keep
// half-tile shoreline segments aligned with whole pixels.
function overview(map) {
  const pixels = Math.min(T, WIDTH / (map.w + 2), HEIGHT / (map.h + 2));
  return 2 * Math.floor(pixels / 2) / T;
}
const zoomStops = () => [overview(state), 1.5, 2, 3];
const viewW = () => WIDTH / (T * zoom), viewH = () => HEIGHT / (T * zoom);
const GROUPS = [['Tranqui', '#3f9d5a'], ['Chispa', '#e8b51e'], ['Líder', '#d9483f'], ['Soñador', '#3b72c4']];
const BONDS = ['desconocidos', 'enemigos', 'conocidos', 'amigos', 'mejores amigos', 'pareja'];
const ITEMS = [ // [name, level, tile, kind, width, height, colour]
  ['Pasto', 1, 0], ['Camino', 1, 1], ['Agua', 1, 2], ['Arena', 2, 3],
  ['Árbol', 1, null, 0, 2, 3], ['Banca', 1, null, 1, 2, 2], ['Casa', 1, null, 2, 5, 5, '#d9644a'],
  ['Tienda', 1, null, 3, 5, 5, '#4a8fd9'], ['Fuente', 2, null, 4, 2, 3], ['Café', 3, null, 5, 6, 9, '#9b6a45'],
  ['Taller', 3, null, 6, 4, 4, '#7a67b8'],
  // On the map but not in the editor: the town fountain, and plans the shop cannot sell yet.
  ['Plaza', 99, null, 7, 2, 3], ['Flores', 99, null, 8, 1, 1], ['Farol', 99, null, 9, 1, 2],
  ['Cesta', 99, null, 10, 2, 1], ['Buzón', 99, null, 11, 1, 1], ['Glorieta', 99, null, 12, 3, 3]];
// A kind this screen does not know yet must never stop the drawing.
const itemOf = kind => ITEMS.find(i => i[3] === kind) || ['?', 99, null, kind, 1, 1];
const CATEGORIES = [['Terreno', it => it[2] !== null], ['Jardín', it => [0, 1, 4].includes(it[3])],
  ['Edificios', it => [2, 3, 5, 6].includes(it[3])]];
const ERRORS = ['', 'Se desbloquea en un nivel mayor.', 'Se sale de la isla.', '', 'Ese espacio está ocupado.',
  'No se puede construir sobre agua.', 'Alguna puerta o personaje quedaría aislado.', 'Nada que deshacer.'];
const FOODS = ['Arroz', 'Sopa', 'Pan', 'Fruta', 'Pizza', 'Ensalada', 'Helado', 'Pescado', 'Pollo', 'Pasta', 'Queso', 'Torta'];
const $ = id => document.getElementById(id);
let api, state, mode = 'mirar', item = 1, cam = { x: 0, y: 0.8 }, inside = -1, selected = -1, log = [], drag = null;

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
  try {
    localStorage.setItem(KEY, JSON.stringify({
      at: Date.now(), data: read(api.isla_save()),
      camera: { zoom, x: cam.x, y: cam.y }, news: log
    }));
    return true;
  } catch (e) { return false; }
}

// Optional web data, independent of the v6 simulation. Restore only on load.
function restoreView(stored) {
  const c = stored.camera;
  if (c && zoomStops().includes(c.zoom) && Number.isFinite(c.x) && Number.isFinite(c.y)) {
    zoom = c.zoom;
    cam = { x: c.x, y: c.y };
  }
  log = Array.isArray(stored.news) ? stored.news.filter(s => typeof s === 'string').slice(0, 6) : [];
}

function newsText([type, a, b]) {
  const n = i => state.people[i] ? state.people[i].name : '';
  return [`${n(a)} y ${n(b)} se conocieron`, `${n(a)} y ${n(b)} ya son mejores amigos`, `${n(a)} y ${n(b)} pelearon`,
    `${n(a)} y ${n(b)} se amistaron`, `${n(a)} quiere declararse a ${n(b)}`, `${n(b)} no correspondió a ${n(a)}`,
    `${n(a)} y ${n(b)} son pareja`, `${n(a)} y ${n(b)} están en crisis`, `${n(a)} y ${n(b)} terminaron`,
    `${n(a)} tiene una preocupación`, `${n(a)} se fue de viaje`, `${n(a)} volvió de su viaje`][type];
}
// Read the core only on start, a tick or a gameplay action. It also drains news.
function refresh(advanced = false, stored = null) {
  const wasOverview = state && zoom === overview(state);
  state = JSON.parse(read(api.isla_state()));
  if (stored) restoreView(stored);
  else if (wasOverview) zoom = overview(state);
  track(advanced);
  state.news.forEach(e => log.unshift(newsText(e)));
  log = log.slice(0, 6);
  $('news').textContent = log.join(' · ');
  hud(); renderView();
}

// Opening a panel never starts a movement, consumes news or writes to storage.
function renderView() {
  draw(); panel(); list();
}
function hud() {
  const need = [200, 600][state.level - 1];
  $('hud').textContent = `Nivel ${state.level} · ${state.xp} exp${need ? ' / ' + need : ''} · Día ${1 + Math.floor(state.hour / 24)}, ${state.hour % 24}:00`;
}

const canvas = $('c');
let ctx = canvas.getContext('2d'); // swapped for a moment to draw thumbnails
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
function track(advanced) {
  state.people.forEach((p, i) => {
    const m = moves[i] || { x: p.x, y: p.y, facing: 'down' };
    const outdoors = p.inside < 0 && !p.away;
    if (!advanced && moves[i] && m.x === p.x && m.y === p.y && m.outdoors === outdoors) return;
    const dx = p.x - m.x, dy = p.y - m.y, near = Math.abs(dx) + Math.abs(dy) === 1;
    const walking = advanced && near && m.outdoors && outdoors;
    if (walking) m.facing = dx > 0 ? 'right' : dx < 0 ? 'left' : dy < 0 ? 'up' : 'down';
    moves[i] = { x: p.x, y: p.y, fromX: walking ? m.x : p.x, fromY: walking ? m.y : p.y, outdoors, facing: m.facing };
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

}
const spriteOf = (id, kind) => art[kind === 2 ? 'house' + id % 3 : ['tree', 'bench', null, 'shop', 'fountain', 'cafe', 'workshop', 'fountain'][kind]];
function building([id, kind, ox, oy]) {
  const it = itemOf(kind), x = (ox - cam.x) * T, y = (oy - cam.y) * T;
  const image = spriteOf(id, kind);
  if (image) { // standing on the bottom edge of its cells, centred
    const left = x + it[4] * T / 2 - image.width, top = y + it[5] * T - image.height * 2;
    ctx.drawImage(image, left, top, image.width * 2, image.height * 2);
    return;
  }
  if (kind === 0) { rect(x + 13, y + 18, 6, 12, '#7a4f2c'); rect(x + 4, y + 3, 24, 19, '#2f7d46'); }
  else if (kind === 1) { rect(x + 3, y + 13, 26, 7, '#a56b3f'); rect(x + 5, y + 20, 3, 9, '#5b3a22'); rect(x + 24, y + 20, 3, 9, '#5b3a22'); }
  else if (kind === 4 || kind === 7) { rect(x + 4, y + 24, 56, 34, '#b9c3c9'); rect(x + 10, y + 30, 44, 22, '#5bc0de'); rect(x + 28, y + 10, 8, 32, '#dfe6ea'); }
  else if (!it[6]) rect(x + 6, y + 6, it[4] * T - 12, it[5] * T - 12, '#d98fb0');
  else {
    const w = it[4] * T, h = it[5] * T;
    rect(x + 4, y + 24, w - 8, h - 24, '#f3e3c3'); rect(x, y, w, 28, it[6]); rect(x + T + 6, y + h - 28, 20, 28, '#6b4128');
    label(it[0], x + w / 2, y + 18, '#fff');
  }
}
// Grass cells draw the edge of the dirt or water next to them, quarter by quarter.
// The sea is visual only. It never occupies a buildable or routable map cell.
function ocean(tx, ty, x, y) {
  const dx = Math.max(-tx, tx - state.w + 1, 0);
  const dy = Math.max(-ty, ty - state.h + 1, 0);
  const depth = Math.max(dx, dy), seed = Math.abs((tx + 71) * 97 + (ty + 51) * 61);
  const phase = (Math.floor(performance.now() / 250) + seed) % 8;
  const wave = Math.min(phase, 8 - phase) * 2;
  rect(x, y, T, T, depth === 1 ? '#6acdc5' : depth === 2 ? '#43bbcd' : depth === 3 ? '#389fc5' : '#308cbb');
  if (depth === 1) {
    const sx = tx < 0 ? -1 : tx >= state.w ? 1 : 0;
    const sy = ty < 0 ? -1 : ty >= state.h ? 1 : 0;
    // Sand and surf are on the ocean side, never on an existing path or door.
    if (!dx || !dy) {
      const strip = (offset, length, start, thickness, colour) => {
        if (sy) rect(x + offset, y + (sy < 0 ? T - start - thickness : start), length, thickness, colour);
        else rect(x + (sx < 0 ? T - start - thickness : start), y + offset, thickness, length, colour);
      };
      for (let i = 0; i < T; i += 4) {
        const w = 5 + ((seed + i / 4) % 5 > 2 ? 2 : 0);
        strip(i, 4, 0, w, '#f7d990');
        strip(i, 4, w, 2, '#ffeeb2');
        strip(i, 4, w + wave / 2 + 2, 2, '#ddfff5');
      }
    } else {
      for (let i = 0; i < 8; i += 2) for (let j = 0; j < 8; j += 2) {
        const d = i * i + j * j;
        if (d <= 49) rect(x + (sx < 0 ? T-i-2 : i), y + (sy < 0 ? T-j-2 : j), 2, 2, d < 25 ? '#f7d990' : '#ddfff5');
      }
    }
  }
  if (seed % 4 === 0) {
    const left = x + 6 + wave, y0 = y + 13 + seed % 11;
    rect(left,y0,8,2,'#b5ecea'); rect(left+8,y0-2,5,2,'#daf9f5');
  } else if (seed % 5 === 0) rect(x+14, y+8+wave, 6, 2, '#84d9df');
}

function ripple(tx, ty, x, y) {
  const seed = (tx * 97 + ty * 61) % 31, phase = (Math.floor(performance.now() / 250) + seed) % 8;
  const wave = Math.min(phase, 8 - phase) * 2;
  rect(x + 4 + wave, y + 8 + seed % 14, 8, 2, '#b5ecea');
}
// Outside the map counts as sand: the beach.
const islandTile = (x, y) => x < 0 || y < 0 || x >= state.w || y >= state.h ? 3 : +state.tiles[y * state.w + x];
// Which edge pieces a cell draws against each neighbour: grass against sand, path and water;
// path and sand only against water. Water itself is always a plain square.
const EDGES = [[[3, 'sand'], [1, 'dirt'], [2, 'water']], [[2, 'pathwater']], [], [[2, 'sandwater']]];
function ground(tx, ty, px, py, at = islandTile) {
  if (at === islandTile && (tx < 0 || ty < 0 || tx >= state.w || ty >= state.h)) return ocean(tx, ty, px, py);
  const tile = at(tx, ty);
  if (!art.dirt22) {
    rect(px, py, T, T, ['#7cc45f', '#d8b47a', '#4aa3d8', '#f0dc9a'][tile]);
    if (tile === 0) rect(px + 7, py + 10, 3, 5, '#5fa847');
    if (tile === 2) ripple(tx, ty, px, py);
    return;
  }
  ctx.drawImage(art[['dirt22', 'dirt21', 'water22', 'sand21'][tile]], px, py, T, T);
  if (tile === 2) ripple(tx, ty, px, py);
  for (const [sx, sy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
    const v = at(tx, ty + sy), h = at(tx + sx, ty), d = at(tx + sx, ty + sy);
    for (const [other, name] of EDGES[tile]) {
      const col = sx < 0 ? 0 : 1, row = sy < 0 ? 0 : 1;
      let piece = 0;
      if (v === other && h === other) piece = [[1, 3], [7, 5]][row][col];
      else if (v === other) piece = sy < 0 ? 2 : 6;
      else if (h === other) piece = sx < 0 ? 8 : 4;
      else if (d === other && (tile !== 0 || (v === 0 && h === 0)))
        piece = (other === 2 ? [[12, 13], [11, 10]] : [[11, 12], [10, 9]])[row][col];
      if (piece) ctx.drawImage(art[name + piece], col * 8, row * 8, 8, 8, px + col * 16, py + row * 16, 16, 16);
    }
  }
}
function portrait(c, p, x, y, size) {
  const sheet = art['person' + p.look];
  if (sheet) {
    c.drawImage(sheet, 18 * 16, 40, 16, 16, x, y, size, size);
    return;
  }
  const pixel = (a,b,w,h,colour) => {
    c.fillStyle=colour; c.fillRect(x+a*size/16, y+b*size/16, w*size/16, h*size/16);
  };
  pixel(2,3,12,10,'#683f31');pixel(3,5,10,8,'#edb480');
  pixel(4,13,8,2,GROUPS[p.group][1]);pixel(2,2,11,4,GROUPS[p.group][1]);
  pixel(5,8,1,2,'#26363b');pixel(10,8,1,2,'#26363b');
  pixel(7,11,2,1,'#a55346');
}
function bubble(x, y, p) {
  portrait(ctx,p, x+1, y, 24);
}
// One balloon over a building for each character inside it.
function balloons() {
  const out = [];
  state.objects.forEach(([id, kind, ox, oy]) => {
    const it = itemOf(kind);
    state.people.map((p, who) => ({ p, who })).filter(e => e.p.inside === id).forEach((e, i, all) => out.push({
      house: id, who: e.who, p: e.p, x: (ox - cam.x) * T + it[4] * T / 2 - all.length * 14 + i * 28,
      y: Math.max(Math.max(0, -cam.y * T), (oy + it[5] - cam.y) * T - (spriteOf(id, kind) ? spriteOf(id, kind).height * 2 : it[5] * T) - 28) }));
  });
  return out;
}
// Keeps the camera on the island (centred if the view is larger) and on whole pixels.
function clampCam() {
  const fit = (v, size, view) => size <= view ? (size - view) / 2 : Math.max(0, Math.min(v, size - view));
  const snap = v => Math.round(v * T * zoom) / (T * zoom);
  cam = { x: snap(fit(cam.x, state.w, viewW())), y: snap(fit(cam.y, state.h, viewH())) };
}
function setZoom(step, focus = {x: WIDTH / 2, y: HEIGHT / 2}) {
  if (inside >= 0) return;
  const stops = zoomStops();
  const next = stops[Math.max(0, Math.min(stops.length - 1, stops.indexOf(zoom) + step))];
  if (next === zoom) return;
  const shift = (1 / zoom - 1 / next) / T;
  cam = {x: cam.x + focus.x * shift, y: cam.y + focus.y * shift};
  zoom = next;
  draw();
}

// What people do indoors is only for show; friendships change in the core.
const SPOTS = { // [x, y, what someone doing that is thinking]
  2: [[196, 150, 'Qué cómodo…'], [396, 134, 'Una siestita'], [112, 102, '¿Me veo bien?'], [344, 100, 'Qué buen libro'], [44, 214, 'Toca ordenar'], [410, 222, '¡A jugar!']],
  3: [[50, 108, 'Haré las compras'], [160, 100, '¿Qué llevo hoy?'], [224, 100, 'Huele a pan'], [324, 100, 'Quiero queso'], [60, 228, '¿Cuánto será?'], [396, 230, 'Fruta fresca']],
  5: [[50, 214, 'Un cafecito'], [380, 214, 'Ese pastel…'], [128, 92, '¿O un té?'], [350, 118, 'Qué buen aroma'], [220, 190, 'Aquí se está bien']],
  6: [[50, 126, 'Manos a la obra'], [132, 100, 'Mediré dos veces'], [320, 100, 'Quiero viajar'], [392, 220, '¿Y mi llave?'], [230, 180, '¡Tengo una idea!']],
};
const indoor = new Map();
let drawnAt = 0;
function liveIndoors(kind, people) {
  const now = performance.now(), dt = Math.min(0.05, (now - drawnAt) / 1000);
  drawnAt = now;
  const night = state.hour % 24 >= 22 || state.hour % 24 < 7;
  for (const { p, i } of people) {
    let a = indoor.get(i);
    if (!a || a.room !== inside) {
      a = { room: inside, x: 224, y: 250, spot: -1, until: 0, facing: 'up' };
      indoor.set(i, a);
    }
    const taken = new Set(people.filter(o => o.i !== i).map(o => indoor.get(o.i)?.spot));
    if (a.spot < 0 || (!a.moving && now > a.until)) {
      const free = SPOTS[kind].map((_, k) => k).filter(k => !taken.has(k) && k !== a.spot);
      a.spot = night && kind === 2 && !taken.has(1) ? 1 : free[Math.floor(Math.random() * free.length)];
      a.until = 0;
    }
    const [tx, ty] = SPOTS[kind][a.spot], far = Math.hypot(tx - a.x, ty - a.y);
    a.moving = far > 1;
    if (a.moving) {
      const step = Math.min(far, 70 * dt), dx = tx - a.x, dy = ty - a.y;
      a.x += dx / far * step; a.y += dy / far * step;
      a.facing = Math.abs(dx) > Math.abs(dy) ? (dx > 0 ? 'right' : 'left') : (dy > 0 ? 'down' : 'up');
    } else if (!a.until) {
      a.until = now + 2500 + Math.random() * 4000;
      a.facing = 'down';
    }
  }
}
// Two people standing close talk, argue or flirt, depending on their bond.
// Returns null when nobody is near, and '' while it is the other one's turn.
function talk(i, people) {
  const a = indoor.get(i);
  for (const other of people) {
    const b = indoor.get(other.i);
    if (other.i === i || a.moving || b.moving || Math.hypot(a.x - b.x, a.y - b.y) > 100) continue;
    const pair = state.pairs.find(x => (x.a === i && x.b === other.i) || (x.b === i && x.a === other.i));
    a.facing = Math.abs(b.x - a.x) > 30 ? (b.x > a.x ? 'right' : 'left') : 'down';
    if (pair?.fight) return 'Hmph…';
    if (pair?.bond === 5) return 'Me alegra verte';
    return (Math.floor(performance.now() / 2500) + (i > other.i)) % 2 ? `Oye, ${state.people[other.i].name}…` : '';
  }
  return null;
}
function indoorThought(p, i, kind, people) {
  const a = indoor.get(i);
  if (a.moving) return '';
  if (night() && kind === 2) return 'Zzz…';
  if (p.worried) return 'Algo me preocupa…';
  if (p.hunger >= 60) return 'Tengo hambre';
  return talk(i, people) ?? SPOTS[kind][a.spot][2];
}
// Text over a head, outlined and with no box behind it; long lines wrap.
function speech(text, x, y) {
  const lines = [''];
  for (const word of text.split(' ')) {
    const last = lines[lines.length - 1];
    if (last && (last + ' ' + word).length > 15) lines.push(word);
    else lines[lines.length - 1] = last ? last + ' ' + word : word;
  }
  ctx.font = 'bold 13px system-ui'; ctx.textAlign = 'center'; ctx.lineWidth = 4;
  lines.forEach((line, n) => {
    const ly = y - (lines.length - 1 - n) * 14;
    ctx.strokeStyle = '#17323f'; ctx.strokeText(line, x, ly);
    ctx.fillStyle = '#ffe9a8'; ctx.fillText(line, x, ly);
  });
}
const night = () => state.hour % 24 >= 22 || state.hour % 24 < 7;
function drawRoom(house) {
  const kind = house[1], it = ITEMS.find(i => i[3] === kind), room = art['room' + kind];
  ctx.setTransform(2, 0, 0, 2, 0, 0);
  if (room) ctx.drawImage(room, 0, 0, 480, 320);
  else {
    rect(0, 0, 480, 320, '#e9d3a7'); rect(0, 0, 480, 64, '#c9e3da'); rect(208, 288, 64, 32, '#6b4128');
    label(it[0] + ' por dentro', 240, 36, '#17323f');
  }
  const people = state.people.map((p, i) => ({ p, i })).filter(e => e.p.inside === inside);
  liveIndoors(kind, people);
  people.sort((a, b) => indoor.get(a.i).y - indoor.get(b.i).y).forEach(({ p, i }) => {
    const a = indoor.get(i), x = Math.round(a.x), y = Math.round(a.y);
    a.line = indoorThought(p, i, kind, people);
    paintPerson(i, x, y, a.facing, a.moving);
  });
  // Drawn after everyone, so nobody stands on top of the words.
  people.forEach(({ i }) => { const a = indoor.get(i); if (a.line) speech(a.line, Math.round(a.x) + 16, Math.round(a.y) - 28); });
}
// Use the frame that was actually painted, including z-order. Coordinates are
// already in camera space; point() and the room/map scale are applied once.
const visiblePeople = [];
function paintPerson(i, x, y, facing, walking) {
  const p = state.people[i];
  person(x, y, p, facing, walking);
  visiblePeople.push({ i, x, top: y - (art['person' + p.look] ? T : 0), bottom: y + T });
}
function personAt(x, y) {
  for (let n = visiblePeople.length - 1; n >= 0; --n) {
    const b = visiblePeople[n];
    if (x >= b.x && x < b.x + T && y >= b.top && y < b.bottom) return b.i;
  }
  return -1;
}

function draw() {
  visiblePeople.length = 0;
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.imageSmoothingEnabled = false;
  rect(0, 0, WIDTH, HEIGHT, '#17323f');
  const house = state.objects.find(o => o[0] === inside);
  if (!house && inside >= 0) leaveRoom();
  if (house) return drawRoom(house);
  clampCam();
  ctx.setTransform(zoom, 0, 0, zoom, 0, 0);
  for (let ty = Math.floor(cam.y); ty < cam.y + viewH(); ty++)
    for (let tx = Math.floor(cam.x); tx < cam.x + viewW(); tx++)
      ground(tx, ty, (tx - cam.x) * T, (ty - cam.y) * T);
  const t = Math.max(0, Math.min(1, (performance.now() - tickedAt) / STEP));
  state.objects.map(o => ({ y: o[3] + itemOf(o[1])[5], paint: () => building(o) }))
    .concat(state.people.map((p, i) => ({ p, i, m: moves[i] })).filter(e => e.p.inside < 0 && !e.p.away).map(({ p, i, m }) => {
      const x = m.fromX + (p.x - m.fromX) * t, y = m.fromY + (p.y - m.fromY) * t;
      return { y: y + 1.01, paint: () => paintPerson(i, (x - cam.x) * T, (y - cam.y) * T, m.facing, t < 1 && (m.fromX !== p.x || m.fromY !== p.y)) };
    }))
    .sort((a, b) => a.y - b.y).forEach(thing => thing.paint());
  balloons().forEach(b => bubble(b.x, b.y, b.p));
}

function button(parent, text, action, on, off, viewOnly = false) {
  const b = document.createElement('button');
  b.textContent = text; b.disabled = !!off; if (on) b.className = 'on';
  b.onclick = () => {
    action();
    if (viewOnly) return renderView();
    refresh(); save();
  };
  parent.append(b);
}
function leaveRoom() {
  inside = selected = -1;
  foodOpen = false;
}

function goTo(i) {
  const p = state.people[i];
  selected = i; mode = 'mirar';
  if (p.away) { inside = -1; say(`${p.name} está de viaje.`); }
  else if (p.inside >= 0) inside = p.inside;
  else { inside = -1; cam = { x: p.x - viewW() / 2, y: p.y - viewH() / 2 }; }
}
// The corner has one place: the three buttons, or the tray that replaces them.
let toolsOpen = false, tray = null, category = null, listShown = '';
function show(open, what = null, group = null) {
  toolsOpen = open; tray = what; category = group;
  if (what !== 'edit') mode = 'mirar';
  $('tools').hidden = !open || !!what;
  $('menu').setAttribute('aria-label', open ? 'Volver' : 'Menú de la isla');
  $('menu').setAttribute('aria-expanded', String(open));
  list();
}
// One step back: materials, categories, the three buttons, closed.
function back() {
  if (category !== null) show(true, 'edit');
  else if (tray) show(true);
  else show(false);
}
function canvasOf(size) {
  const c = document.createElement('canvas');
  c.width = c.height = size;
  c.className = 'portrait';
  const pen = c.getContext('2d');
  pen.imageSmoothingEnabled = false;
  return [c, pen];
}
function drawFace(parent, p) {
  parent.textContent = '';
  const [face, pen] = canvasOf(32);
  portrait(pen,p,0,0,32);
  parent.append(face);
}
// A small picture of a material, with plain shapes when there is no sprite.
function thumbnail(it) {
  const [c, pen] = canvasOf(32);
  const fill = (x, y, w, h, colour) => { pen.fillStyle = colour; pen.fillRect(x, y, w, h); };
  if (it[2] !== null) { // a patch of it in the middle of grass, as it will look on the map
    c.width = c.height = 64;
    pen.imageSmoothingEnabled = false;
    const screen = ctx;
    ctx = pen;
    const at = (x, y) => x === 1 && y === 1 ? it[2] : 0;
    for (let y = 0; y < 3; y++) for (let x = 0; x < 3; x++) ground(x, y, x * T - 16, y * T - 16, at);
    if (it[2] === 0 && art.water9) ctx.drawImage(art.water9, 0, 0, 64, 64); // grass with tufts
    ctx = screen;
    return c;
  }
  const image = spriteOf(0, it[3]);
  if (image) {
    const s = Math.min(32 / image.width, 32 / image.height);
    pen.drawImage(image, (32 - image.width * s) / 2, 32 - image.height * s, image.width * s, image.height * s);
  } else if (it[3] === 0) { fill(13, 18, 6, 12, '#7a4f2c'); fill(6, 3, 20, 18, '#2f7d46'); }
  else if (it[3] === 1) { fill(3, 13, 26, 7, '#a56b3f'); fill(5, 20, 3, 9, '#5b3a22'); fill(24, 20, 3, 9, '#5b3a22'); }
  else if (it[3] === 4) { fill(3, 18, 26, 12, '#b9c3c9'); fill(7, 20, 18, 7, '#5bc0de'); fill(14, 5, 4, 16, '#dfe6ea'); }
  else { fill(5, 14, 22, 16, '#f3e3c3'); fill(2, 5, 28, 10, it[6]); fill(13, 20, 7, 10, '#6b4128'); }
  return c;
}
function entry(name, picture, action, on, caption) {
  const b = document.createElement('button');
  if (on) b.className = 'on';
  b.title = name;
  b.setAttribute('aria-label', name);
  b.append(picture);
  if (caption) {
    const text = document.createElement('span');
    text.textContent = caption;
    b.append(text);
  }
  b.onclick = action;
  $('list').append(b);
}
function symbol(text) {
  const s = document.createElement('i');
  s.textContent = text;
  return s;
}
function list() {
  const key = JSON.stringify([tray, category, mode, item, selected, state.level, state.people.map(p => [p.name,p.look,p.group])]);
  if (key === listShown) return;
  listShown = key;
  const who = $('who'), row = $('list');
  const current = state.people[selected] || state.people[0];
  if (current) {
    drawFace(who,current);
    who.title = 'Vecinos · ' + current.name;
  }
  who.setAttribute('aria-expanded',String(tray === 'people'));
  row.textContent = ''; row.hidden = !tray;
  row.className = tray || '';
  if (tray === 'people') entry('Editar vecinos', editIcon(), () => { openEditor(selected >= 0 ? selected : 0); }, false, 'Editar');
  if (tray === 'people') state.people.forEach((p, i) => {
    const holder = document.createElement('b');
    drawFace(holder, p);
    entry(p.name, holder, () => { goTo(i); show(false); renderView(); }, false, p.name);
  });
  if (tray !== 'edit') return;
  const unlocked = ITEMS.map((it, i) => ({ it, i })).filter(e => e.it[1] <= state.level);
  if (category === null) {
    CATEGORIES.forEach(([name, has], n) => {
      const first = unlocked.find(e => has(e.it));
      if (first) entry(name, thumbnail(first.it), () => { show(true, 'edit', n); }, false, name);
    });
    entry('Borrar', symbol('✖'), () => { mode = mode === 'borrar' ? 'mirar' : 'borrar'; list(); }, mode === 'borrar', 'Borrar');
    entry('Deshacer', symbol('↩'), () => { say(ERRORS[api.isla_undo()] || 'Deshecho.'); refresh(); save(); }, false, 'Deshacer');
  } else unlocked.filter(e => CATEGORIES[category][1](e.it)).forEach(({ it, i }) =>
    entry(it[0], thumbnail(it), () => { mode = 'construir'; item = i; say(it[0]); list(); }, mode === 'construir' && item === i, it[0]));
}
// An empty silhouette with a pencil: "change who they are".
function editIcon() {
  const [c, pen] = canvasOf(32);
  const fill = (colour, ...boxes) => { pen.fillStyle = colour; boxes.forEach(b => pen.fillRect(...b)); };
  fill('#8a9aa0', [8, 4, 14, 2], [6, 6, 18, 12], [8, 18, 14, 2], [6, 22, 16, 2], [4, 24, 18, 8]);
  fill('#36394c', [20, 27, 5, 5], [22, 23, 7, 7], [24, 19, 8, 8]);
  fill('#f7b734', [22, 25, 4, 4], [24, 23, 4, 4], [26, 21, 4, 4]);
  fill('#f58476', [28, 20, 3, 4]);
  fill('#ffe2a2', [21, 28, 3, 3]);
  return c;
}
// Name and appearance of a neighbour. Nothing changes until "Guardar".
let editing = null; // { id, look }
function openEditor(id) {
  show(false);
  editing = { id, look: state.people[id].look };
  $('editor').hidden = false;
  $('newName').value = state.people[id].name;
  $('chips').textContent = '';
  state.people.forEach((p, i) => {
    const b = document.createElement('button');
    if (i === id) b.className = 'on';
    b.setAttribute('aria-label', 'Editar a ' + p.name);
    drawFace(b, p);
    b.onclick = () => openEditor(i);
    $('chips').append(b);
  });
  preview();
  renderView();
}
function preview() {
  const c = $('preview').getContext('2d'), image = art['person' + editing.look];
  c.clearRect(0, 0, 16, 32);
  if (image) c.drawImage(image, 18 * 16, 32, 16, 32, 0, 0, 16, 32);
  else portrait(c, { ...state.people[editing.id], look: editing.look }, 0, 12, 16);
}
function closeEditor() { editing = null; $('editor').hidden = true; renderView(); }
for (const [id, step] of [['lookPrev', 19], ['lookNext', 1]])
  $(id).onclick = () => { editing.look = (editing.look + step) % 20; preview(); };
$('cancelEdit').onclick = closeEditor;
$('applyEdit').onclick = () => {
  write($('newName').value.trim());
  if (!api.isla_edit(editing.id, editing.look)) return say('Escribe un nombre.');
  closeEditor(); refresh(); save(); say('Cambios guardados.');
};
$('menu').onclick = () => { if (toolsOpen) back(); else show(true); renderView(); };
$('who').onclick = () => show(true, 'people');
$('list').onwheel = e => { e.preventDefault(); $('list').scrollLeft += e.deltaY || e.deltaX; };
$('store').onclick = () => {
  if (save()) { say('Partida guardada.'); show(false); }
  else say('No se pudo guardar. Revisa el espacio del navegador y vuelve a intentar.');
};
$('pencil').onclick = () => { leaveRoom(); show(true, 'edit'); renderView(); };
function thought(p) {
  // In the room on screen, the card says what is written over their head.
  const here = p.inside >= 0 && p.inside === inside && indoor.get(state.people.indexOf(p));
  if (here && here.room === inside && here.line) return here.line;
  if (p.away) return '¡Cuánto tendré que contar cuando vuelva!';
  if (p.worried) return 'Hay algo que me preocupa. ¿Me escuchas?';
  if (p.hunger >= 60) return 'Me está sonando la barriga…';
  if (p.happiness < 40) return 'Me vendría bien un poco de compañía.';
  if (state.hour % 24 >= 22 || state.hour % 24 < 7) return 'Ya me está dando sueño.';
  if (p.inside >= 0) {
    const kind = state.objects.find(o => o[0] === p.inside)?.[1];
    if (kind === 3) return '¿Qué habrá de rico en la tienda?';
    if (kind === 2 && p.inside !== p.home) return '¡Qué gusto venir de visita!';
    if (kind === 2 && state.people.some(o => o !== p && o.inside === p.inside && !o.away))
      return 'Me alegra tener compañía en casa.';
    if (kind === 2) return 'Qué bien se está en casa.';
  }
  return 'Me apetece dar una vuelta por la isla.';
}
let shown = '', cardFor = -1, foodOpen = false;
const level = (value, words) => words[value < 35 ? 0 : value < 65 ? 1 : 2];
const needsYou = () => {
  const pair = state.pairs.find(x => x.fight || x.confess >= 0 || x.breakup);
  if (pair) return pair.confess >= 0 ? pair.confess : pair.a;
  return state.people.findIndex(p => p.worried && !p.away);
};
// Rebuilt only when what it shows changes, so taps are not lost.
function panel() {
  const p = state.people[selected];
  const open = !!p && mode === 'mirar' && tray !== 'edit' && !editing;
  if (cardFor !== selected) {
    cardFor = selected; foodOpen = false;
    // Keep the card away from its owner: below when they stand in the upper half.
    const body = visiblePeople.find(b => b.i === selected);
    $('card').className = body && body.top * (inside >= 0 ? 2 : zoom) < HEIGHT * 0.42 ? 'low' : '';
  }
  const urgent = open || mode !== 'mirar' || editing ? -1 : needsYou();
  const key = JSON.stringify([open, selected, urgent, foodOpen, p && thought(p), p && [p.worried, p.away, p.hunger >> 3, p.happiness >> 3], state.pairs, state.recipes, state.people.map(x => [x.name, x.look, x.away > 0])]);
  if (key === shown) return;
  shown = key;
  $('card').hidden = !open;
  $('alert').hidden = urgent < 0;
  if (urgent >= 0) $('alert').textContent = `! ${state.people[urgent].name} te necesita`;
  $('choices').textContent = '';
  if (!open) return;
  drawFace($('cardFace'), p);
  $('cardName').textContent = `${p.name} · ${GROUPS[p.group][0]}`;
  $('thought').textContent = p.away ? 'Está de viaje. Volverá en unas horas.' : '«' + thought(p) + '»';
  const bonds = state.pairs.filter(x => (x.a === selected || x.b === selected) && x.bond !== 0 && x.bond !== 2)
    .map(x => `${state.people[x.a === selected ? x.b : x.a].name}: ${BONDS[x.bond]}${x.fight ? ' (peleados)' : ''}`);
  $('info').textContent = [`Hambre: ${level(p.hunger, ['poca', 'algo', 'mucha'])}`,
    `Ánimo: ${level(p.happiness, ['bajo', 'bien', 'alegre'])}`, ...bonds].join(' · ');
  const act = (text, action, viewOnly) => button($('choices'), text, action, false, false, viewOnly);
  if (p.away) return;
  if (foodOpen) {
    act('‹', () => { foodOpen = false; }, true);
    FOODS.concat(state.recipes).forEach((food, i) => act(food, () => say(api.isla_feed(selected, i) ? `${p.name} comió ${food.toLowerCase()}.` : 'Ya comió suficiente hoy.')));
    return;
  }
  if (p.worried) act('Escuchar', () => api.isla_worry(selected));
  state.pairs.filter(x => x.a === selected || x.b === selected).forEach(x => {
    const other = state.people[x.a === selected ? x.b : x.a].name;
    if (x.fight) act(`Amistar con ${other}`, () => api.isla_reconcile(x.a, x.b));
    if (x.confess >= 0) {
      const from = x.confess, to = from === x.a ? x.b : x.a, who = state.people[from].name;
      act(`Animar a ${who}`, () => api.isla_confession(from, to, 1));
      act(`Que ${who} espere`, () => api.isla_confession(from, to, 0));
    }
    if (x.breakup) {
      act(`Ayudar con ${other}`, () => api.isla_breakup(x.a, x.b, 1));
      act('Dejar que terminen', () => api.isla_breakup(x.a, x.b, 0));
    }
  });
  act('Comer', () => { foodOpen = true; }, true);
  act('Viajar', () => say(api.isla_travel(selected) ? `${p.name} se fue de viaje.` : 'Ya viajó hoy.'));
}
$('cardClose').onclick = () => { selected = -1; renderView(); };
$('alert').onclick = () => { const who = needsYou(); if (who >= 0) { show(false); goTo(who); renderView(); } };

function tap(tx, ty, px, py) {
  if (inside >= 0) {
    const who = personAt(px, py);
    if (who >= 0) selected = who;
    else if (ty >= 8 && tx >= 6 && tx <= 8) leaveRoom();
    return renderView();
  }
  const x = Math.floor(px / T + cam.x), y = Math.floor(py / T + cam.y), it = ITEMS[item];
  const hit = mode === 'mirar' && balloons().find(b => px >= b.x && px < b.x + 26 && py >= b.y && py < b.y + 28);
  if (hit) { selected = hit.who; inside = hit.house; return renderView(); }
  if (x < 0 || y < 0 || x >= state.w || y >= state.h) return;
  if (mode === 'construir') say(ERRORS[it[2] === null ? api.isla_place(x - ((it[4] - 1) >> 1), y - it[5] + 1, it[3]) : api.isla_paint(x, y, it[2])]);
  else if (mode === 'borrar') say(ERRORS[api.isla_erase(x, y)]);
  else {
    const who = personAt(px, py);
    const house = state.objects.find(o => { const i = itemOf(o[1]); return i[6] && x >= o[2] && x < o[2] + i[4] && y >= o[3] && y < o[3] + i[5]; });
    selected = who;
    if (who < 0 && house) inside = house[0];
    return renderView();
  }
  refresh(); save();
}
const point = e => { const r = canvas.getBoundingClientRect(); return { x: (e.clientX - r.left) * WIDTH / r.width, y: (e.clientY - r.top) * HEIGHT / r.height }; };
const fingers = new Map();
let pinch = 0;
const spread = () => { const [a, b] = [...fingers.values()]; return Math.hypot(a.x - b.x, a.y - b.y); };
canvas.onpointerdown = e => {
  // A tap outside only closes the menu, unless a material or the eraser is in hand.
  if (toolsOpen && mode === 'mirar') { show(false); return; }
  canvas.setPointerCapture(e.pointerId);
  fingers.set(e.pointerId, point(e));
  if (fingers.size >= 2) { if (fingers.size === 2) pinch = spread(); drag = null; }
  else drag = { id: e.pointerId, ...point(e), cx: cam.x, cy: cam.y, moved: false };
};
canvas.onpointermove = e => {
  if (fingers.has(e.pointerId)) fingers.set(e.pointerId, point(e));
  if (fingers.size === 2 && inside < 0) {
    const d = spread(), [a, b] = fingers.values();
    if (d > pinch * 1.3 || d < pinch * 0.75) { setZoom(d > pinch ? 1 : -1, {x: (a.x + b.x) / 2, y: (a.y + b.y) / 2}); pinch = d; }
    return;
  }
  if (!drag || drag.id !== e.pointerId) return;
  const p = point(e);
  if (Math.hypot(p.x - drag.x, p.y - drag.y) > 24) drag.moved = true;
  if (drag.moved && inside < 0) { cam = { x: drag.cx - (p.x - drag.x) / (T * zoom), y: drag.cy - (p.y - drag.y) / (T * zoom) }; draw(); }
};
canvas.onpointerup = e => {
  fingers.delete(e.pointerId);
  if (drag && drag.id === e.pointerId && !drag.moved && !fingers.size) {
    const p = point(e), scale = inside >= 0 ? 2 : zoom, x = p.x / scale, y = p.y / scale;
    if (p.x >= 0 && p.x < WIDTH && p.y >= 0 && p.y < HEIGHT &&
        Math.hypot(p.x - drag.x, p.y - drag.y) <= 24)
      tap(Math.floor(x / T), Math.floor(y / T), x, y);
  }
  drag = null;
};
canvas.onpointercancel = canvas.onlostpointercapture = e => { fingers.delete(e.pointerId); drag = null; };
function shortcut(key) {
  if (key === 'Menu') { show(!toolsOpen); return renderView(); }
  if (key === 'Back') {
    if (editing) closeEditor();
    else if (toolsOpen) back();
    else if (inside >= 0) leaveRoom();
    else selected = -1;
    return renderView();
  }
  if (key === 'Near' || key === 'Far') {
    if (tray !== 'people') setZoom(key === 'Near' ? 1 : -1);
  }
}
let padId = '', previous = [];
function gamepad() {
  if (document.hidden || !navigator.getGamepads) return;
  const pad = Array.from(navigator.getGamepads()).find(p => p && p.mapping === 'standard');
  if (!pad) { padId = ''; previous = []; return; }
  const next = pad.buttons.map(b => b.pressed || b.value > 0.65);
  const id = pad.index + '/' + pad.id;
  if (id === padId) {
    for (const [n, key] of [[9,'Menu'],[1,'Back'],[6,'Far'],[7,'Near']]) {
      if (next[n] && !previous[n]) { shortcut(key); break; }
    }
  }
  previous = next; padId = id;
}
if (typeof window !== 'undefined') {
  // F5 can arrive between two autosaves, right after moving the camera.
  window.addEventListener('pagehide', () => { if (playing) save(); });
  window.addEventListener('keydown', e => {
    if (!state || e.repeat || e.target.closest('input,select,textarea,[contenteditable]')) return;
    if (e.key === 'Escape') shortcut('Back');
    if (e.key.toLowerCase() === 'm') shortcut('Menu');
  });
}
canvas.onwheel = e => {
  e.preventDefault();
  if (e.deltaY) setZoom(e.deltaY < 0 ? 1 : -1, point(e));
};
canvas.onkeydown = e => {
  if (e.key === '+' || e.key === '=' || e.key === '-') {
    e.preventDefault(); setZoom(e.key === '-' ? -1 : 1);
  }
};

FOODS.forEach((food, i) => { for (const id of ['first', 'second']) $(id).add(new Option(food, i)); });
$('second').value = 1;
$('invent').onclick = () => {
  write($('dish').value.trim());
  const made = api.isla_invent(+$('first').value, +$('second').value);
  if (made === -2) return say('Ya creaste ese plato con esos ingredientes.');
  if (made < 0) return say('Ponle un nombre corto y usa dos comidas distintas (máximo 8 platos).');
  say('Plato creado.');
  $('dish').value = '';
  refresh(); save();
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
function play(stored = null) {
  $('create').hidden = true; $('game').hidden = false;
  refresh(false, stored);
  playing = true;
  let ticks = 0;
  setInterval(() => { api.isla_tick(); tickedAt = performance.now(); refresh(true); if (++ticks % 10 === 0) save(); }, STEP);
  const frame = () => { if (!document.hidden) { gamepad(); draw(); } requestAnimationFrame(frame); };
  requestAnimationFrame(frame);
}
$('reset').onclick = () => {
  if ($('reset').dataset.sure) { playing = false; try { localStorage.removeItem(KEY); } catch (e) {} location.reload(); }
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
      return play(stored);
    }
    say('No se pudo leer la partida guardada.');
  }
  creator();
}
boot().catch(error => say('No se pudo iniciar el juego: ' + error.message));
