// Screen and controls only: every game rule lives in core/ (C++).
const KEY = 'isla-brisa-v2', T = 32, WIDTH = 960, HEIGHT = 640;
let zoom = 1.5, playing = false; // simulation starts after loading the island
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
];
// The editor supplies localised names and fallback colours, never dimensions.
function loadCatalog(rows) {
  const names = ['Árbol','Banca','Casa','Tienda','Fuente','Café','Taller','Plaza','Flores','Farol','Cesta','Buzón','Glorieta'];
  const colours = {2:'#d9644a', 3:'#4a8fd9', 5:'#9b6a45', 6:'#7a67b8'};
  ITEMS.length = 4;
  rows.forEach(([level,w,h,door],kind) =>
    ITEMS.push([names[kind] || '?', level, null, kind, w, h, colours[kind], door]));
}
// A kind this screen does not know yet must never stop the drawing.
const itemOf = kind => ITEMS.find(i => i[3] === kind) || ['?', 99, null, kind, 1, 1];
const CATEGORIES = [['Terreno', it => it[2] !== null], ['Jardín', it => [0, 1, 4].includes(it[3])],
  ['Edificios', it => [2, 3, 5, 6].includes(it[3])]];
const ERRORS = ['', 'No disponible para esta acción.', 'Se sale de la isla.', 'No hay cambios aquí.', 'Ese espacio está ocupado.',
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
let noticeTimer;
const say = text => {
  if (playing && visiting()) { feedback(text); return; }
  $('msg').textContent = text;
  if (typeof window !== 'undefined' && window.setTimeout) {
    window.clearTimeout(noticeTimer);
    noticeTimer = window.setTimeout(() => { $('msg').textContent = ''; }, 3100);
  }
};
function save() {
  try {
    localStorage.setItem(KEY, JSON.stringify({
      at: Date.now(), data: read(api.isla_save()),
      indoor: saveIndoor(),
      camera: { zoom, x: cam.x, y: cam.y }, news: log
    }));
    return true;
  } catch (e) { return false; }
}

// Optional web data, independent of the v6 simulation. Restore only on load.
function restoreView(stored) {
  if (Array.isArray(stored.indoor)) stored.indoor.slice(0,state.people.length).forEach(restoreIndoor);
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
// The host supplies the local civil date. The core calculates birthdays
// independently of elapsed simulation hours, including leap years.
function localDay(d=new Date()) {
  return d.getFullYear()*10000+(d.getMonth()+1)*100+d.getDate();
}
// Peru has no daylight saving: always five hours behind UTC.
function peruMinutes(now=Date.now()) {
  return Math.floor((((now/60000 - 300) % 1440) + 1440) % 1440);
}
const syncClock = () => api.isla_clock?.(peruMinutes());
const clockText = m => String(Math.floor(m/60)).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
let civilDay=0;
function syncCalendar() {
  const date=localDay();
  if (date!==civilDay) {
    api.isla_today?.(date);
    civilDay=date;
  }
  return date;
}
const MONTHS=['Enero','Febrero','Marzo','Abril','Mayo','Junio','Julio','Agosto','Setiembre','Octubre','Noviembre','Diciembre'];
const dateParts = n=>({year:Math.floor(n/10000),month:Math.floor(n/100)%100,day:n%100});
const dateNumber = d=>d.year*10000+d.month*100+d.day;
const monthDays = d=>new Date(d.year,d.month,0).getDate();
const yearsText = n=>n===1?'1 año':n+' años';
const defaultBirth = ()=> (Math.floor(localDay()/10000)-20)*10000+101;
function refresh(advanced = false, stored = null) {
  syncCalendar();
  if (advanced && state) advanceHiddenRooms();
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
  if ((!visiting() && !editing) ||
      (inside >= 0 && !state.objects.some(o=>o[0]===inside))) draw();
  panel(); list(); planButtons();
}
function hud() {
  const need = [200, 600][state.level - 1];
  $('hud').textContent = `Nivel ${state.level} · ${state.xp} exp${need ? ' / ' + need : ''} · ${state.clock>=0 ? clockText(state.clock) : state.hour % 24 + ':00'}`;
}

const canvas = $('c');
let ctx = canvas.getContext('2d'); // swapped for a moment to draw thumbnails
const rect = (x, y, w, h, colour) => { ctx.fillStyle = colour; ctx.fillRect(x, y, w, h); };
function label(text, x, y, colour) { ctx.fillStyle = colour; ctx.font = 'bold 11px Isla, monospace'; ctx.textAlign = 'center'; ctx.fillText(text, x, y); }

// Sprites are optional: every drawing has a plain-shapes fallback.
const art = {};
// Look and outfit are independent IDs. Reuse each assembled sheet in all views.
const looks = new Map();
function appearance(p) {
  const n = p.look || 0;
  return p.face || [n % 6, n % 4, Math.floor(n / 2), n % 2];
}
// Keep the original two-colour IDs stable in existing sheets and saves.
function hairKey(cut,color) {
  return color<2 && cut<10 ? 'hair'+(cut*2+color) : 'hair'+cut+'_'+color;
}
const hairTones = cut => cut<26?7:6;
function setOptions(face) {
  const base=[6,4,10,2];
  // A reduced or older local pack must not hide a previously saved option.
  const count = (max, has) => {
    let n=0;
    while(n<max && has(n)) ++n;
    return n;
  };
  const cuts=count(29,i=>art[hairKey(i,0)]);
  const sizes=[count(9,i=>art['skin'+i]),count(7,i=>art['eyes'+i]),cuts,
    count(hairTones(face[2]),i=>art[hairKey(face[2],i)])];
  return sizes.map((n,i)=>Math.max(n,base[i],face[i]+1));
}
function sheetOf(p) {
  const [skin, eyes, cut, color] = appearance(p), clothes = p.outfit || 0;
  const layers = [art['skin'+skin] || art.skin0, art['eyes'+eyes] || art.eyes0, art['outfit'+clothes],
                  art[hairKey(cut,color)] || art[hairKey(cut,0)] || art.hair0];
  if (!layers.every(Boolean)) return null;
  const key = [skin, eyes, cut, color, clothes].join(':');
  if (!looks.has(key)) {
    const sheet = document.createElement('canvas');
    sheet.width = 384; sheet.height = 96;
    const pen = sheet.getContext('2d');
    for (const image of layers) pen.drawImage(image, 0, 0);
    // Limit full-size sheets when trying many combinations or changing neighbours.
    if (looks.size >= 24) looks.delete(looks.keys().next().value);
    looks.set(key, sheet);
  }
  return looks.get(key);
}
const shirt = p => ['#805e8e', '#a6b6e9', '#bfa690', '#d93232', '#3e6d5e'][p.outfit || 0];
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
  // Closing the camera is not a departure. Forget only actors whose visit has
  // ended, except for the walk to the mat in the room we are still watching.
  for (const [i, a] of indoor) {
    const p = state.people[i];
    const departing = a.room === inside && p?.inside < 0;
    if (!p || p.away || (p.inside !== a.room && !departing) ||
        !state.objects.some(o => o[0] === a.room && o[1] === a.kind)) indoor.delete(i);
  }
  state.people.forEach((p, i) => {
    const m = moves[i] || { x: p.x, y: p.y, facing: 'down' };
    const outdoors = p.inside < 0 && !p.away;
    if (!advanced && moves[i] && m.x === p.x && m.y === p.y && m.outdoors === outdoors) return;
    const dx = p.x - m.x, dy = p.y - m.y, near = Math.abs(dx) + Math.abs(dy) === 1;
    const walking = advanced && near && m.outdoors && outdoors;
    if (walking) m.facing = dx > 0 ? 'right' : dx < 0 ? 'left' : dy < 0 ? 'up' : 'down';
    // The core has confirmed entry. Face the door first, then cross the threshold.
    const entering = advanced && m.outdoors && p.inside >= 0 && !p.away;
    moves[i] = { entering, x: p.x, y: p.y, fromX: walking ? m.x : p.x, fromY: walking ? m.y : p.y, outdoors, facing: m.facing };
  });
}
// All four layers include the six standing frames before the walk row.
const idleFrame=()=>Math.floor(performance.now()/230)%6;
function sprite(p, x, y, facing, walking) { // x, y: top-left of the 32x32 cell
  const image = sheetOf(p);
  if (image) {
    const frame = walking ? Math.floor(performance.now() / 110) % 6 : idleFrame();
    ctx.drawImage(image, (FACING[facing] * 6 + frame) * 16, walking ? 64 : 32, 16, 32, x, y - 32, 32, 64);
  } else {
    rect(x + 11, y + 17, 10, 11, shirt(p)); rect(x + 11, y + 28, 4, 3, '#333'); rect(x + 17, y + 28, 4, 3, '#333');
    const [skin,eyes,hair,color] = appearance(p);
    const ink = ['#553333','#295165','#3e6631','#261c1e'][eyes%4];
    const tone = ['#4a3027','#be7845','#7b5030','#e6b765','#392e44','#953829','#443453','#c88686','#282d37','#8c7053'][(color+2*hair)%10];
    rect(x+8,y+3,16,15,['#f9caa0','#eeb086','#d18b62','#af6f50','#85513b','#673c30'][skin%6]);
    rect(x+8,y+1,16,5,tone); rect(x+7,y+4,3,3+(hair%5)*2,tone);
    if (hair>=5) rect(x+22,y+3,4,9,tone);
    rect(x+12,y+10,2,3,ink); rect(x+18,y+10,2,3,ink);
  }
}
function person(x, y, p, facing = 'down', walking = false) {
  sprite(p, x, y, facing, walking);
}

const spriteOf = (id, kind) => art[kind === 2 ? 'house' + id % 3 : ['tree', 'bench', null, 'shop', 'fountain', 'cafe', 'workshop', 'fountain'][kind]];
function building([id, kind, ox, oy], focus = cam) {
  const it = itemOf(kind), x = (ox - focus.x) * T, y = (oy - focus.y) * T;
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
  const sheet = sheetOf(p);
  if (sheet) {
    c.drawImage(sheet, 18 * 16, 40, 16, 16, x, y, size, size);
    return;
  }
  const pixel = (a,b,w,h,colour) => {
    c.fillStyle=colour; c.fillRect(x+a*size/16, y+b*size/16, w*size/16, h*size/16);
  };
  pixel(2,3,12,10,'#683f31');pixel(3,5,10,8,'#edb480');
  pixel(4,13,8,2,shirt(p));pixel(2,2,11,4,['#4a3027','#86502c','#d9a958','#453553','#272e36'][p.look % 5]);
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
    const image=spriteOf(id,kind), base=(oy+it[5]-cam.y)*T;
    const roof=base-(image ? image.height*2 : it[5]*T);
    // The portrait and its hit box disappear with the actual roof, never stick to the viewport.
    if (roof < Math.max(0,-cam.y*T) || roof-28 >= HEIGHT/zoom) return;
    state.people.map((p, who) => ({ p, who })).filter(e => e.p.inside === id && !atDoor(e.who)).forEach((e, i, all) => out.push({
      house: id, who: e.who, p: e.p, x: (ox - cam.x) * T + it[4] * T / 2 - all.length * 14 + i * 28,
      y: Math.max(0,-cam.y*T,roof-28) }));
  });
  return out.filter(b=>b.x+26>0 && b.x<WIDTH/zoom && b.y+28>0 && b.y<HEIGHT/zoom);
}
// Keeps the camera on the island (centred if the view is larger) and on whole pixels.
function clampCam() {
  const fit = (v, size, view) => size <= view ? (size - view) / 2 : Math.max(0, Math.min(v, size - view));
  const snap = v => Math.round(v * T * zoom) / (T * zoom);
  cam = { x: snap(fit(cam.x, state.w, viewW())), y: snap(fit(cam.y, state.h, viewH())) };
}
function setZoom(step, focus = {x: WIDTH / 2, y: HEIGHT / 2}) {
  userInput(true);
  if (lift) return;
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
// Only the visual walk belongs here. The core restores occupancy, visits and
// rewards; stepRoom rebuilds speech and roles from that authoritative state.
function saveIndoor() {
  return state.people.map((p,i) => {
    const a = indoor.get(i);
    if (!a || p.away || p.inside !== a.room || a.leaving) return null;
    const {room,kind,cell,next,x,y,spot,rest,facing,moving,yielding} = a;
    return {room,kind,cell,next,x,y,spot,rest,facing,moving,yielding};
  });
}
function restoreIndoor(a,i) {
  const p = state.people[i];
  if (!a || !p || p.away || p.inside !== a.room || !SPOTS[a.kind] ||
      !state.objects.some(([room,kind]) => room === a.room && kind === a.kind)) return;
  const {room,kind,cell,next,x,y,spot,rest,facing,moving,yielding} = a;
  const layout = roomLayout(kind);
  const valid = c => Number.isInteger(c) && layout.exit[c] >= 0;
  if (!valid(cell) || !Number.isInteger(spot) || spot < -1 || spot >= layout.spots.length ||
      !Number.isFinite(rest) || rest < 0 || rest > 6.5 ||
      !['up','down','left','right'].includes(facing)) return;
  // Allow a fractional position only along the saved, walkable edge.
  const to = next ?? cell;
  if (!valid(to) || !Number.isFinite(x) || !Number.isFinite(y)) return;
  const length = Math.abs(roomX(cell)-roomX(to)) + Math.abs(roomY(cell)-roomY(to));
  const distance = c => Math.abs(x-roomX(c)) + Math.abs(y-roomY(c));
  if (length !== (next == null ? 0 : ROOM_STEP) || distance(cell) + distance(to) !== length) return;
  indoor.set(i, {room,kind,cell,next,x,y,spot,rest,facing,moving:!!moving,yielding:!!yielding});
}
const MAT = {x:208, y:272, w:64, h:48};
const onMat = (x,y) => x>=MAT.x && x<MAT.x+MAT.w && y>=MAT.y && y<MAT.y+MAT.h;
const atDoor = i => moves[i]?.entering && (pausedAt ?? performance.now()) - tickedAt < STEP * 0.78;
// An original 16 x 16 woven rug. One tiny pattern, shared by every interior.
const weave = [
  '................','................','................','................',
  '.s.s..s..s..s.s.','kbbbbbbbbbbbbbbk','kbyyyyyyyyyyyybk','kbbybbbbbbbbybbk',
  'kbtttttwwtttttbk','kbttttwwwwttttbk','kbtttwwttwwtttbk','kbwwwwttttwwwwbk',
  'kbbybbbbbbbbybbk','kbyyyyyyyyyyyybk','kbbbbbbbbbbbbbbk','.s.s..s..s..s.s.'
];
function drawMat() {
  const dyes = {s:'#fbe3ae',k:'#493345',b:'#97503e',y:'#ffbc55',t:'#1c8585',w:'#fff6c4'};
  weave.forEach((row,y) => {
    for (let x=0;x<16;x++) if (dyes[row[x]]) rect(MAT.x+4*x,256+4*y,4,4,dyes[row[x]]);
  });
}
// Only the walk animation uses this grid. The core still owns the visit and its duration.
// Coordinates are the top left of the 32 x 32 ground cell, not the top of the hair.
const ROOM_STEP = 8, ROOM_COLS = 480 / ROOM_STEP;
const roomX = cell => cell % ROOM_COLS * ROOM_STEP;
const roomY = cell => Math.floor(cell / ROOM_COLS) * ROOM_STEP;
const shelves = [126, 298]; // The same two bookcases drawn by the no-pack renderer.
const layouts = new Map();
function roomLayout(kind) {
  if (layouts.has(kind)) return layouts.get(kind);
  const packed = !!art['room'+kind];
  // Sprite boxes use the 240 x 160 source image. The web room is drawn at twice that size.
  const blocks = packed ? ROOM_BLOCKS[kind].map(box => box.map(v => v * 2))
    : shelves.map(x => [x-2,36,x+54,80]);
  const floor = new Uint8Array(ROOM_COLS * (320 / ROOM_STEP));
  const door = MAT.y / ROOM_STEP * ROOM_COLS + (MAT.x + (MAT.w-T)/2) / ROOM_STEP;
  for (let cell=0; cell<floor.length; ++cell) {
    const x = roomX(cell), y = roomY(cell);
    if (x+T > 480 || y+T > 320 || y < (packed ? 80 : 68)) continue;
    floor[cell] = !blocks.some(([l,t,r,b]) => x < r && x+T > l && y < b && y+T > t);
  }

  // One breadth-first search per destination, never per frame. Each entry is the
  // next step towards that destination. Blocked borders prevent row wrapping.
  function stepsTo(goal, avoid = null) {
    const next = new Int16Array(floor.length).fill(-1), queue = [goal];
    next[goal] = goal;
    for (let n=0; n<queue.length; n++) {
      const cell = queue[n];
      for (const other of [cell-1, cell+1, cell-ROOM_COLS, cell+ROOM_COLS]) {
        if (!floor[other] || next[other] !== -1 || avoid?.(other)) continue;
        next[other] = cell;
        queue.push(other);
      }
    }
    return next;
  }
  // A point of interest may be on the bed or counter itself. Stand beside it,
  // on a distinct tile connected to the mat, not in an isolated pocket.
  const exit = stepsTo(door), spots = [];
  for (const [x,y] of SPOTS[kind]) {
    let best = door, distance = Infinity;
    for (let cell=0; cell<exit.length; cell++) {
      if (exit[cell] < 0 || cell === door || spots.includes(cell)) continue;
      const d = (roomX(cell)-x)**2 + (roomY(cell)-y)**2;
      if (d < distance) { best = cell; distance = d; }
    }
    spots.push(best);
  }
  // Pick two connected, clear standing cells, not two decorative spots
  // separated by a table. Keep the mat free for arrivals and departures.
  let meeting = null, best = Infinity;
  if (kind === 2) {
    const gap = (T+16)/ROOM_STEP;
    for (let left=0; left<exit.length; ++left) {
      const x=roomX(left), y=roomY(left);
      if (exit[left]<0 || y>MAT.y-T || x+T+16+T>480) continue;
      const cost = (x-176)**2 + (y-208)**2;
      if (cost>=best) continue;
      let clear = true;
      for (let k=1; k<=gap; ++k) if (exit[left+k]<0) clear=false;
      if (clear) { best=cost; meeting=[left,left+gap]; }
    }
  }
  // A third person waits to the right of the entrance. When the turns
  // change, the previous speaker makes room on the left, not in their path.
  if (meeting) {
    for (const direction of [1,-1]) {
      let seat = -1, cost = Infinity;
      for (let cell=0; cell<exit.length; ++cell) {
        const x=roomX(cell), y=roomY(cell);
        if (exit[cell]<0 || (x-roomX(door))*direction<T+16 || y<MAT.y-T) continue;
        const d=(x-roomX(door)-direction*88)**2 + (y-MAT.y)**2;
        if (d<cost) { seat=cell; cost=d; }
      }
      if (seat<0) break;
      meeting.push(seat);
    }
  }
  const layout = { door, spots, exit, routes: spots.map(cell=>stepsTo(cell)),
    meeting, greeting: meeting?.map(cell=>stepsTo(cell)), stepsTo };
  layouts.set(kind, layout);
  return layout;
}

// Finish the current edge before changing routes, even when the core orders
// an exit mid-stride. Never round the actor to a tile or cut a corner.
function walkIndoor(a, next, distance, blocked = null) {
  while (a.next != null || a.cell !== next[a.cell]) {
    const step = a.next ?? next[a.cell];
    if (step < 0 || (blocked && blocked(step))) return true;
    const x = roomX(step), y = roomY(step), dx = x-a.x, dy = y-a.y;
    const left = Math.abs(dx) + Math.abs(dy);
    a.facing = dx ? (dx > 0 ? 'right' : 'left') : (dy > 0 ? 'down' : 'up');
    if (left > distance) {
      a.next = step;
      a.x += Math.sign(dx) * distance;
      a.y += Math.sign(dy) * distance;
      return true;
    }
    a.x = x; a.y = y; a.cell = step; a.next = null;
    distance -= left;
  }
  return false;
}

let drawnAt = 0, drawnRoom = -1;
function occupants(room) {
  return state.people.map((p,i)=>({p,i}))
    .filter(e=>!e.p.away && (e.p.inside===room || indoor.get(e.i)?.room===room));
}

// The camera interpolates one room every frame. All other rooms advance
// once per simulation tick, including on the map. Merely redrawing costs no time.
function advanceHiddenRooms() {
  for (const [room,kind] of state.objects) {
    if ((room===drawnRoom && !document.hidden) || !SPOTS[kind]) continue;
    const group = occupants(room);
    if (group.length) stepRoom(room,kind,group,STEP/1000);
  }
}

function liveIndoors(kind, people) {
  const now = pausedAt ?? performance.now();
  const dt = drawnRoom === inside ? Math.min(0.05, Math.max(0, now - drawnAt) / 1000) : 0;
  drawnAt = now; drawnRoom = inside;
  stepRoom(inside,kind,people,dt);
}

function stepRoom(room,kind,people,dt) {
  if (!people.length) return;
  const layout = roomLayout(kind);
  const guest = kind === 2 && !night() && layout.meeting &&
    people.find(({p,i})=>p.visit && p.inside===room && p.visit.host!==i &&
      state.people[p.visit.host]?.inside===room && !state.people[p.visit.host].away);
  const host = guest ? guest.p.visit.host : -1;
  // Work host-first even when the guest has a smaller character ID.
  const role = i => i===host ? 0 : i===guest.i ? 1 : 2;
  if (guest) people.sort((a,b)=>role(a.i)-role(b.i));
  for (const { p, i } of people) {
    if (lift?.up && lift.i===i) continue;
    let a = indoor.get(i);
    if (lift && !lift.up && lift.i===i && a?.room===room) { a.moving=false; continue; }
    if (!a || a.room !== room) {
      // A group arriving in one tick shares a door, not the same sprite position.
      // After a reload mid-response the simulation has already seated them.
      const resume = guest && guest.p.visit.phase && !moves[i]?.entering;
      const start = resume ? layout.meeting[role(i)] ?? layout.door : layout.door;
      const x = roomX(start), y = roomY(start);
      if (people.some(o => {
        const b = indoor.get(o.i);
        return b?.room === room && Math.abs(x-b.x)<T && Math.abs(y-b.y)<T;
      })) continue;
      a = { room, kind, x, y, cell: start, spot: -1, rest: 0, facing: 'up' };
      indoor.set(i, a);
    }
    // A departing actor is visual only, never selectable or part of a conversation.
    a.leaving = p.inside !== room;
    if (!guest || i===guest.i || i===host) a.yielding = false;
    else if (a.greeting?.side===1) a.yielding = true;
    a.greeting = null;
    if (a.leaving) {
      if (!walkIndoor(a, layout.exit, 145 * dt)) indoor.delete(i);
      continue;
    }
    if (p.encounter) {
      // C++ selected the seats. Walk along the normal furniture routes;
      // a reload mid-approach continues from the stored fractional step.
      const e=p.encounter, goal=e.y/ROOM_STEP*ROOM_COLS+e.x/ROOM_STEP;
      if (layout.exit[goal]>=0) {
        if (a.goal!==goal) { a.goal=goal; a.route=layout.stepsTo(goal); }
        const occupied=cell=>people.some(o=>{
          const b=indoor.get(o.i);
          return o.i!==i && b?.room===room &&
            Math.abs(roomX(cell)-b.x)<T && Math.abs(roomY(cell)-b.y)<T;
        });
        a.moving=walkIndoor(a,a.route,88*dt,occupied);
        if (!a.moving) a.facing=talkFacing(i,id=>{
          const o=indoor.get(id);
          return o?.room===room ? o : null;
        });
        a.spot=-1; a.rest=0;
        continue;
      }
    }
    a.goal=a.route=null;
    if (guest && layout.meeting[role(i)]!=null) {
      const side = a.yielding && layout.meeting[3]!=null ? 3 : role(i);
      const other = side ? host : guest.i;
      const goal = layout.meeting[side];
      if (side < 2) a.greeting = {other, side, ...guest.p.visit};
      // Keep the guest on the mat until the host has cleared the narrow
      // passage below the bed. Otherwise the two can lock each other out.
      const partner = indoor.get(other);
      if (side===1 && a.cell===layout.door && a.next==null && partner?.moving) {
        a.moving = true;
        continue;
      }
      const occupied = cell => people.some(o => {
        if (o.i===i) return false;
        const b=indoor.get(o.i);
        if (!b || b.room!==room || b.leaving) return false;
        return Math.abs(roomX(cell)-b.x)<T && Math.abs(roomY(cell)-b.y)<T ||
          (b.next!=null && Math.abs(roomX(cell)-roomX(b.next))<T && Math.abs(roomY(cell)-roomY(b.next))<T);
      });
      // Route around a stationary partner instead of pushing through them.
      let route = layout.greeting[side];
      if (a.next==null && a.cell!==goal && occupied(route[a.cell])) {
        const detour = layout.stepsTo(goal,occupied);
        if (detour[a.cell]>=0) route=detour;
      }
      a.moving = walkIndoor(a,route,86*dt,occupied);
      if (!a.moving) a.facing = side ? 'left' : 'right';
      if (side>=2) a.spot = -1;
      a.rest = 0;
      continue;
    }
    if (!a.moving) a.rest = Math.max(0, a.rest - dt);
    if (a.spot<0 && a.rest>0) continue; // a short landing pause
    if (a.spot < 0 || (!a.moving && !a.rest)) {
      const taken = new Set(people.filter(o => o.i !== i).map(o => indoor.get(o.i)?.spot));
      const free = layout.spots.map((_, k) => k).filter(k => !taken.has(k) && k !== a.spot &&
        (!guest || layout.meeting.every(cell => Math.abs(roomX(cell)-roomX(layout.spots[k]))>=T ||
          Math.abs(roomY(cell)-roomY(layout.spots[k]))>=T)));
      if (night() && kind === 2 && !taken.has(1)) a.spot = 1;
      else if (free.length) a.spot = free[Math.floor(Math.random() * free.length)];
      a.rest = 2.5 + Math.random() * 4;
    }
    if (a.spot < 0) continue;
    a.moving = walkIndoor(a, layout.routes[a.spot], 70 * dt);
    if (!a.moving) a.facing = 'down';
  }
}
// No relationship rolls or rewards here. The core owns both turns and the
// outcome. Never play a response across furniture or from the doorway.
function greeting(i) {
  const a=indoor.get(i), v=a.greeting;
  if (!v) return null;
  const b=indoor.get(v.other);
  if (!v.phase || a.moving || !b?.greeting || b.greeting.other!==i || b.moving ||
      b.leaving || b.room!==a.room || a.y!==b.y || Math.abs(a.x-b.x)!==T+16) return '';
  const speaker = v.phase===1 ? 1 : 0;
  if (speaker!==v.side) return '';
  const pair=state.pairs.find(x=>(x.a===i && x.b===v.other) || (x.b===i && x.a===v.other));
  if (pair?.fight) return speaker ? '¿Todo bien…?' : 'Necesito un rato.';
  if (!v.chatted) return speaker ? '¡Hola!' : '¡Buenas!';
  if (pair?.bond===5) return speaker ? '¡Aquí estoy!' : '¡Te extrañé!';
  return speaker ? '¡Ya llegué!' : '¡Qué gusto verte!';
}
function facePeer(x,y,ox,oy) {
  return Math.abs(x-ox)>Math.abs(y-oy) ? (x<ox?'right':'left') : (y<oy?'down':'up');
}
// The core decides who speaks and what kind of thing is said (same order as
// Game::Line); here it only gets words, coloured by temperament.
const SPOKEN = [
  null, ['¡Hola!', '¡Ey, hola!'], ['¡Qué alegría verte!', '¡Justo pensaba en ti!'],
  ['¡Qué gusto!', '¡Hola! ¿Qué tal?'], ['Hola… no nos conocíamos.', 'Creo que no nos conocemos.'],
  ['Mucho gusto.', 'Un gusto, de verdad.'], null, ['Hoy no me siento bien…', '¿Te quedas un rato?'],
  ['Aquí estoy.', 'Tranqui, no hay apuro.'], ['¿Damos una vuelta?', '¿Caminamos un poco?'],
  ['¡Vamos!', 'Claro, te sigo.'], ['¡Nos vemos!', 'Hasta luego.'], null, null,
  ['¿Vienes con nosotros?', '¡Ven, acércate!'], ['¡Claro!', 'Me apunto.'],
  ['…hola.', '¡Hola a los dos!'], ['Me voy, tengo hambre.', 'Ya regreso, voy por algo.'],
  ['¿Podemos hablar?', 'Oye… tenemos que hablar.'], ['Otro día…', 'Ahora no puedo.'],
  ['Qué rico día.', '¿Vamos por ahí?', 'Me gusta esta zona.'],
  null, null, null, null, null, null, null, null,
  ['Sobre lo que pasó el otro día…', 'Quería hablar de nuestra discusión.'],
  ['Está bien, te escucho.', 'Dime, te oigo.'], ['Perdóname, me pasé.', 'Lo siento de verdad.'],
  ['Yo también lo siento. ¿Amigos?', 'Ya está, te perdono.'],
  ['Te creo, pero dame tiempo.', 'Gracias. Aún me duele un poco.'],
  ['Todavía no estoy listo para esto.', 'Hoy no puedo perdonarte.'],
  ['No quiero seguir con esto.', 'No, las cosas no son así.'], null
];
// How a mediation closes, by outcome: made up, needs time, not ready, failed.
const CLOSING = [['¡Qué alivio!', 'Me alegra tanto.'], ['Lo entiendo. Sin prisa.', 'Cuando quieras.'],
  ['Vale… esperaré.', 'Otro día lo intento.'], ['Qué pena…', 'Mejor lo dejamos.']];
// Provisional subjects, in the core's order: opening, answer, opinion, reaction.
const TOPICS = [
  [['¿Viste el cielo hoy?', 'Qué buen clima hace.'], ['Sí, está despejado.', 'Dan ganas de salir.'],
    ['Prefiero los días frescos.', 'El sol me anima.'], ['Tienes razón.', 'Yo igual.']],
  [['¿Ya comiste algo rico?', 'Ando pensando en cocinar.'], ['Quiero probar algo nuevo.', 'Algo dulce, quizá.'],
    ['Lo casero es lo mejor.', 'Yo soy de lo salado.'], ['¡Qué antojo!', 'Invítame un día.']],
  [['Anoche tuve un sueño raro.', '¿Tú sueñas seguido?'], ['¿De qué trataba?', 'A veces, y no me acuerdo.'],
    ['Soñé que volaba.', 'Los sueños dicen cosas.'], ['¡Qué loco!', 'Qué interesante.']],
  [['¿Qué has estado haciendo?', 'Estuve ordenando mi casa.'], ['Poca cosa, paseando.', 'Un poco de todo.'],
    ['Hace falta descansar.', 'Me gusta mantenerme activo.'], ['Qué bien.', 'Suena tranquilo.']],
  [['Me gustaría viajar.', '¿A dónde irías tú?'], ['A una playa lejana.', 'A una ciudad grande.'],
    ['Yo iría a la montaña.', 'Lo bueno es volver.'], ['¡Me apunto!', 'Algún día.']],
  [['La isla está creciendo.', '¿Te gusta vivir aquí?'], ['Me encanta.', 'Cada día un poco más.'],
    ['Falta un lugar para jugar.', 'La plaza es lo mejor.'], ['Es verdad.', 'Ojalá lo hagan.']],
  [['Quiero aprender algo nuevo.', '¿Tienes algún pasatiempo?'], ['Me gusta dibujar.', 'Escucho mucha música.'],
    ['Yo no tengo paciencia.', 'Eso relaja un montón.'], ['¡Enséñame!', 'Te queda bien.']],
  [['¿Conoces bien a los vecinos?', 'Hay gente muy amable aquí.'], ['Algunos, de a pocos.', 'Me cuesta un poco.'],
    ['Conversando se aprende.', 'Todos tienen su historia.'], ['Es cierto.', 'Me alegra oírlo.']],
  [['Estuve recordando mi niñez.', '¿Qué te hacía feliz de peque?'], ['Correr todo el día.', 'Los cuentos de noche.'],
    ['Eran otros tiempos.', 'Aún disfruto lo simple.'], ['Qué bonito.', 'Me pasa igual.']],
  [['Tengo una idea divertida.', '¿Hacemos algo otro día?'], ['A ver, cuenta.', 'Claro, me gustaría.'],
    ['Que sea sin apuros.', '¡Cuanto antes mejor!'], ['¡Hecho!', 'Lo pensamos juntos.']]
];
// The same words for the whole turn, and never twice running from one mouth.
const spokenNow = new Map();
function phrase(i, e, list) {
  const key=Math.max(0, e.age-e.t)+':'+e.line, old=spokenNow.get(i);
  if (old?.key===key && list.includes(old.text)) return old.text;
  let n=(i+Math.max(0, e.age-e.t))%list.length;
  if (list[n]===old?.text) n=(n+1)%list.length;
  spokenNow.set(i, {key, text:list[n]});
  return list[n];
}
// Small talk by group: Tranqui, Chispa, Líder, Soñador.
const SMALL_TALK = [
  ['Hoy todo va con calma.', 'Me gustó descansar un rato.', 'Ajá, te entiendo.', 'No hay apuro hoy.',
    'Qué bueno charlar así.', 'Mmm, puede ser.', 'Dormí bastante bien.', '¿Y tú cómo vas?'],
  ['¡No sabes lo que pasó!', '¡Deberíamos hacer algo!', '¡Jaja, en serio!', '¡Cuéntame más!',
    '¡No me lo esperaba!', '¡Hoy tengo energía!', '¡Eso suena genial!', '¿Y qué hiciste?'],
  ['Tengo un plan para hoy.', 'Yo lo haría así.', '¿Y tú qué opinas?', 'Vamos paso a paso.',
    'Me parece buena idea.', 'Hay que organizarse.', 'Déjame pensarlo.', 'Yo me animo.'],
  ['Anoche soñé con el mar.', '¿Has mirado las nubes?', 'Me quedé pensando en eso.', 'Qué curioso, ¿no?',
    'A veces imagino viajes.', 'Me gusta este aire.', '¿Crees en las señales?', 'Hoy todo se ve bonito.']
];
function encounterText(i) {
  const p=state.people[i], e=p.encounter;
  if (!e || e.speaker!==i || !e.line) return '';
  // Stable during a turn (also after a reload), different on the next one.
  const pick=list=>phrase(i, e, list);
  const about=state.people[e.about];
  if (e.line===6) return pick(SMALL_TALK[p.group] || SMALL_TALK[0]);
  if (e.line>=25 && e.line<=28) return pick(TOPICS[e.about]?.[e.line-25] || SMALL_TALK[0]);
  if (e.line===36) return pick(CLOSING[e.about] || CLOSING[1]);
  if (e.line===12) {
    const listener=state.people[e.with.find(id=>id!==e.about)];
    if (e.with.length>2 && about) return 'Les presento a '+about.name+'.';
    const who=about.gender===0 ? 'ella es ' : about.gender===1 ? 'él es ' : 'te presento a ';
    return `${listener.name}, ${who}${about.name}.`;
  }
  if (e.line===13) return about ? `Mucho gusto, ${about.name}.` : 'Mucho gusto.';
  return SPOKEN[e.line] ? pick(SPOKEN[e.line]) : '';
}
// The speaker looks at the others; the others look at the speaker.
function talkFacing(i, at) {
  const e=state.people[i].encounter;
  const look=e.speaker>=0 && e.speaker!==i ? [e.speaker] : e.with;
  const spots=look.map(at).filter(Boolean), me=at(i);
  if (!spots.length || !me) return 'down';
  return facePeer(me.x, me.y, spots.reduce((n,o)=>n+o.x,0)/spots.length,
    spots.reduce((n,o)=>n+o.y,0)/spots.length);
}
// A small nod: the speaker as the sentence starts, a listener a moment later.
function talkNod(i, since) {
  const e=state.people[i].encounter;
  if (!e || e.speaker<0 || e.walk) return 0;
  if (e.speaker===i) return e.t===0 && since<180 ? 2 : 0;
  return (e.line===6 || e.line>=25) && e.t===1 && e.with.indexOf(e.speaker)>=0 && since>250 && since<430 ? 1 : 0;
}
function indoorThought(p, i, kind) {
  const a = indoor.get(i);
  if (p.encounter) return a.moving ? '' : encounterText(i);
  if (a.moving || (a.spot<0 && !a.greeting)) return '';
  if (night() && kind === 2) return 'Zzz…';
  if (a.greeting) return greeting(i);
  if (p.worried) return 'Algo me preocupa…';
  if (p.hunger >= 60) return 'Tengo hambre';
  return SPOTS[kind][a.spot]?.[2] ?? '';
}
// Words over heads. They are collected while painting and drawn last, on the
// 480 x 320 screen, so camera and zoom are applied to the anchor exactly once.
const SPEECH_WIDTH = 150, LINE_HEIGHT = 12;
const speeches = [], placedSpeech = [];
// scale: from the coordinates the sprite was painted in to screen coordinates.
function speakAt(text, p, left, top, scale) {
  speeches.push({ text, x: (left + T / 2) * scale,
    top: (top - (sheetOf(p) ? 22 : -3)) * scale, bottom: (top + T) * scale });
}
const textWidth = line => ctx.measureText(line)?.width || line.length * 6.6;
function wrapSpeech(text) {
  const lines = [''];
  for (const word of text.split(' ')) {
    const last = lines[lines.length - 1];
    if (last && textWidth(last + ' ' + word) > SPEECH_WIDTH) lines.push(word);
    else lines[lines.length - 1] = last ? last + ' ' + word : word;
  }
  return lines;
}
const overlaps = (a, b) => a.l < b.r && a.r > b.l && a.t < b.b && a.b > b.t;
// Above the head if it fits; otherwise higher, below or beside the speaker.
function placeSpeech(who, w, h, avoid) {
  const clampX = x => Math.max(2, Math.min(478 - w, x));
  const centred = clampX(who.x - w / 2);
  const tries = [
    ['above', centred, who.top - h - 2], ['above', centred, who.top - h - 22],
    ['left', who.x - 20 - w, who.top], ['right', who.x + 20, who.top],
    ['below', centred, who.bottom + 6]
  ];
  for (const [side, l, t] of tries) {
    const box = { side, l, t, r: l + w, b: t + h };
    if (l >= 2 && box.r <= 478 && t >= 2 && box.b <= 318 && !avoid.some(o => overlaps(box, o)))
      return box;
  }
  const t = Math.max(2, Math.min(318 - h, who.top - h - 2 >= 2 ? who.top - h - 2 : who.bottom + 6));
  return { side: t < who.top ? 'above' : 'below', l: centred, t, r: centred + w, b: t + h };
}
// HTML buttons that sit on top of the canvas, in screen coordinates.
function controlRects() {
  const c = $('c').getBoundingClientRect?.();
  if (!c?.width) return [];
  return ['hud', 'menu', 'tools', 'list', 'plan', 'exitRoom'].flatMap(id => {
    const el = $(id), r = !el.hidden && el.getBoundingClientRect?.();
    if (!r?.width || r.width > c.width / 2) return [];
    const k = 480 / c.width, j = 320 / c.height;
    return [{ l: (r.left - c.left) * k, t: (r.top - c.top) * j,
      r: (r.left - c.left + r.width) * k, b: (r.top - c.top + r.height) * j }];
  });
}
// A stepped pixel pointer from the words back to whoever is speaking.
function speechTail(box, who) {
  const dot = (x, y, w, h) => {
    rect(Math.round(x) - 1, Math.round(y) - 1, w + 2, h + 2, '#17323f');
  };
  const parts = [];
  if (box.side === 'left' || box.side === 'right') {
    const edge = box.side === 'left' ? box.r : box.l - 6, y = who.top + 7;
    for (let k = 0; k < 3; k++)
      parts.push([box.side === 'left' ? edge + k * 2 : edge + 4 - k * 2, y + k, 2, 6 - k * 2]);
  } else {
    const x = Math.max(box.l + 4, Math.min(box.r - 4, who.x));
    const down = box.side === 'above';
    for (let k = 0; k < 3; k++)
      parts.push([x - 3 + k, down ? box.b + k * 2 : box.t - 2 - k * 2, 6 - k * 2, 2]);
  }
  for (const [x, y, w, h] of parts) dot(x, y, w, h);
  for (const [x, y, w, h] of parts) rect(Math.round(x), Math.round(y), w, h, '#ffe9a8');
}
function drawSpeech(scale) {
  placedSpeech.length = 0;
  if (!speeches.length) return;
  ctx.setTransform(2, 0, 0, 2, 0, 0);
  ctx.font = 'bold 11px Isla, monospace'; ctx.textAlign = 'center'; ctx.lineWidth = 3;
  const avoid = controlRects();
  if (panelGroup.length>=2) avoid.push({l:354,t:4,r:475,b:panelGroup.length===2?49:103});
  for (const b of badges) avoid.push({ l: b.x - 5, r: b.x + 5, t: b.y - 13, b: b.y });
  // Never over anybody's face.
  for (const v of visiblePeople)
    avoid.push({ l: (v.x + 7) * scale, r: (v.x + 25) * scale,
      t: (v.top + (v.top < v.bottom - T ? 10 : 3)) * scale,
      b: (v.top + (v.top < v.bottom - T ? 30 : 16)) * scale });
  for (const who of speeches) {
    // Their speaker left the camera: say nothing rather than stick to an edge.
    const middle = (who.top + who.bottom) / 2;
    if (who.x < 0 || who.x > 480 || middle < 0 || middle > 320) continue;
    const lines = wrapSpeech(who.text);
    const w = Math.max(...lines.map(textWidth)) + 6, h = lines.length * LINE_HEIGHT + 2;
    const box = placeSpeech(who, w, h, avoid);
    const centre = box.l + w / 2;
    if (box.side !== 'above' || Math.abs(centre - who.x) > 12 || who.top - box.b > 10) speechTail(box, who);
    lines.forEach((line, n) => {
      const y = box.t + 10 + n * LINE_HEIGHT;
      ctx.strokeStyle = '#17323f'; ctx.strokeText(line, centre, y);
      ctx.fillStyle = '#ffe9a8'; ctx.fillText(line, centre, y);
    });
    avoid.push(box);
    placedSpeech.push({ ...box, x: who.x, head: who.top, text: who.text });
  }
  speeches.length = 0;
}
const night = () => {
  const hour = state.clock>=0 ? Math.floor(state.clock/60) : state.hour % 24;
  return hour >= 23 || hour < 4;
};
// Share the same room between the normal view and the visitor camera.
function roomSurface(kind) {
  const room = art['room' + kind];
  if (room) return ctx.drawImage(room, 0, 0, 480, 320);
  // The no-pack build still has a recognisable, furnished interior.
  const wall = {2:'#f0b69c',3:'#99d3b2',5:'#f2c06e',6:'#88bdcb'}[kind] || '#acc8bc';
  rect(0,0,480,320,'#bd8156');
  for (let y=0;y<320;y+=16)
    for (let x=-((y/16)%2)*24;x<480;x+=48)
      rect(x+1,y,47,15,['#e8bb84','#e5ae73','#efc68f'][Math.abs(x/24+y/16)%3]);
  rect(0,0,480,68,wall);
  for (let x=0;x<480;x+=16) rect(x,0,2,64,'#fff6cf52');
  rect(0,62,480,6,'#684741');rect(0,62,480,2,'#fcdfaa');
  for (const x of [62,368]) {
    rect(x,14,48,44,'#744e43');rect(x+4,18,40,36,night()?'#35556a':'#93dce7');
    rect(x+22,18,4,36,'#ffefc7');rect(x,32,48,4,'#ffefc7');rect(x-4,54,56,6,'#ffefc7');
  }
  for (const x of shelves) {
    rect(x,38,52,42,'#795039');rect(x+3,48,46,21,'#493d39');
    for(let i=0;i<5;i++) rect(x+6+i*8,52+(i%2)*5,6,17-(i%2)*5,['#ef946b','#b4d9ad','#ffdd85'][i%3]);
    rect(x-2,36,56,8,'#f6ddaa');
  }
  rect(128,140,224,94,'#934e47'); rect(132,144,216,86,'#f0b56b');
  rect(138,150,204,74,'#bf6854');
  for(let i=0;i<7;i++) rect(150+i*28,154,12,4,'#fbe4ad');
}

function drawRoom(house) {
  const kind = house[1];
  ctx.setTransform(2, 0, 0, 2, 0, 0);
  roomSurface(kind);
  drawMat();
  const people = occupants(inside);
  liveIndoors(kind, people);
  const visible = people.filter(({ i }) => (!lift?.up || lift.i!==i) && indoor.get(i)?.room === inside);
  visible.sort((a, b) => indoor.get(a.i).y - indoor.get(b.i).y).forEach(({ p, i }) => {
    const a = indoor.get(i), x = Math.round(a.x), y = Math.round(a.y);
    if (a.leaving) {
      a.line = '';
      sprite(p, x, y, a.facing, true);
      return;
    }
    const line = indoorThought(p, i, kind);
    if (line && (a.greeting || p.encounter) && line !== a.line) a.nodAt = pausedAt ?? performance.now();
    a.line = line;
    // A small nod on the speaking turn; no animation clock while paused.
    const nod = (a.greeting || p.encounter) && a.line && (pausedAt ?? performance.now()) - a.nodAt < 240;
    paintPerson(i, x, y + (nod ? 2 : 0), a.facing, a.moving);
  });
  // Drawn after everyone, so nobody stands on top of the words.
  visible.forEach(({ p, i }) => { const a = indoor.get(i); if (a.line) speakAt(a.line, p, Math.round(a.x), Math.round(a.y), 1); });
  drawBadges(1);
  drawSpeech(1);
}
// Use the frame that was actually painted, including z-order. Coordinates are
// already in camera space; point() and the room/map scale are applied once.
const visiblePeople = [];
function paintPerson(i, x, y, facing, walking) {
  const p = state.people[i];
  person(x, y, p, facing, walking);
  visiblePeople.push({ i, x, top: y - (sheetOf(p) ? T : 0), bottom: y + T });
}
function personAt(x, y) {
  for (let n = visiblePeople.length - 1; n >= 0; --n) {
    const b = visiblePeople[n];
    if (x >= b.x && x < b.x + T && y >= b.top && y < b.bottom) return b.i;
  }
  return -1;
}

// One camera for the world, never the camera used to paint the resident card.
// A pinned actor survives inactivity. Manual navigation gives the island back.
const IDLE_VIEW = 12000, TOUR_SHOT = 11000;
const watch = {id:-1, pinned:false, last:0, change:0, frame:0};
let panelGroup = [];
function userInput(release=false) {
  watch.last=performance.now();
  if (release || !watch.pinned) {
    watch.id=-1; watch.pinned=false; watch.frame=0;
    panelGroup=[];
  }
}
function follow(id) {
  userInput(true);
  if (!state.people[id] || state.people[id].away) return;
  watch.id=id; watch.pinned=true;
}
function party(id) {
  const p=state.people[id], room=p.inside;
  if (p.encounter) return [id,...p.encounter.with].filter(i=>{
    const q=state.people[i];
    return q && !q.away && q.inside===room && q.encounter && (i===id || q.encounter.with.includes(id));
  }).slice(0,4).sort((a,b)=>a-b);
  // The autonomous host/guest greeting is not a map encounter.
  if (room>=0) {
    const guest=state.people.findIndex((q,i)=>q.inside===room && !q.away &&
      q.visit && q.visit.host!==i && (i===id || q.visit.host===id));
    if (guest>=0) {
      const host=state.people[guest].visit.host;
      if (state.people[host]?.inside===room && !state.people[host].away) return [host,guest];
    }
  }
  return [id];
}
function updateWatch() {
  const now=performance.now();
  panelGroup=[];
  if (lift || drag || fingers.size || toolsOpen || mode!=='mirar' || editing ||
      pausedAt!==null || plan || origin || zone() || document.hidden) {
    watch.last=now; watch.frame=0;
    return;
  }
  if (watch.id>=0 && (!state.people[watch.id] || state.people[watch.id].away)) userInput(true);
  if (!watch.pinned) {
    if (now-watch.last<IDLE_VIEW) return;
    if (watch.id<0 || now>=watch.change) {
      const old=watch.id<0 ? [] : party(watch.id);
      for(let n=1;n<=state.people.length;n++){
        const candidate=(watch.id+n)%state.people.length;
        if (!state.people[candidate].away && !old.includes(candidate)) {
          watch.id=candidate; watch.frame=0; break;
        }
      }
      watch.change=now+TOUR_SHOT;
    }
  }
  if (watch.id<0) return;
  const p=state.people[watch.id], ids=party(watch.id);
  const room=atDoor(watch.id) ? -1 : p.inside;
  if (room!==inside) {
    leaveRoom(); inside=room; watch.frame=0;
  }
  if (ids.length>1) panelGroup=ids;
  if (room>=0) return; // Whole room fits at native resolution.
  const t=Math.min(1,Math.max(0,(now-tickedAt)/STEP));
  const points=ids.map(i=>{
    const q=state.people[i], m=moves[i];
    return [m.fromX+(q.x-m.fromX)*t+.5,m.fromY+(q.y-m.fromY)*t];
  });
  const xs=points.map(v=>v[0]),ys=points.map(v=>v[1]);
  const left=Math.min(...xs),right=Math.max(...xs),top=Math.min(...ys),bottom=Math.max(...ys);
  // Leave the right quarter clear for the social diagram on wide gatherings.
  if (ids.length>1) {
    while ((right-left+2>viewW()*.74 || bottom-top+3>viewH()) && zoom>overview(state))
      zoom=zoomStops().filter(z=>z<zoom).pop() ?? overview(state);
  }
  const dt=watch.frame ? Math.min(90,Math.max(0,now-watch.frame)) : 0;
  watch.frame=now;
  const ease=dt ? 1-Math.exp(-dt/130) : 1;
  const fx=(left+right)/2 - viewW()*(ids.length>1 ? .40 : .5);
  const fy=(top+bottom)/2 - viewH()*.5;
  cam.x+=(fx-cam.x)*ease;
  cam.y+=(fy-cam.y)*ease;
}

// Logical screen pixels. This diagram is observational, never a hit target.
const LINK_COLOURS = {
  known:'#40d36d', friend:'#ffd842', family:'#ffb383', love:'#ff87be',
  married:'#ef2696', former:'#a188b4', fight:'#ff5659', unknown:'#90a5af'
};
function linkKind(pair) {
  if (!pair) return 'unknown';
  if (pair.fight) return 'fight';
  if (pair.family) return 'family';
  if (pair.married) return 'married';
  if (pair.bond===5) return 'love';
  if (pair.ex) return 'former';
  if (pair.crush || pair.confess>=0) return 'love';
  if (pair.bond>=3) return 'friend';
  return pair.bond===2 ? 'known' : 'unknown';
}
function groupLayout(ids) {
  if (ids.length<2) return null;
  const spots=[[25,18],[95,18]];
  if (ids.length===3) spots.push([60,72]);
  if (ids.length===4) spots.push([25,72],[95,72]);
  const edges=[];
  for(let j=1;j<ids.length;j++) for(let i=0;i<j;i++){
    const a=ids[i], b=ids[j], rel=state.pairs.find(p=>(p.a===a&&p.b===b)||(p.b===a&&p.a===b));
    edges.push({i,j,kind:linkKind(rel)});
  }
  return {spots,edges};
}
// Plain pixel lines. A dotted one means not acquainted yet.
function linkLine(from,to,kind) {
  const [x,y]=from, dx=to[0]-x,dy=to[1]-y;
  const steps=Math.max(Math.abs(dx),Math.abs(dy)), u=dx/steps,v=dy/steps;
  const dark='#132632',colour=LINK_COLOURS[kind];
  const lo=dy ? 23 : 16, hi=steps-16;
  function mark(k,d,size,ink) {
    rect(Math.round(x+k*u-d*v)-size,Math.round(y+k*v+d*u)-size,2*size+1,2*size+1,ink);
  }
  for(const rim of [1,0]){
    const paint=rim?dark:colour;
    for(let k=lo;k<=hi;k++) {
      if(kind==='unknown' && (k-lo)%5>1) continue;
      mark(k,0,rim+(kind==='unknown'?0:1),paint);
    }
  }
}
function socialOverlay() {
  if (panelGroup.length<2 || visiting() || lift || toolsOpen || editing) return;
  const {spots,edges}=groupLayout(panelGroup);
  const l=WIDTH/2-126,t=5,w=120,h=spots.length===2?43:97;
  ctx.save();ctx.setTransform(2,0,0,2,0,0);
  ctx.imageSmoothingEnabled=false;
  rect(l+2,t,w-4,h,'#132e39df');rect(l,t+2,2,h-4,'#132e39df');rect(l+w-2,t+2,2,h-4,'#132e39df');
  rect(l+3,t,w-6,1,'#b4e4d9');
  for(const edge of edges) {
    const a=spots[edge.i], b=spots[edge.j];
    linkLine([l+a[0],t+a[1]],[l+b[0],t+b[1]],edge.kind);
  }
  ctx.font='bold 10px Isla, monospace';ctx.textAlign='center';ctx.textBaseline='alphabetic';
  const speaker=state.people[watch.id].encounter?.speaker;
  spots.forEach(([x,y],k)=>{
    const id=panelGroup[k], p=state.people[id];
    x+=l;y+=t;
    rect(x-14,y-14,28,28,id===speaker?'#fff19c':'#355c69');
    rect(x-12,y-12,24,24,'#78aa7c');
    portrait(ctx,p,x-12,y-12,24);
    let name=p.name;
    const length=v=>ctx.measureText(v)?.width || v.length*6;
    if (length(name)>46) {
      while (name.length>1 && length(name+'…')>46) name=name.slice(0,-1);
      name+='…';
    }
    const half=Math.ceil(length(name)/2)+2;
    rect(x-half,y+13,2*half,11,'#142f3b');
    ctx.fillStyle='#fff4cb';ctx.fillText(name,x,y+22);
  });
  ctx.restore();
}

function draw() {
  checkLift();
  updateWatch();
  if (lift?.up && inside < 0 && lift.source==='pointer') scrollCarry(lift);
  drawScene();
  paintCarry();
  socialOverlay();
}
function drawScene() {
  visiblePeople.length = 0;
  speeches.length = placedSpeech.length = 0;
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.imageSmoothingEnabled = false;
  rect(0, 0, WIDTH, HEIGHT, '#17323f');
  const house = state.objects.find(o => o[0] === inside);
  if (!house && inside >= 0) leaveRoom();
  $('exitRoom').hidden = !house;
  if (house) return drawRoom(house);
  drawnRoom = -1;
  clampCam();
  ctx.setTransform(zoom, 0, 0, zoom, 0, 0);
  for (let ty = Math.floor(cam.y); ty < cam.y + viewH(); ty++)
    for (let tx = Math.floor(cam.x); tx < cam.x + viewW(); tx++)
      ground(tx, ty, (tx - cam.x) * T, (ty - cam.y) * T);
  const t = Math.max(0, Math.min(1, ((pausedAt ?? performance.now()) - tickedAt) / STEP));
  state.objects.map(o => ({ y: o[3] + itemOf(o[1])[5], paint: () => building(o) }))
    .concat(state.people.map((p, i) => ({ p, i, m: moves[i] })).filter(e => (!lift?.up || lift.i !== e.i) && !e.p.away && (e.p.inside < 0 || atDoor(e.i))).map(({ p, i, m }) => {
      if (atDoor(i)) {
        const x = (p.x - cam.x) * T;
        const y = (p.y - cam.y) * T - Math.round(22 * Math.max(0, t - 0.23) / 0.55);
        return { y: p.y + 1, paint: () => sprite(p, x, y, 'up', t > 0.23) };
      }
      // While pressed they stay exactly where the finger found them, then
      // finish the interrupted step instead of jumping to its end.
      const now = pausedAt ?? performance.now();
      const k = m.since === undefined ? t : Math.max(0, Math.min(1, (now - m.since) / 200));
      let x = m.fromX + (p.x - m.fromX) * k, y = m.fromY + (p.y - m.fromY) * k;
      const held = lift && !lift.up && lift.i === i;
      if (held) {
        m.still ??= { x, y };
        ({ x, y } = m.still);
      } else if (m.still) {
        ({ x: m.fromX, y: m.fromY } = m.still);
        ({ x, y } = m.still);
        m.since = now;
        delete m.still;
      }
      const striding = !held && k < 1 && (m.fromX !== p.x || m.fromY !== p.y);
      const facing = p.encounter && !striding ? talkFacing(i,id=>state.people[id]) : m.facing;
      const line = p.encounter ? encounterText(i) : '';
      const nod = p.encounter ? talkNod(i, (pausedAt ?? performance.now()) - tickedAt) : 0;
      return { y: y + 1.01, paint: () => {
        const left=(x-cam.x)*T, top=(y-cam.y)*T+nod;
        paintPerson(i,left,top,facing,striding);
        if (line) speakAt(line,p,left,top,zoom/2);
      }};
    }))
    .sort((a, b) => a.y - b.y).forEach(thing => thing.paint());
  if (mode === 'mirar') balloons().forEach(b => bubble(b.x, b.y, b.p));
  if (origin || plan) drawPlan();
  drawBadges(zoom / 2);
  drawSpeech(zoom / 2);
}

function button(parent, text, action, on, off, viewOnly = false) {
  const b = document.createElement('button');
  b.textContent = text; b.disabled = !!off; if (on) b.className = 'on';
  b.onclick = event => {
    action(event);
    if (viewOnly) return renderView();
    refresh(); save();
  };
  parent.append(b);
}
function leaveRoom() {
  for (const [i, a] of indoor) if (a.leaving) indoor.delete(i);
  drawnRoom = -1;
  inside = selected = -1;
  page = '';
}

function centerOn(p) {
  cam = { x: p.x - viewW() / 2, y: p.y - viewH() / 2 };
}
function goTo(i) {
  follow(i);
  const p = state.people[i];
  selected = i; mode = 'mirar';
  if (p.away) { inside = -1; say(`${p.name} está de viaje.`); }
  else if (p.inside >= 0) inside = p.inside;
  else { inside = -1; centerOn(p); }
}
// The corner has one place: the three buttons, or the tray that replaces them.
let toolsOpen = false, tray = null, category = null, listShown = '';
function show(open, what = null, group = null) {
  userInput();
  if (open) cancelLift();
  mapControl = false;
  resetPlan(); mode = 'mirar';
  toolsOpen = open; tray = what; category = group;
  $('tools').hidden = !open || !!what;
  $('menu').setAttribute('aria-label', open ? 'Volver' : 'Menú de la isla');
  $('menu').setAttribute('aria-expanded', String(open));
  list();
}
// One step back: materials, categories, the three buttons, closed.
function back() {
  if (plan || origin) { resetPlan(); draw(); return; }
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
function drawFace(parent, p, needsHelp = false) {
  parent.textContent = '';
  const [face, pen] = canvasOf(32);
  portrait(pen,p,0,0,32);
  if (needsHelp) exclaim(pen, 26, 14);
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
// Tray tools drawn pixel by pixel, never with font symbols.
function toolIcon(name) {
  const [c, pen] = canvasOf(16);
  pixels(pen, {
    mover: ['.......kk.......','......kkkk......','.....kkkkkk.....','.......kk.......','.......kk.......','..k....kk....k..','.kk....kk....kk.','kkkkkkkkkkkkkkkk','kkkkkkkkkkkkkkkk','.kk....kk....kk.','..k....kk....k..','.......kk.......','.......kk.......','.....kkkkkk.....','......kkkk......','.......kk.......'],
    borrar: ['................','.kk..........kk.','.kkk........kkk.','..kkk......kkk..','...kkk....kkk...','....kkk..kkk....','.....kkkkkk.....','......kkkk......','......kkkk......','.....kkkkkk.....','....kkk..kkk....','...kkk....kkk...','..kkk......kkk..','.kkk........kkk.','.kk..........kk.','................'],
    deshacer: ['................','................','....kk..........','...kkk..........','..kkkkkkkkk.....','.kkkkkkkkkkkk...','..kkkkkkkkkkkk..','...kkk.....kkk..','....kk......kk..','............kk..','............kk..','...........kkk..','.....kkkkkkkk...','.....kkkkkkk....','................','................']
  }[name], {k:'#253c42'});
  return c;
}
function list() {
  const key = JSON.stringify([tray, category, mode, item, selected, state.level, [...needers()], state.people.map(p => [p.name,p.look,p.face,p.group,p.outfit])]);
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
  if (tray === 'people') entry('Editar vecinos', editIcon(), () => { openEditor(); }, false, 'Editar');
  const waiting = needers();
  if (tray === 'people') state.people.forEach((p, i) => {
    const holder = document.createElement('b');
    drawFace(holder, p, waiting.has(i));
    entry(waiting.has(i) ? p.name + ' te necesita' : p.name, holder,
      () => { goTo(i); show(false); renderView(); }, false, p.name);
  });
  if (tray !== 'edit') return;
  const unlocked = ITEMS.map((it, i) => ({ it, i })).filter(e => e.it[1] <= state.level);
  if (category === null) {
    CATEGORIES.forEach(([name, has], n) => {
      const first = unlocked.find(e => has(e.it));
      if (first) entry(name, thumbnail(first.it), () => { show(true, 'edit', n); }, false, name);
    });
    entry('Mover', toolIcon('mover'), () => { resetPlan(); mode = mode === 'mover' ? 'mirar' : 'mover'; list(); if (mode === 'mover') say('Elige qué quieres mover.'); }, mode === 'mover', 'Mover');
    entry('Borrar', toolIcon('borrar'), () => { resetPlan(); mode = mode === 'borrar' ? 'mirar' : 'borrar'; list(); }, mode === 'borrar', 'Borrar');
    entry('Deshacer', toolIcon('deshacer'), undoEdit, false, 'Deshacer');
  } else unlocked.filter(e => CATEGORIES[category][1](e.it)).forEach(({ it, i }) =>
    entry(it[0], thumbnail(it), () => { resetPlan(); mode = 'construir'; item = i; say(it[0]); list(); }, mode === 'construir' && item === i, it[0]));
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
// The resident gallery is separate from a visit. The simulation is paused
// for the entire transaction. Nothing below mutates the live character.
let editing = null;
const PROFILE_TABS = ['Datos','Apariencia','Carácter','Romance'];
const TRAITS = ['Movimiento','Habla','Expresión','Decisión'];
const GENDERS = ['Femenino','Masculino','No binario'];
const MEMBERS_PER_PAGE = 3;
function residentPortrait(canvas, p) {
  const pen = canvas.getContext('2d'), image = sheetOf(p);
  pen.imageSmoothingEnabled = false;
  pen.clearRect(0,0,16,32);
  if (image) pen.drawImage(image,18*16,32,16,32,0,0,16,32);
  else tinyPreview(pen,p);
}
function galleryPage(step=0) {
  const total = Math.ceil(state.people.length / MEMBERS_PER_PAGE) || 1;
  const n = editing.index = (editing.index + step + total) % total;
  const list = $('residents');
  list.textContent = '';
  $('galleryPage').textContent = (n+1)+' / '+total;
  $('prevGallery').hidden = $('nextGallery').hidden = total===1;
  const start = n*MEMBERS_PER_PAGE;
  state.people.slice(start,start+MEMBERS_PER_PAGE).forEach((p,k)=>{
    const b = node('button'), c = node('canvas');
    c.width=16; c.height=32;
    residentPortrait(c,p);
    const sky=node('span'); sky.className='islandPortrait'; sky.append(c);
    const birth = p.birthDate ? dateParts(p.birthDate) : null;
    const birthday = birth ? ' · '+birth.day+' '+MONTHS[birth.month-1].slice(0,3).toLowerCase() : '';
    b.append(sky,node('b',p.name),node('small',yearsText(p.age ?? 20)+birthday));
    b.onclick=()=>openEditor(start+k);
    list.append(b);
  });
  focusControl(list.children[0]);
}
function openEditor(id=-1) {
  const index = id < 0 ? (editing?.index || 0) : Math.floor(id/MEMBERS_PER_PAGE);
  if (!editing) { show(false); selected=-1; }
  const p=state.people[id];
  if (id>=0 && !p) return;
  $('editor').hidden = false;
  $('gallery').hidden = !!p;
  $('profileForm').hidden = !p;
  $('editMessage').textContent = '';
  if (!p) {
    editing = {id:-1,index};
    galleryPage();
  } else {
    editing = { id, index, tab:0, birth:dateParts(p.birthDate || defaultBirth()), gender:p.gender ?? 0,
      openTo:p.openTo ?? 0, traits:[...(p.traits || [4,4,4,4])],
      face:[...appearance(p)] };
    $('newName').value = p.name;
    $('profileTabs').textContent = '';
    PROFILE_TABS.forEach((label,i)=>{
      const b=node('button',label);
      b.onclick=()=>profileTab(i);
      $('profileTabs').append(b);
    });
    profileTab(0);
    focusControl($('profileTabs').children[0]);
  }
  renderView();
}
function exitProfile() {
  if (editing.id >= 0) {
    const from = editing.id % MEMBERS_PER_PAGE;
    openEditor();
    focusControl($('residents').children[from]);
  } else {
    editing=null; $('editor').hidden=true;
    show(true,'people'); renderView();
    focusControl(focusables('#list')[0]);
  }
}
function updateDoll() {
  const p=state.people[editing.id];
  residentPortrait($('preview'),{...p,face:editing.face});
  $('draftName').textContent=$('newName').value.trim() || p.name;
  const age=api.isla_age(dateNumber(editing.birth));
  $('draftAge').textContent=age<0 || age>120 ? 'Revisa la fecha' : yearsText(age);
}
function profileTab(index) {
  const draft=editing;
  draft.tab=index;
  $('editMessage').textContent='';
  Array.from($('profileTabs').children).forEach((b,i)=>{
    b.className=i===index ? 'on' : '';
    b.setAttribute('aria-pressed',String(i===index));
  });
  $('nameLine').hidden=index!==0;
  const fields=$('editFields'); fields.textContent='';
  // Both touch arrows and the D-pad use the same step and keep focus.
  const stepper = (label, target, key, low, limit, describe, changed) => {
    const row=node('div'), title=node('b',label), value=node('output');
    row.className='fieldStep';
    const showValue=()=>{value.textContent=describe(target[key]);};
    const arrow=dir=>{
      const b=node('button');
      b.setAttribute('aria-label', label + (dir<0?' anterior':' siguiente'));
      b.className=dir<0?'arrowLeft':'arrowRight';
      b.onclick=()=>{
        const high=typeof limit==='function'?limit():limit;
        const v=target[key]+dir;
        target[key]=v>high ? low : v<low ? high : v;
        changed?.();
        showValue();
        if (target===draft.face || target===draft.birth) updateDoll();
        if (target===draft.birth) $('editMessage').textContent='';
      };
      return b;
    };
    showValue(); row.append(title,arrow(-1),value,arrow(1)); fields.append(row);
    return showValue;
  };
  if (index===0) {
    const birth=draft.birth, year=Math.floor(syncCalendar()/10000);
    const day=stepper('Día de nacimiento',birth,'day',1,()=>monthDays(birth),v=>v);
    const clampDay=()=>{birth.day=Math.min(birth.day,monthDays(birth)); day();};
    stepper('Mes',birth,'month',1,12,v=>MONTHS[v-1],clampDay);
    stepper('Año',birth,'year',Math.min(birth.year,year-121),year,String,clampDay);
    stepper('Género',draft,'gender',0,2,v=>GENDERS[v]);
  } else if (index===1) {
    const f=draft.face;
    const [skins,eyes,cuts]=setOptions(f);
    const counter=n=>v=>(v+1)+' / '+n;
    stepper('Piel',f,0,0,skins-1,counter(skins));
    stepper('Ojos',f,1,0,eyes-1,counter(eyes));
    const colours=()=>setOptions(f)[3];
    const tone=()=>{f[3]=Math.min(f[3],hairTones(f[2])-1);showTone();};
    stepper('Peinado',f,2,0,cuts-1,counter(cuts),tone);
    const showTone=stepper('Tono de pelo',f,3,0,()=>colours()-1,v=>counter(colours())(v));
  } else if (index===2) {
    TRAITS.forEach((name,i)=>stepper(name,draft.traits,i,1,8,v=>v+' / 8'));
  } else {
    fields.append(node('strong','¿Quién le atrae?'));
    ['Mujeres','Hombres','Personas no binarias'].forEach((label,i)=>{
      const b=node('button',label), bit=1<<i;
      const mark=()=>{
        const on=!!(draft.openTo & bit);
        b.className='romanceChoice'+(on?' on':'');
        b.setAttribute('aria-pressed',String(on));
      };
      b.onclick=()=>{draft.openTo^=bit; mark();};
      mark(); fields.append(b);
    });
    fields.append(node('small','Sin marcar: sin interés romántico.'));
  }
  updateDoll();
}
$('prevGallery').onclick=()=>galleryPage(-1);
$('nextGallery').onclick=()=>galleryPage(1);
$('newName').oninput=updateDoll;
$('closeGallery').onclick=$('cancelEdit').onclick=exitProfile;
$('applyEdit').onclick=()=>{
  const d=editing, name=$('newName').value.trim();
  if (!d || d.id<0) return;
  if (!name || /[\r\n]/.test(name)) {profileTab(0);$('editMessage').textContent='Escribe un nombre.';return;}
  syncCalendar();
  const birth=dateNumber(d.birth), age=api.isla_age(birth);
  if (age<0 || age>120) {profileTab(0);$('editMessage').textContent='Revisa la fecha.';return;}
  const values=[...d.traits,d.gender,d.openTo,birth,...d.face];
  write(name+'\n'+values.join(' '));
  if (!api.isla_profile(d.id)) { $('editMessage').textContent='Revisa los datos.';return; }
  refresh();
  const ok=save();
  exitProfile();
  $('editMessage').textContent=ok?'Cambios guardados':'Sin espacio para guardar';
};


$('menu').onclick = () => { if (toolsOpen) back(); else show(true); renderView(); };
$('who').onclick = () => show(true, 'people');
$('list').onwheel = e => { e.preventDefault(); $('list').scrollLeft += e.deltaY || e.deltaX; };
$('store').onclick = () => {
  if (save()) { say('Partida guardada.'); show(false); }
  else say('No se pudo guardar. Revisa el espacio del navegador y vuelve a intentar.');
};
$('exitRoom').onclick = () => { userInput(true); leaveRoom(); show(false); renderView(); };
$('hud').onclick = () => { show(false); $('journal').hidden = false; };
$('closeBook').onclick = () => { $('journal').hidden = true; };
$('pencil').onclick = () => { leaveRoom(); show(true, 'edit'); renderView(); };
function thought(p) {
  // In the room on screen, the card says what is written over their head.
  const here = p.inside >= 0 && p.inside === inside && indoor.get(state.people.indexOf(p));
  if (here && here.room === inside && here.line) return here.line;
  if (p.away) return '¡Cuánto tendré que contar cuando vuelva!';
  if (p.encounter) return 'Estaba en plena charla.';
  if (p.worried) return 'Algo me preocupa… ¿Tienes un minuto?';
  if (p.hunger >= 60) return 'Me está sonando la barriga…';
  if (p.happiness < 40 && !heard.has(companyKey(state.people.indexOf(p)))) return 'Me vendría bien un poco de compañía…';
  if (night()) return 'Ya me está dando sueño.';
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
let shown = '', cardFor = -1, page = '', pausedAt = null;
const WARDROBE = ['Inicial', 'Cielo', 'Arena', 'Coral', 'Bosque'];
const GIFTS = [...WARDROBE.slice(1), 'Maceta', 'Recuerdo'];
const visiting = () => !!state?.people[selected] && mode === 'mirar' && tray !== 'edit' && !editing;

// A sold-out item disappears under the pointer. A new button can receive
// the second click with detail=1, so keep the last press across redraws.
let lastItemPress = null;
function switchPage(next = '') {
  lastItemPress = null;
  page = next;
  feedback('');
  $('pickList').scrollTop = 0;
}
function closeVisit() {
  follow(selected);
  selected = -1; switchPage(); renderView();
}

// Display time only: no world tick and no movement of the real actor.
// A separate camera. Reuse the world renderer, never take a screenshot of the
// HUD, move a real character, or change the player's camera to set up a visit.
const VISIT_W = 304, VISIT_H = 320;
let backdrop = '', idlePose = '', iconsReady = false;
function visitPlace(p) {
  if (p.away) return {type:'trip'};
  const house = p.inside >= 0 && state.objects.find(o=>o[0] === p.inside);
  if (house) {
    const a = indoor.get(selected);
    return {type:'room',kind:house[1],id:house[0],focus:a?.room===p.inside ? a.x+16 : 240};
  }
  return {type:'map',x:p.x,y:p.y};
}
function visitBackground(p) {
  const place = visitPlace(p);
  const key = JSON.stringify([selected,place,state.w,state.h]);
  if (backdrop === key) return;
  const c = $('scenery').getContext('2d'), old = ctx;
  c.save();
  try {
    ctx = c;
    c.imageSmoothingEnabled = false;
    c.setTransform(1,0,0,1,0,0);
    if (place.type === 'room') {
      // Crop in room coordinates (480 × 320), then scale the entire view,
      // including the offset. Applying the zoom only to the offset exposes
      // the edge of the canvas on the resident's right.
      const scale = 2, span = VISIT_W / scale;
      const left = Math.max(0, Math.min(480 - span, Math.round(place.focus - span / 2)));
      c.setTransform(scale,0,0,scale,-scale * left,0);
      roomSurface(place.kind);
    } else if (place.type === 'trip') {
      for (let y=0; y<10; ++y) for (let x=0; x<10; ++x)
        ocean(-6-x,-y-6,x*T,y*T);
    } else {
      // Keep the real tile under their feet. A foreground tree must never
      // cover the face; draw context, not neighbours, UI, or thought markers.
      const ox=place.x-4.25, oy=place.y-6.5;
      for (let y=Math.floor(oy); y<oy+VISIT_H/T; ++y)
        for (let x=Math.floor(ox); x<ox+VISIT_W/T; ++x)
          ground(x,y,(x-ox)*T,(y-oy)*T);
      state.objects.slice().sort((a,b) => a[3]+itemOf(a[1])[5]-b[3]-itemOf(b[1])[5])
        .forEach(o => {
          const it = itemOf(o[1]), y = o[3]+it[5];
          if (o[2]>ox+10 || o[2]+it[4]<ox || y<oy || o[3]>oy+12) return;
          if (y>place.y+1 && o[2]<=place.x+1 && o[2]+it[4]>place.x-1) return;
          building(o,{x:ox,y:oy});
        });
    }
    // A quiet pool of warm light behind the visitor; keep the pixel edges.
    c.setTransform(1,0,0,1,0,0);
    for (let y=0;y<7;y++) {
      c.fillStyle='rgba(255,245,197,'+(7-y)*.032+')';
      c.fillRect(0,y*18,VISIT_W,18);
    }
    if (night()) { c.fillStyle='#23265333'; c.fillRect(0,0,VISIT_W,VISIT_H); }
    $('place').textContent = place.type==='room' ? itemOf(place.kind)[0] :
      place.type==='trip' ? 'De viaje' : ['Pradera','Camino','Orilla','Playa'][islandTile(p.x,p.y)];
    backdrop = key;
  } finally { c.restore(); ctx = old; }
}

function drawVisitor() {
  const p = state.people[selected];
  if (!p) return;
  visitBackground(p);
  const c = $('fullBody').getContext('2d');
  const sheet = sheetOf(p);
  const frame=idleFrame();
  const pose=[selected,p.look,p.outfit,JSON.stringify(p.face),!!sheet,frame].join('/');
  if (pose === idlePose) return;
  idlePose = pose;
  c.imageSmoothingEnabled = false;
  c.clearRect(0, 0, 160, 208);
  c.fillStyle = '#18333959';
  for (const [x, y, w] of [[36,185,88],[26,188,108],[30,193,100],[44,197,72]])
    c.fillRect(x,y,w,4);
  if (sheet) {
    // Exactly six screen pixels for each source pixel at 480 x 320.
    c.drawImage(sheet, (18+frame)*16, 32, 16, 32, 32, 0, 96, 192);
  } else {
    const previous = ctx;
    ctx = c;
    try { ctx.save(); ctx.translate(0,frame===2||frame===3?-4:0); ctx.scale(4,4); sprite(p,4,16,'down',false); ctx.restore(); }
    finally { ctx = previous; }
  }
}
const level = (value, words) => words[value < 35 ? 0 : value < 65 ? 1 : 2];
const heard = new Set();
const issueKey=x=>Math.floor(state.hour/24)+':'+x.a+':'+x.b;
const companyKey=i=>Math.floor(state.hour/24)+':alone:'+i;
// Only advertise requests that can be answered. A fight heard today is
// still a fight in the simulation, but cannot hide the next request.
function pendingPair(x) {
  const here=i=>state.people[i] && !state.people[i].away;
  if (!here(x.a) || !here(x.b)) return null;
  if (x.confess===x.a || x.confess===x.b) return {kind:'confession', who:x.confess, pair:x};
  if (x.breakup) return {kind:'breakup', who:x.a, pair:x};
  if (x.fight && !x.mediate && !heard.has(issueKey(x))) return {kind:'fight', who:x.a, pair:x};
  return null;
}
function personalNotice(p,i) {
  if (!p || p.away) return null;
  if (p.worried) return {kind:'worry', who:i};
  if (p.happiness<40 && !heard.has(companyKey(i))) return {kind:'company', who:i};
  return null;
}
function noticeFor(i) {
  for (const x of state.pairs) {
    if (x.a!==i && x.b!==i) continue;
    const next=pendingPair(x);
    if (next && (next.who===i || next.kind==='fight')) return next;
  }
  return personalNotice(state.people[i],i);
}
function needers() {
  const who = new Set();
  for (const x of state.pairs) {
    const next=pendingPair(x);
    if (next) who.add(next.who);
  }
  state.people.forEach((p,i) => { if (personalNotice(p,i)) who.add(i); });
  return who;
}
const needsYou = () => needers().values().next().value ?? -1;
// A pixel "!" whose bottom centre is at x, y.
function exclaim(c, x, y) {
  const box = (dx, dy, w, h, colour) => { c.fillStyle = colour; c.fillRect(x + dx, y + dy, w, h); };
  box(-5, -13, 10, 13, '#253444');
  box(-4, -12, 8, 11, '#ffd842');
  box(-1, -11, 2, 6, '#a3262b');
  box(-1, -4, 2, 2, '#a3262b');
}
// Same size at every zoom, over the head of whoever was just painted.
const badges = [];
function drawBadges(scale) {
  badges.length = 0;
  const who = needers();
  if (!who.size || mode !== 'mirar') return;
  ctx.setTransform(2, 0, 0, 2, 0, 0);
  for (const v of visiblePeople) {
    if (!who.has(v.i)) continue;
    const head = v.top + (v.bottom - v.top > T ? 10 : 3);
    const x = Math.round((v.x + T / 2) * scale), y = Math.max(13, Math.round(head * scale) - 1);
    if (x < 0 || x > 480 || (v.bottom * scale) < 0 || y > 320) continue;
    badges.push({ i: v.i, x, y });
  }
  // Roof portraits identify occupants, not requests for help.
  for (const b of badges) exclaim(ctx, b.x, b.y);
}
// Rebuilt only when what it shows changes, so taps are not lost.
// Compact pixel icons. All symbols use integer canvas coordinates; no emoji fonts.
function pixels(c, grid, colours, top=0) {
  grid.forEach((line,y) => {
    for (let x=0;x<line.length;x++) {
      const colour=colours[line[x]];
      if (colour) {c.fillStyle=colour; c.fillRect(x,top+y,1,1);}
    }
  });
}
function visitIcons() {
  const colours={k:'#24383c',r:'#df5f4c',l:'#ff9260',y:'#ffca52',t:'#2e9a88',w:'#fffcea'};
  pixels($('giftPic').getContext('2d'),[
    '...kkk....kkk...','..kllrk..kllrk..','..klwlrkkrwlrk..','..krrrkkkkrrrk..',
    '.kkkkkkkkkkkkkk.','.kyyyykllkyyyyk.','.kyyyyklrkyyyyk.','.kkkkkkkkkkkkkk.',
    '..kwwyklrkyywk..','..kwwwklrkyywk..','..kwwwklrkyywk..','..kwwwklrkyywk..',
    '..kyyykrrkyyyk..','..kkkkkkkkkkkk..'],colours,1);
  pixels($('listPic').getContext('2d'),[
    '.....kkkkkk.....','..kkktyyyytkkk..','..ktkkyyyykkwk..','..ktwkkkkkkwwk..',
    '..ktwwwwwwwwwk..','..ktwttwkkkkwk..','..ktwwwwwwwwwk..','..ktwttwkkkkwk..',
    '..ktwwwwwwwwwk..','..ktwttwkkkkwk..','..ktwwwwwwwwwk..','..ktwwwwwwwwwk..',
    '..kttttttttttk..','..kkkkkkkkkkkk..'],colours,1);
}
function paintStomach(value) {
  const c=$('stomach').getContext('2d');
  c.clearRect(0,0,20,20);
  const shape=['......###...........','......#o#...........','......#o#..####.....',
    '......#o###oooo##...','......#oooooooooo#..','.......##ooooooooo#.','........#ooooooooo#.',
    '.........#oooooooo#.','.........#oooooooo#.','........#ooooooooo#.','.....###ooooooooo#..',
    '...##oooooooooooo#..','..#ooooo##oooooo#...','..#oo###..######....','..#oo#..............',
    '..####..............'];
  shape.forEach((line,y)=>pixels(c,[line],{'#':'#263e41',o:y>=16-Math.ceil(value*16/100)?'#fa895c':'#fffdf1'},2+y));
  $('fill').style.width=value+'%';
  $('fullness').setAttribute('aria-valuenow',String(value));
  $('percent').textContent=value+'%';
}
const foodArt = [
  ['...wwww...','..wwwwww..','.wwwwwwww.','ktkkkkkktk','.tttwwttt.','..tttttt..','...kkkk...'],
  ['..w..w.w..','...w..w...','.kkkkkkkk.','kyyryygryk','krrrrrrrrk','.krrwwrrk.','..kkkkkk..'],
  ['..bbbbbb..','.bwwwwwwb.','bwwwwwwwwb','bbwwwwwwbb','.bwwwwwwb.','.bwwwwwwb.','.bbbbbbbb.'],
  ['.....ggg..','....bg....','..rrbrrr..','.rwrrrrrr.','.rrrrrrrr.','.rrrrrrrr.','..rrr.rr..'],
  ['.bbbbbbbb.','.byyyyyyb.','..ryyryy..','..yyygry..','...yrgy...','...yyy....','....y.....'],
  ['.gg..gggg.','ggwrggwggr','.rggrgggg.','wwwwwwwwww','.tttttttt.','..ttwwtt..','...kkkk...'],
  ['...pppp...','..pwpppp..','..pppppp..','.wwwwwwww.','..bbybyb..','...bybb...','....bb....'],
  ['.....tt...', '..ttttt..t','.twttttttt','twkwtttttt','.wwwttt..t','..tttt....'],
  ['....bbbb..','...byyyyb.','..byyybyyb','..byyyybb.','.bbbbb....','ww........','ww........'],
  ['..yyyyyyy.','.yyryggyy.','yygryryryy','wwwwwwwwww','.tttttttt.','..ttwwtt..','...kkkk...'],
  ['......yy..','....yyyyy.','..yyybbyy.','.yyyyyyyyy','.ybyyyybby','.yyyyyyyyy','.bbbyyyyyb'],
  ['.....gr...','....wrw...','...wwwww..','..wpppppw.','.wwwwwwwww','.ppppppppp','.yyyyyyyyy']
];
function foodIcon(food) {
  const [canvas,c]=canvasOf(12);
  const palette={r:'#c84944',p:'#ef86a2',w:'#fff9ec',y:'#ffbc40',b:'#ac592c',k:'#313f40',t:'#289998',g:'#469354'};
  const rows = food < 0 ? ['..kkkkkk..','.kk....kk.','......kk..','....kkk...','....kk....','..........','....kk....'] :
    foodArt[food] || ['....kk....','...kyyk...','..kkwwkk..','.kwwwwwwk.','ktkkkkkktk','.tttttttt.','..kkkkkk..'];
  for (const [x,y] of [[0,2],[2,2],[1,1],[1,3],[1,2]]) {
    c.save(); c.translate(x,y);
    pixels(c,rows,x===1 && y===2 ? palette : Object.fromEntries(Object.keys(palette).map(k=>[k,food<0?'#f9dca2':'#443a3a'])));
    c.restore();
  }
  return canvas;
}
// The garment alone, cut to its own edges so it fills the little picture.
function drawTrimmed(c, layer) {
  const [frame, pen] = canvasOf(32);
  pen.drawImage(layer, 18*16, 32, 16, 32, 0, 0, 16, 32);
  const data = pen.getImageData(0, 0, 16, 32).data;
  let left = 16, top = 32, right = 0, bottom = 0;
  for (let y=0; y<32; y++) for (let x=0; x<16; x++) if (data[(y*16+x)*4+3]) {
    left = Math.min(left,x); top = Math.min(top,y); right = Math.max(right,x+1); bottom = Math.max(bottom,y+1);
  }
  if (right <= left) return;
  const w = right-left, h = bottom-top, scale = 16/Math.max(w,h);
  c.imageSmoothingEnabled = false;
  c.drawImage(frame, left, top, w, h, (16-w*scale)/2, (16-h*scale)/2, w*scale, h*scale);
}
function outfitIcon(id) {
  const [canvas,c]=canvasOf(16);
  const layer=art['outfit'+id];
  if (layer) drawTrimmed(c, layer);
  else pixels(c,['....kk....kk....','...kcckkkkcck...','..kccccccccccck.','.kcccccccccccck.','.kcckcccccckcck.','..kk.kcccck.kk..','.....kcccck.....','.....kcccck.....','.....kcccck.....','.....kkkkkk.....'],
    {k:'#24383c',c:shirt({outfit:id})},3);
  return canvas;
}
// Gifts that are not clothes: a flower pot and a framed keepsake.
function objectIcon(id) {
  const [canvas,c]=canvasOf(16);
  pixels(c, id === 0 ?
    ['.....rr..rr.....','....ryyrryyr....','.....rr..rr.....','......g..g......','...gg.g..g.gg...','....gggggggg....','.......gg.......','..kkkkkkkkkkkk..','..koooooooooook.','...kkkkkkkkkkk..','....kooooooook..','....kooooooook..','.....kkkkkkkk...'] :
    ['................','.kkkkkkkkkkkkkk.','.kyyyyyyyyyyyyk.','.kybbbbbbbbbbyk.','.kybbbbwwbbbbyk.','.kybbbbwwbbbbyk.','.kybbbbbbbggbyk.','.kybbggbbggggyk.','.kybggggggggbyk.','.kyyyyyyyyyyyyk.','.kkkkkkkkkkkkkk.'],
    {k:'#24383c',r:'#df5f4c',y:'#ffca52',g:'#469354',o:'#c9733f',b:'#8fd0e8',w:'#fffcea'}, 2);
  return canvas;
}
function node(tag, content) {
  const el = document.createElement(tag);
  if (content !== undefined) el.textContent = content;
  return el;
}
function showProfile(p) {
  $('cardName').textContent = p.name;
  $('nature').textContent = GROUPS[p.group][0]+' · '+level(p.happiness,['Desanimado','Bien','Feliz']);
  paintStomach(100-p.hunger);
  const foods=FOODS.concat(state.recipes), favorites=$('favorites');
  favorites.textContent='';
  for(let i=0; i<3; i++) {
    const food=p.favorites?.[i] ?? -1, name=foods[food];
    const cell=node('div');
    cell.title=name || 'Dale comidas para descubrir qué le gusta';
    cell.append(foodIcon(name?food:-1),node('span',name || '?'));
    favorites.append(cell);
  }
  const bonds=$('bonds');
  bonds.textContent='';
  // The core supplies the IDs, sorted by this neighbour's own friendship.
  for(let i=0; i<3; i++) {
    const other = p.closest?.[i] ?? -1;
    const friend=state.people[other], row=node('div');
    const pair=state.pairs.find(x=>(x.a===selected && x.b===other)||(x.a===other && x.b===selected));
    if (friend && pair) {
      const data=node('span'), title=node('b',friend.name);
      const relation = pair.fight ? 'En conflicto' : BONDS[pair.bond];
      data.append(title,node('small',relation));
      drawFace(row,friend);
      row.append(data);
    } else {
      row.className='pending';
      row.textContent = i ? '—' : 'Por conocer';
    }
    bonds.append(row);
  }
}

function backVisit() {
  if (!page) return closeVisit();
  switchPage(page.startsWith('Regalar ') ? 'Regalar' :
    ['Comida','Vestimenta','Objeto'].includes(page) ? 'Acciones' : '');
  renderView();
}
$('giftBtn').onclick = () => { switchPage('Regalar'); renderView(); };
$('actionsBtn').onclick = () => { switchPage('Acciones'); renderView(); };
function feedback(text) {
  $('reply').textContent = text;
  $('reply').hidden = !text;
}
function mealReaction(id,food) {
  const n=state.people[id];
  const score=n.reactions?.[food] ?? 0;
  const reaction = score===2 ? '¡Me encanta! Es de mis favoritos.' : score===1 ? '¡Qué rico! Me gustó.' :
    score===-2 ? '¡Uf! Detesto ese sabor.' : score<0 ? 'Creo que prefiero otra cosa…' : '¡Gracias por la comida!';
  return reaction + ' Saciedad: ' + (100-n.hunger) + '%.';
}

function panel() {
  const p = state.people[selected];
  const open = visiting();
  const holdTime = open || !!editing; // Pause even while picking a resident.
  if (holdTime && pausedAt === null) pausedAt = performance.now();
  if (!holdTime && pausedAt !== null) {
    const elapsed = performance.now() - pausedAt;
    tickedAt += elapsed; drawnAt += elapsed;
    pausedAt = null;
  }
  if (cardFor !== selected) {
    cardFor = selected;
    switchPage(open && needers().has(selected) ? 'Aviso' : '');
    // Decide only when entering: going back must not reopen the same alert.
  }
  const notice=page==='Aviso' ? noticeFor(selected) : null;
  const key = JSON.stringify([open, selected, page, notice, p && [
    p.favorites, p.closest, p.tasted, p.hunger, p.happiness, p.snacks, p.group, p.outfit, p.wardrobe, thought(p), p.worried, p.away
  ], state.pantry, state.gifts, state.pairs, state.recipes, state.people.map(x => [x.name, x.look, x.face, x.outfit, x.away > 0])]);
  if (key === shown) return;
  shown = key;
  $('card').hidden = !open;
  $('game').className = open ? 'inVisit' : '';
  $('cardClose').setAttribute('aria-label', page ? 'Volver al vecino' : inside >= 0 ? 'Volver al interior' : 'Volver a la isla');
  $('choices').textContent = '';
  if (!open) { backdrop = ''; return; }
  if (!iconsReady) { visitIcons(); iconsReady = true; }
  drawVisitor();
  showProfile(p);
  $('thought').textContent = thought(p);
  $('thought').hidden = !$('thought').textContent;
  $('summary').hidden = !!page;
  $('drawer').hidden = !page;
  $('drawerTitle').textContent = page;
  $('visitActions').hidden = !!page || !!p.away;
  $('cardClose').dataset.icon = page ? 'back' : 'close';
  const act = (text, action, viewOnly) => button($('social'), text, action, false, false, viewOnly);
  const row = $('choices');
  $('social').textContent = '';
  const option = (name, action, on = false, disabled = false) =>
    button(row, name, action, on, disabled, true);
  const itemOption = (name, action) => option(name, event => {
    const now = performance.now(), prev = lastItemPress;
    const x = event?.clientX ?? 0, y = event?.clientY ?? 0;
    if (prev && Math.hypot(x-prev.x,y-prev.y) <= 12 && (event?.detail > 1 || now - prev.at < 400)) return;
    lastItemPress = {at:now, x, y};
    action();
  });
  const use = (ok, message, failure) => {
    if (!ok) return feedback(failure);
    refresh(); save(); feedback(typeof message === 'function' ? message() : message);
  };
  if (p.away || !page) return;
  if (page === 'Respuesta') {
    $('drawerTitle').textContent='Te escucho';
    option('Volver al juego',closeVisit);
    return;
  }
  option('‹ Volver', backVisit);
  const withIcon = picture => row.children[row.children.length-1].append(picture);
  const menuFoods = FOODS.concat(state.recipes);
  const snacks = (p.snacks || []).filter(id=>id>=0);
  const dishIcon = id => {
    const b = row.children[row.children.length-1];
    // Keep one flex column for the whole title, even with a known reaction.
    if (p.tasted & (1 << id)) {
      const label = ['Detesta','No le gusta','Neutral','Le gusta','Le encanta'][p.reactions[id]+2];
      const title = node('span', b.textContent);
      title.append(node('br'), node('small', label));
      b.textContent = '';
      b.append(title);
    }
    b.append(foodIcon(id));
  };
  const food = (gift=false) => menuFoods.forEach((name, id) => {
    const qty = state.pantry[id];
    if (!(qty > 0)) return;
    itemOption(name + ' ×' + qty, () => gift
      ? use(api.isla_gift_food(selected,id), 'Lo guardará para cuando tenga hambre.', 'No hay espacio para más comida.')
      : use(api.isla_feed(selected, id), () => mealReaction(selected,id), 'Ya comió suficiente hoy.'));
    dishIcon(id);
  });
  // Gift numbers follow the core: new outfits first, then the objects.
  const give = (id, name, message, picture) => {
    const qty = state.gifts[id];
    if (!qty) return;
    itemOption(name + ' ×' + qty, () => use(api.isla_give(selected, id), message, 'No necesita este regalo ahora.'));
    withIcon(picture);
  };
  const newClothes = () => WARDROBE.slice(1).forEach((name, id) => {
    if (!(p.wardrobe & (1 << (id + 1)))) give(id, name, name + ' ya está en Vestimenta.', outfitIcon(id + 1));
  });
  if (page === 'Aviso') return eventButtons(p, notice, act);
  if (page === 'Acciones') {
    option('Comida', () => switchPage('Comida'));
    option('Vestimenta', () => switchPage('Vestimenta'));
    option('Objeto', () => switchPage('Objeto'));
    return;
  }
  if (page === 'Comida') {
    if (snacks.length) {
      const first=snacks[0];
      itemOption('Servir '+menuFoods[first]+' · suyo', () =>
        use(api.isla_eat_gift(selected), () => mealReaction(selected,first), 'Ya comió suficiente hoy.'));
      dishIcon(first);
    }
    food();
  }
  else if (page === 'Vestimenta') {
    WARDROBE.forEach((name, id) => {
      if (!(p.wardrobe & (1 << id))) return;
      option(name, () => use(api.isla_wear(selected, id), 'Ahora lleva ' + name + '.', 'No disponible.'),
        p.outfit === id, p.outfit === id);
      withIcon(outfitIcon(id));
    });
  } else if (page === 'Objeto') GIFTS.slice(WARDROBE.length - 1).forEach((name, i) =>
    give(WARDROBE.length - 1 + i, name, '¡Le alegraste el día!', objectIcon(i)));
  else if (page === 'Regalar') {
    option('Vestimenta', () => switchPage('Regalar ropa'));
    withIcon(outfitIcon(1));
    option('Comida', () => switchPage('Regalar comida'));
    withIcon(foodIcon(0));
    return;
  } else if (page === 'Regalar ropa') newClothes();
  else if (page === 'Regalar comida') {
    const capacity=p.snacks?.length || 3;
    $('drawerTitle').textContent='Comida · '+snacks.length+'/'+capacity;
    if (snacks.length===capacity) return feedback('Ya tiene la despensa llena.');
    food(true);
  }
  if (row.children.length === 1) feedback('No hay más artículos disponibles hoy.');
}
// Worries and quarrels are answered only when a neighbour asks for help.
// The player can offer company, not choose a friend or clear a quarrel.
function eventButtons(p, notice, act) {
  const id=selected;
  const ask=text=>{ $('thought').textContent=text; $('thought').hidden=false; };
  // A notice may have expired when returning to the card. Don't offer
  // a relationship action for a request the simulation no longer has.
  if (!notice) {
    ask('Ya me siento mejor. Gracias por venir.');
    act('¿Qué te apetece hacer?',()=>switchPage('Acciones'),true);
    act('Hasta luego.',closeVisit,true);
    return;
  }
  const {kind, pair}=notice;
  const other=pair && (pair.a===id ? pair.b : pair.a);
  if (kind==='confession') {
    ask('Me gusta '+state.people[other].name+'. ¿Le cuento cómo me siento?');
    act('Cuéntale cómo te sientes.',()=>api.isla_confession(id,other,1));
    act('Mejor espera un poco.',()=>api.isla_confession(id,other,0));
    return;
  }
  if (kind==='breakup') {
    ask('No sé si seguir con '+state.people[other].name+'. ¿Qué opinas?');
    act('¿Y si hablan un rato?',()=>api.isla_breakup(pair.a,pair.b,1));
    act('Tómate tu tiempo.',()=>api.isla_breakup(pair.a,pair.b,0));
    return;
  }
  const worry=kind==='worry', fight=kind==='fight';
  ask(fight ? 'Discutí con '+state.people[other].name+'. ¿Crees que podríamos hablar?'
    : worry ? 'Algo me preocupa… ¿Tienes un minuto?' : 'Me siento sin compañía. ¿Me presentas a alguien?');
  const answer=yes=>{
    if (fight) {
      heard.add(issueKey(pair));
      // Only the promise is recorded: they still have to meet and talk it out.
      if (yes) { api.isla_mediate(id,other); refresh(); save(); }
    }
    else {
      heard.add(companyKey(id));
      if (worry) {
        api.isla_worry(id); // Listening can lift spirits, never edit a bond.
        refresh(); save();
      }
    }
    switchPage('Respuesta');
    renderView();
    $('thought').textContent=yes ? '¡Gracias por escucharme!' : 'Está bien, gracias por escucharme.';
    feedback(worry ? (yes ? 'Hablar contigo me ayuda.' : 'Podemos hablar otro día.')
      : yes ? 'Gracias. Ponme junto a '+state.people[other].name+'.' : 'Me tomaré un tiempo.');
  };
  act(worry ? 'Ahora no puedo. ¿Hablamos luego?' : 'No creo que sea buena idea.',()=>answer(false),true);
  act(worry ? 'Claro, '+p.name+'. Te escucho.' : 'No te preocupes, '+p.name+'. Yo me encargo.',()=>answer(true),true);
}
$('cardClose').onclick = backVisit;

// A preview is UI state. Only confirming an accepted transaction saves the game.
let origin = null, plan = null;
function planButtons() {
  $('plan').hidden = !plan && !origin;
  $('confirmPlan').hidden = !plan;
  $('confirmPlan').disabled = !!plan?.error;
  $('confirmPlan').textContent = mode === 'mover' ? 'Mover' : mode === 'borrar' ? 'Borrar' : 'Colocar';
}
function resetPlan() { plan = origin = null; planButtons(); }
$('cancelPlan').onclick = () => { resetPlan(); draw(); };
function undoEdit() {
  resetPlan();
  const result = api.isla_undo();
  if (result) return say(ERRORS[result]);
  refresh(); save(); say('Deshecho.');
}
function objectAt(x, y) {
  return state.objects.find(([,kind,ox,oy]) => {
    const it = itemOf(kind);
    return x >= ox && x < ox + it[4] && y >= oy && y < oy + it[5];
  });
}
function propose(x,y) {
  const found = objectAt(x,y);
  if (mode === 'mover' && !origin) {
    if (!found || found[1] === 7) return say('Elige un objeto o edificio que puedas mover.');
    origin = found;
    planButtons(); draw(); return say('Elige el nuevo sitio.');
  }
  const it = origin ? itemOf(origin[1]) : ITEMS[item];
  // Operation order matches Game::Edit (paint, place, erase, relocate).
  const op = origin ? 3 : mode === 'borrar' ? 2 : it[2] === null ? 1 : 0;
  const footprint = op === 2 ? (found ? itemOf(found[1]) : null) : op ? it : null;
  const w = footprint?.[4] ?? 1, h = footprint?.[5] ?? 1;
  const left = op === 2 ? found?.[2] ?? x : x - ((w-1) >> 1);
  const top = op === 2 ? found?.[3] ?? y : y - h + 1;
  const value = op === 0 ? it[2] : it[3] ?? 0;
  if (op === 0) { // Ground is painted tile by tile as you touch, with nothing to confirm.
    resetPlan();
    const result = api.isla_paint(left,top,value);
    if (result) { draw(); return say(ERRORS[result] || 'No hay cambios aquí.'); }
    $('msg').textContent = '';
    refresh(); save(); return draw();
  }
  const args = [op,left,top,value,origin?.[2] ?? 0,origin?.[3] ?? 0];
  plan = {args,w,h,door:footprint?.[7] ?? -1,error:api.isla_preview(...args)};
  if (plan.error) say(ERRORS[plan.error] || 'No hay cambios aquí.');
  else $('msg').textContent = '';
  planButtons(); draw();
}
function drawPlan() {
  const mark = (x,y,w,h,colour) => {
    const l = (x-cam.x)*T, t = (y-cam.y)*T;
    for (const dx of [0, w*T-9]) for (const dy of [0, h*T-9]) {
      rect(l+dx,t+dy,9,3,colour); rect(l+dx,t+dy+6,9,3,colour);
      rect(l+dx+(dx ? 6 : 0),t+dy,3,9,colour);
    }
  };
  if (origin) {
    const it = itemOf(origin[1]);
    mark(origin[2],origin[3],it[4],it[5],'#ffe88c');
  }
  if (!plan) return;
  const {args:[op,x,y,value],w,h,door,error} = plan;
  const l = (x-cam.x)*T, t = (y-cam.y)*T, colour = error || op === 2 ? '#ff574a' : '#e2ff80';
  ctx.save();
  ctx.globalAlpha = 0.63;
  if (op !== 2) building([origin?.[0] ?? 0,value,x,y]);
  ctx.globalAlpha = 0.23;
  rect(l,t,w*T,h*T,colour);
  ctx.restore();
  mark(x,y,w,h,colour);
  if (door >= 0 && op !== 2) label('▲',l+door*T+16,t+h*T+13,'#fffbd6');
  if (error || op === 2) label('✖',l+w*T/2,t+h*T/2+4,colour);
}
$('confirmPlan').onclick = () => {
  if (!plan || plan.error) return;
  const [op,x,y,value,sx,sy] = plan.args;
  // Recheck in the core: a walker may have moved since the preview.
  const result = [null, () => api.isla_place(x,y,value),
    () => api.isla_erase(x,y), () => api.isla_move(sx,sy,x,y)][op]();
  if (result) { plan.error = result; planButtons(); draw(); return say(ERRORS[result] || 'Sin cambios.'); }
  resetPlan(); refresh(); save();
};
function tap(tx, ty, px, py) {
  userInput(true);
  if (inside >= 0) {
    const who = personAt(px, py);
    if (onMat(px, py)) { leaveRoom(); userInput(true); }
    else if (who >= 0) selected = who;
    return renderView();
  }
  const x = Math.floor(px / T + cam.x), y = Math.floor(py / T + cam.y);
  const hit = mode === 'mirar' && !toolsOpen && balloons().find(b => px >= b.x && px < b.x + 26 && py >= b.y && py < b.y + 28);
  if (hit) { selected = hit.who; inside = hit.house; return renderView(); }
  if (x < 0 || y < 0 || x >= state.w || y >= state.h) return;
  if (mode !== 'mirar') return propose(x,y);
  const house = objectAt(x,y);
  selected = personAt(px,py);
  if (selected < 0 && house && itemOf(house[1])[7] >= 0) inside = house[0];
  renderView();
}
const point = e => { const r = canvas.getBoundingClientRect(); return { x: (e.clientX - r.left) * WIDTH / r.width, y: (e.clientY - r.top) * HEIGHT / r.height }; };
// Capture the painted actor, not the destination of its current walk.
let lift = null;
const LONG_PRESS = 450, SLOP = 24;
const scaleAt = () => inside < 0 ? zoom : 2;
const hitAt = p => personAt(p.x/scaleAt(),p.y/scaleAt());
function canLift() {
  return state && mode === 'mirar' && !toolsOpen && !zone() && !plan && !origin;
}
function pressResident(source, p, id = null) {
  if (lift || !canLift()) return false;
  const i = hitAt(p);
  if (i < 0 || state.people[i]?.inside!==inside || state.people[i].away) return false;
  userInput();
  lastGround = null;
  lift = {i,source,id,room:inside,p:{...p},at:performance.now(),up:false};
  return true;
}
function cancelLift() {
  if (!lift) return;
  const a = lift;
  lift = drag = lastGround = null;
  if (a.up) {
    pointCursor(a.source !== 'pointer');
    endCarry(a,false);
  }
}
// Lock to the actor under the initial press, not the tile. In 450 ms a
// walking resident can move most of a step away from a stationary finger.
function pressedBody(a) {
  const b=visiblePeople.find(v=>v.i===a.i);
  if (!b) return null;
  const x=a.p.x/scaleAt(), y=a.p.y/scaleAt();
  return x>=b.x-T && x<b.x+2*T && y>=b.top-T && y<b.bottom+T ? b : null;
}
function checkLift() {
  const a = lift;
  if (!a) return;
  const p = state.people[a.i];
  if (!canLift() || inside !== a.room || !p || p.away || p.inside !== a.room) return cancelLift();
  if (a.up) return checkExit(a);
  if (performance.now()-a.at < LONG_PRESS) return;
  if (a.room>=0 && indoor.get(a.i)?.leaving) return cancelLift();
  if (!pressedBody(a)) return cancelLift();
  if (!beginCarry(a)) {
    cancelLift();
    say(night() ? 'Está descansando.' : 'Ahora no puedes mover a este vecino.');
    return;
  }
  a.up = true;
  a.raisedAt = a.scrollAt = performance.now();
  drag = null;
  pointCursor(false);
}
const EXIT_HOLD = 800;
const overExit = a => a.room>=0 && onMat(a.p.x/2,a.p.y/2);
function moveHand(p) {
  if (p.x!==lift.p.x || p.y!==lift.p.y) lift.justExited=false;
  lift.p=p;
  if (!overExit(lift)) { lift.onExit=null; lift.blocked=false; }
  else lift.onExit ??= performance.now();
}
function checkExit(a) {
  if (!overExit(a)) { a.onExit=null; return; }
  const now=performance.now();
  a.onExit ??= now;
  if (now-a.onExit<EXIT_HOLD || a.blocked) return;
  if (!api.isla_carry_out?.(a.i)) {
    a.blocked=true;
    return say('La salida está ocupada. Prueba otra vez.');
  }
  // No synthetic pointer-up or second grab. Keep capture and the input source.
  indoor.delete(a.i);
  leaveRoom();
  a.room=-1; a.preview=null;
  a.scrollAt=now; a.justExited=true;
  refresh();
  centerOn(state.people[a.i]); clampCam(); save();
}
function releaseLift(source) {
  if (lift?.source !== source) return false;
  checkLift();
  const a = lift;
  lift = drag = lastGround = null;
  if (a?.up) userInput();
  if (!a) return true;
  if (a.up) {
    pointCursor(source !== 'pointer');
    endCarry(a,true);
  } else if (inside>=0 && onMat(a.p.x/2,a.p.y/2)) {
    userInput(true);leaveRoom();renderView();
  } else if (hitAt(a.p) === a.i) {
    selected = a.i;
    renderView();
    if (source !== 'pointer' && zone()) focusControl(focusables(zone())[0]);
  }
  return true;
}
function input(key, source) {
  userInput(!!directions[key] || key==='Back' && !visiting() && !zone());
  if (lift) {
    if (key==='Back') return cancelLift();
    if (source!==lift.source || !directions[key]) return;
    if (!lift.up) cancelLift();
  }
  if (key === 'OK' && canLift()) {
    pointCursor(true);
    if (pressResident(source,cursor)) return;
  }
  command(key);
}
function carryTarget(a) {
  const scale = scaleAt();
  if (inside < 0) return {x:Math.floor(a.p.x/(T*scale)+cam.x), y:Math.floor(a.p.y/(T*scale)+cam.y)};
  // The room grid uses the sprite's top left, the pointer aims at its centre.
  const snap = v => Math.round((v/scale - T/2) / ROOM_STEP) * ROOM_STEP;
  return {x:snap(a.p.x),y:snap(a.p.y)};
}
function scrollCarry(a) {
  if (a.justExited) return;
  const now=performance.now(), dt=Math.min(50,now-a.scrollAt);
  a.scrollAt = now;
  const edge=(n,limit)=> Math.min(0,n-56)+Math.max(0,n-limit+56);
  for (const [k,limit] of [['x',WIDTH],['y',HEIGHT]])
    cam[k] += Math.max(-56,Math.min(56,edge(a.p[k],limit)))*dt/(4200*zoom);
}
// The hand is its own layer, painted after the words and badges. Those leave
// the canvas in screen scale, so it always sets the camera scale itself.
function paintCarry() {
  const a=lift;
  if (!a) return;
  ctx.setTransform(scaleAt(),0,0,scaleAt(),0,0);
  ctx.imageSmoothingEnabled=false;
  if (!a.up) {
    const elapsed=performance.now()-a.at;
    const b=pressedBody(a);
    if (!b || elapsed<90) return;
    // Keep the fill clear of the face, including at the top of a room.
    const x=Math.max(0,Math.min(WIDTH/scaleAt()-32,Math.round(b.x)));
    const y=Math.max(0,Math.min(HEIGHT/scaleAt()-8,Math.round(b.top>=10 ? b.top-10 : b.bottom+2)));
    rect(x,y,32,8,'#253444');
    rect(x+2,y+2,28,4,'#fff2c1');
    rect(x+2,y+2,Math.min(28,Math.floor(28*elapsed/LONG_PRESS)),4,'#56ce95');
    return;
  }
  const exiting=overExit(a);
  const target=carryTarget(a), ok=!exiting && canDrop(a,target);
  const x=inside<0 ? Math.round((target.x-cam.x)*T) : target.x;
  const y=inside<0 ? Math.round((target.y-cam.y)*T) : target.y;
  const ink='#253444', rim=ok?'#92ffae':'#ff8269';
  rect(x+6,y+24,20,6,'#14283980');
  // Four corner brackets or a cross; the silhouette alone communicates validity.
  for(const d of [2,0]) {
    const colour=d ? ink : rim;
    if (ok) for(const i of [0,1]) for(const j of [0,1]) {
      rect(x+i*24-d,y+j*29-d,8+2*d,3+2*d,colour);
      rect(x+i*29-d,y+j*24-d,3+2*d,8+2*d,colour);
    } else if (exiting) {
      const wait=Math.max(0,performance.now()-(a.onExit??performance.now()));
      rect(MAT.x-d,MAT.y-d,MAT.w+2*d,8+2*d,d ? ink : '#fff6c5');
      if (!d) rect(MAT.x+2,MAT.y+2,Math.floor((MAT.w-4)*Math.min(1,wait/EXIT_HOLD)),4,a.blocked?rim:'#3ec9a0');
    } else for(let k=-3;k<=3;k++) for(const sign of [-1,1])
      rect(x+14+k*3-d,y+14+sign*k*3-d,4+2*d,4+2*d,colour);
  }
  // A little speech bubble: letting go here brings two neighbours together.
  if (!exiting && ok>=2) {
    rect(x+7,y+3,18,12,ink); rect(x+8,y+4,16,10,'#fff6c5'); rect(x+11,y+15,4,3,ink); rect(x+12,y+14,2,2,'#fff6c5');
    for (const k of [0,1,2]) rect(x+11+k*4,y+8,2,2,ink);
  }
  const liftBy=Math.min(1,(performance.now()-a.raisedAt)/120);
  const bob=Math.round(2*Math.sin((performance.now()-a.raisedAt)/156));
  const side=x+T/2 < WIDTH/scaleAt()/2 ? 1 : -1;
  sprite(state.people[a.i],Math.max(0,Math.min(WIDTH/scaleAt()-T,x+side*12)),
    Math.max(T,y-Math.round(48*liftBy)+bob),'down',false);
}
// Send geometry, never a JS verdict: the core checks terrain, doors and bodies.
function syncBodies(room) {
  api.isla_room_frame();
  for (const [i,b] of indoor) if (b.room===room)
    api.isla_room_body(i,Math.round(b.x),Math.round(b.y));
}
function beginCarry(a) {
  if (night() || typeof api.isla_lift!=='function') return false;
  if (a.room>=0) {
    const actor=indoor.get(a.i);
    if (!actor || actor.leaving || actor.room!==a.room) return false;
    const layout=roomLayout(actor.kind);
    if (!layout.mask) layout.mask=Array.from(layout.exit,v=>v<0?'0':'1').join('');
    write(layout.mask);
    api.isla_room_floor(a.room);
    syncBodies(a.room);
  }
  if (!api.isla_lift(a.i)) return false;
  return true;
}
function canDrop(a,target) {
  if (a.room>=0) syncBodies(a.room);
  else if (a.preview?.tick===tickedAt && a.preview.x===target.x && a.preview.y===target.y)
    return a.preview.ok;
  const ok=+api.isla_can_drop(a.i,target.x,target.y);
  a.preview={tick:tickedAt,...target,ok};
  return ok;
}
function endCarry(a,commit) {
  let {x,y}=carryTarget(a);
  if (a.room>=0) syncBodies(a.room);
  // Commit always revalidates, including people who walked into the preview.
  const stood=state.people.map(p=>({x:p.x,y:p.y}));
  const placed=api.isla_drop(a.i,x,y,+commit);
  // Also set when the core chose a spot beside the one aimed at.
  const fallback=a.room>=0 ? api.isla_restored_cell() : -1;
  if (a.room>=0 && ((commit && placed) || fallback>=0)) {
    if (fallback>=0) { x=roomX(fallback); y=roomY(fallback); }
    const b=indoor.get(a.i);
    Object.assign(b,{cell:y/ROOM_STEP*ROOM_COLS+x/ROOM_STEP,next:null,x,y,
      spot:-1,moving:false,facing:'down',rest:1.5,yielding:false,greeting:null});
  }
  if (placed && commit) follow(a.i);
  refresh();
  if (placed && commit && a.room<0) stepAside(a.i,stood);
  save();
}
// Somebody who made room takes that one step on screen instead of jumping.
function stepAside(held,stood) {
  state.people.forEach((p,i)=>{
    const was=stood[i], m=moves[i];
    if (i===held || !m || p.inside>=0 || Math.abs(p.x-was.x)+Math.abs(p.y-was.y)!==1) return;
    Object.assign(m,{fromX:was.x,fromY:was.y,since:performance.now(),
      facing:p.x>was.x?'right':p.x<was.x?'left':p.y<was.y?'up':'down'});
  });
}

const fingers = new Map();
let pinch = 0;
const spread = () => { const [a, b] = [...fingers.values()]; return Math.hypot(a.x - b.x, a.y - b.y); };
canvas.onpointerdown = e => {
  // Touch contacts (including a second finger) also use button 0.
  if (e.button != null && e.button !== 0) return;
  if (lift && lift.source !== 'pointer') return;
  // A tap outside only closes the menu, unless a material or the eraser is in hand.
  if (toolsOpen && mode === 'mirar') { lastGround = null; show(false); return; }
  pointCursor(false);
  userInput();
  canvas.setPointerCapture(e.pointerId);
  fingers.set(e.pointerId, point(e));
  if (fingers.size >= 2) {
    const lifted = lift?.up;
    cancelLift(); lastGround = drag = null;
    if (fingers.size === 2) pinch = lifted ? 0 : spread();
  } else {
    const p = point(e);
    drag = { id:e.pointerId, ...p, cx:cam.x, cy:cam.y, moved:false };
    pressResident('pointer',p,e.pointerId);
  }
};
canvas.onpointermove = e => {
  if (fingers.has(e.pointerId)) fingers.set(e.pointerId, point(e));
  if (lift?.up && lift.source==='pointer' && lift.id===e.pointerId) {
    moveHand(point(e));
    if (e.buttons > 1) cancelLift();
    return;
  }
  if (fingers.size === 2 && pinch && inside < 0) {
    const d = spread(), [a, b] = fingers.values();
    if (d > pinch * 1.3 || d < pinch * 0.75) { setZoom(d > pinch ? 1 : -1, {x: (a.x + b.x) / 2, y: (a.y + b.y) / 2}); pinch = d; }
    return;
  }
  if (!drag || drag.id !== e.pointerId) return;
  const p = point(e);
  if (Math.hypot(p.x - drag.x, p.y - drag.y) > SLOP) {
    if (lift) lift=null;
    drag.moved = true;
  }
  if (drag.moved) { userInput(true); lastGround=null; }
  if (drag.moved && inside < 0) { cam = { x: drag.cx - (p.x - drag.x) / (T * zoom), y: drag.cy - (p.y - drag.y) / (T * zoom) }; draw(); }
};
canvas.onpointerup = e => {
  fingers.delete(e.pointerId);
  if (lift?.source==='pointer' && lift.id===e.pointerId) {
    const p=point(e);
    if ((e.button != null && e.button!==0) || p.x<0 || p.y<0 || p.x>=WIDTH || p.y>=HEIGHT ||
        (!lift.up && Math.hypot(p.x-lift.p.x,p.y-lift.p.y)>SLOP)) return cancelLift();
    if (lift.up) moveHand(p);
    return releaseLift('pointer');
  }
  if ((e.button == null || e.button === 0) && drag && drag.id === e.pointerId && !drag.moved && !fingers.size) {
    const p = point(e), scale = inside >= 0 ? 2 : zoom, x = p.x / scale, y = p.y / scale;
    if (p.x >= 0 && p.x < WIDTH && p.y >= 0 && p.y < HEIGHT &&
        Math.hypot(p.x - drag.x, p.y - drag.y) <= 24)
      worldTouch(p,x,y);
  }
  drag = null;
};
canvas.onpointercancel = canvas.onlostpointercapture = e => {
  if (!fingers.delete(e.pointerId)) return;
  if (lift?.source==='pointer') cancelLift();
  drag = null;
};
// One route for the browser's standard pad and the desktop test keys.
const cursor = { x: WIDTH/2, y: HEIGHT/2 };
let lastGround = null, keyboard = null, mapControl = false;
const directions = { Left:[-1,0], Right:[1,0], Up:[0,-1], Down:[0,1] };
function pointCursor(on) {
  const el = $('pointer');
  el.hidden = !on;
  if (!on) return;
  el.style.left = (cursor.x * 100 / WIDTH) + '%';
  el.style.top = (cursor.y * 100 / HEIGHT) + '%';
}
function moveCursor(dx,dy) {
  const size = inside < 0 ? zoom*T : lift?.up ? ROOM_STEP*2 : T;
  function shift(axis, delta, limit) {
    if (!delta) return;
    const p = cursor[axis] + size*delta;
    const low = size/2, high = limit - size/2;
    cursor[axis] = Math.max(low,Math.min(p, high));
    if (inside < 0) cam[axis] += (p - cursor[axis]) / size;
  }
  shift('x',dx,WIDTH); shift('y',dy,HEIGHT);
  if (lift?.up) moveHand({...cursor});
  draw(); pointCursor(!lift?.up);
  if (plan) hitCursor();
}
function hitCursor() {
  const scale = inside < 0 ? zoom : 2;
  const x = cursor.x/scale, y = cursor.y/scale;
  tap(Math.floor(x/T),Math.floor(y/T),x,y);
}
function worldTouch(p,x,y) {
  const now = performance.now(), last = lastGround;
  lastGround = null;
  const free = () => mode === 'mirar' && inside < 0 && !visiting() && !toolsOpen && !editing;
  const tx = Math.floor(x/T+cam.x), ty = Math.floor(y/T+cam.y);
  const vacant = free() && tx>=0 && ty>=0 && tx<state.w && ty<state.h &&
    !objectAt(tx,ty) && personAt(x,y) < 0 && islandTile(tx,ty) !== 2;
  if (vacant && last && now - last.time <= 320 && Math.hypot(p.x-last.x,p.y-last.y)<30) {
    return setZoom(zoom >= 3 ? -3 : 1,p);
  }
  tap(Math.floor(x/T),Math.floor(y/T),x,y);
  if (vacant && free()) lastGround = {...p,time:now};
}
function openKeys(input) {
  keyboard = {input, draft: input.value, caps: !input.value};
  $('keys').hidden = false;
  renderKeys();
}
function renderKeys(index=0) {
  $('typing').textContent = keyboard.draft + '▏';
  const box = $('letters');
  box.textContent = '';
  const letters = 'ABCDEFGHIJKLMNÑOPQRSTUVWXYZÁÉÍÓÚÜ0123456789.-';
  const chars = Array.from(keyboard.caps ? letters : letters.toLowerCase());
  for (const ch of chars.concat(['⇧','Espacio','⌫','Salir','Listo'])) {
    const b = document.createElement('button');
    b.textContent = ch;
    b.onclick = () => {
      const k = keyboard;
      if (ch === 'Listo' || ch === 'Salir') {
        if (ch === 'Listo') { k.input.value = k.draft; k.input.oninput?.(); }
        keyboard = null; $('keys').hidden = true; return;
      }
      if (ch === '⇧') k.caps = !k.caps;
      else if (ch === '⌫') k.draft = k.draft.slice(0,-1);
      else if (k.draft.length < k.input.maxLength) {
        k.draft += ch === 'Espacio' ? ' ' : ch; k.caps = false;
      }
      renderKeys(chars.indexOf(ch) >= 0 ? chars.indexOf(ch) : Array.from(box.children).indexOf(b));
    };
    box.append(b);
  }
  focusControl(box.children[index]);
}
const screenOpen = id => $(id).hidden === false;
function zone() {
  if (keyboard) return '#letters';
  if (!state) return '#create';
  if (editing) return '#editor'; // Full-screen resident picker or a private draft.
  if (screenOpen('journal')) return '#journal';
  if (visiting()) return page ? '#choices,#social,#cardClose' :
    state.people[selected].away ? '#cardClose' : '#giftBtn,#actionsBtn,#cardClose';
  if (plan || origin || (mapControl && mode !== 'mirar')) return '';
  if (toolsOpen) return tray ? '#list' : '#tools,#hud';
  return '';
}
function focusControl(el) {
  if (!el) return;
  pointCursor(false);
  el.focus({preventScroll:true});
  el.scrollIntoView?.({block:'nearest',inline:'nearest'});
}
function focusables(scope) {
  if (!scope || !document.querySelectorAll) return [];
  const controls = [];
  for (const selector of scope.split(',')) {
    const root = document.querySelector(selector);
    if (!root) continue;
    for (const e of root.matches('button') ? [root] : root.querySelectorAll('button,input,select,textarea')) {
      if (!e.disabled && e.getClientRects().length) controls.push(e);
    }
  }
  return controls;
}
function menuInput(key,scope) {
  const controls = focusables(scope);
  if (!controls.length) return;
  const i = controls.indexOf(document.activeElement), b = controls[Math.max(0,i)];
  if (key === 'OK') {
    if (b.type === 'text') return openKeys(b);
    if (b.tagName === 'TEXTAREA') { b.focus(); return; }
    if (b.tagName === 'SELECT' || b.type === 'range') key = 'Right';
    else {
      b.click();
      const next = focusables(zone());
      if (!next.includes(document.activeElement)) focusControl(next[0]);
      return;
    }
  }
  const [dx,dy] = directions[key] || [0,0];
  const field = i>=0 && editing && b.closest?.('.fieldStep');
  if (field && dy) {
    const next=dy>0 ? field.nextElementSibling : field.previousElementSibling;
    if (next) return focusControl(next.querySelector('.'+b.className));
    // Leave the row as a unit and let the D-pad reach the page and save buttons.
    const edge=controls.indexOf(field.querySelector(dy>0?'.arrowRight':'.arrowLeft'));
    return focusControl(controls[(edge+dy+controls.length)%controls.length]);
  }
  if (field && dx) {
    const side=field.querySelector(dx<0?'.arrowLeft':'.arrowRight');
    side.click(); focusControl(side); return;
  }
  if (editing && !keyboard && i>=0 && dy && b.parentElement?.id==='profileTabs') {
    return focusControl(dy>0 ? focusables('#nameLine,#editFields')[0] : $('applyEdit'));
  }
  if (i >= 0 && dx && b.tagName === 'SELECT') {
    b.selectedIndex = (b.selectedIndex + dx + b.options.length) % b.options.length;
    b.onchange?.();
    return;
  }
  if (i >= 0 && dx && b.type === 'range') {
    if (dx>0) b.stepUp(); else b.stepDown();
    return;
  }
  const step = dx || dy*(keyboard ? 10 : 1);
  focusControl(controls[i<0 ? 0 : (i+step+controls.length)%controls.length]);
}
function command(key) {
  const scope = zone();
  if (keyboard) {
    if (key === 'Back' || key === 'Menu') { keyboard = null; $('keys').hidden = true; return; }
    return menuInput(key,scope);
  }
  if (directions[key] || key === 'OK') {
    if (scope) return menuInput(key,scope);
    if (directions[key]) return moveCursor(...directions[key]);
    pointCursor(true);
    if (plan) return $('confirmPlan').onclick();
    hitCursor();
    if (zone()) focusControl(focusables(zone())[0]);
    return;
  }
  if (!state) {
    if (key === 'Prev' || key === 'Next') $(key === 'Prev' ? 'cardPrev' : 'cardNext').onclick();
    return;
  }
  // Select can leave a visit to locate its resident, but never dismiss an editor or journal.
  if (editing || screenOpen('journal') || (visiting() && key !== 'Home')) {
    if (editing) {
      if (key === 'Back' || key === 'Menu') return exitProfile();
      if (key === 'Prev' || key === 'Next') {
        const dir = key === 'Next' ? 1 : -1;
        if (editing.id < 0) return galleryPage(dir);
        profileTab((editing.tab+dir+PROFILE_TABS.length)%PROFILE_TABS.length);
        focusControl(focusables('#editFields')[0]);
      }
      return;
    }
    if (visiting() && (key === 'Prev' || key === 'Next')) {
      const n = state.people.length;
      selected = (selected+(key === 'Next' ? 1 : -1)+n)%n;
      return renderView();
    }
    return shortcut(key);
  }
  if (key === 'People' && tray === 'edit' && mode !== 'mirar') {
    if (origin || plan) return;
    mapControl = !mapControl; pointCursor(mapControl);
  } else if (key === 'People') { show(true,'people'); }
  else if (key === 'Edit') {
    if (tray === 'edit') return undoEdit();
    $('pencil').onclick();
  } else if (key === 'Prev' || key === 'Next') {
    if (toolsOpen) return menuInput(key === 'Prev' ? 'Left' : 'Right',scope);
    const n = state.people.length;
    if (n) { goTo(key === 'Next' ? 0 : n-1); renderView(); }
  } else if (key === 'Home') {
    const p = state.people[selected] || state.people[0]; // leaveRoom clears the selection.
    if (!p) return;
    if (p.away) return say(`${p.name} está de viaje.`);
    leaveRoom();
    show(false);
    userInput(true);
    centerOn(p);
    renderView();
  } else {
    if (scope && (key === 'Near' || key === 'Far')) return;
    if (key === 'Menu' || key === 'Back') mapControl = false;
    shortcut(key);
  }
  if (zone()) focusControl(focusables(zone())[0]);
}
const padActions = ['OK','Back','People','Edit','Prev','Next','Far','Near','Home','Menu',null,null,'Up','Down','Left','Right'];
let padId = '', previous = [], held = '', repeatAt = 0;
function gamepad() {
  if (typeof navigator === 'undefined' || !navigator.getGamepads) return;
  const pad = !document.hidden && Array.from(navigator.getGamepads()).find(p => p && p.mapping === 'standard');
  if (!pad) {
    if (lift?.source==='pad') cancelLift();
    padId = held = ''; previous = []; return;
  }
  const down = pad.buttons.map(b => b.pressed || b.value > .65);
  const [x=0,y=0] = pad.axes || [];
  if (!down.slice(12,16).some(Boolean) && Math.max(Math.abs(x),Math.abs(y)) > .62) {
    down[Math.abs(x)>Math.abs(y) ? x<0 ? 14 : 15 : y<0 ? 12 : 13] = true;
  }
  const id = pad.index + '/' + pad.id, now = performance.now();
  if (id !== padId) {
    if (lift?.source==='pad') cancelLift();
    held = '';
  } else {
    if (previous[0] && !down[0] && !down[1]) releaseLift('pad');
    if (down[1] && lift?.source==='pad') {
      cancelLift(); held=''; previous=down; return;
    }
    const n = padActions.findIndex((k,i) => k && down[i] && !previous[i]);
    if (n>=0) {
      const key = padActions[n];
      held = directions[key] ? key : ''; repeatAt = now+350; input(key,'pad');
    } else if (held && down[padActions.indexOf(held)] && now >= repeatAt) {
      repeatAt = now+130; input(held,'pad');
    } else if (held && !down[padActions.indexOf(held)]) held = '';
  }
  previous = down; padId = id;
}
function shortcut(key) {
  if (visiting()) {
    if (key === 'Back' || key === 'Menu') {
      $('cardClose').onclick();
      const scope = zone();
      if (scope) focusControl(focusables(scope)[0]);
    }
    return;
  }
  if ($('journal').hidden === false) {
    if (key === 'Back' || key === 'Menu') $('closeBook').onclick();
    return;
  }
  if (key === 'Menu') {
    if (plan || origin) return $('cancelPlan').onclick();
    show(!toolsOpen); return renderView();
  }
  if (key === 'Back') {
    pointCursor(false);
    if (plan || origin) return $('cancelPlan').onclick();
    if (toolsOpen) back();
    else if (inside >= 0) leaveRoom();
    else selected = -1;
    return renderView();
  }
  if (key === 'Near' || key === 'Far') {
    if (tray !== 'people') setZoom(key === 'Near' ? 1 : -1, !$('pointer').hidden ? cursor : undefined);
  }
}
if (typeof window !== 'undefined') {
  // F5 can arrive between two autosaves, right after moving the camera.
  for (const kind of ['pointerdown','keydown','wheel','click'])
    window.addEventListener(kind,()=>userInput(),true);
  window.addEventListener('pagehide', () => { cancelLift(); if (playing) save(); });
  window.addEventListener('blur', () => {
    cancelLift(); fingers.clear(); drag=null; held='';
  });
  window.addEventListener('keyup', e => { if (e.key==='Enter') releaseLift('keys'); });
  window.addEventListener('keydown', e => {
    if (!state && $('create').hidden) return;
    if (e.target.closest('input:not([type=range]):not([type=checkbox]),textarea,[contenteditable]') && !keyboard) {
      if (e.key === 'Escape') e.target.blur?.();
      else return;
    }
    const key = ({ArrowUp:'Up',ArrowDown:'Down',ArrowLeft:'Left',ArrowRight:'Right',
      Enter:'OK',Escape:'Back',m:'Menu',x:'People',y:'Edit',q:'Prev',e:'Next',
      '+':'Near','=':'Near','-':'Far'})[e.key] || (e.key.toLowerCase()==='m' ? 'Menu' : '');
    if (!key || (!state && (key === 'Near' || key === 'Far'))) return;
    e.preventDefault?.();
    if (!e.repeat || directions[key]) input(key,'keys');
  });
}
canvas.onwheel = e => {
  e.preventDefault();
  if (e.deltaY && !zone()) setZoom(e.deltaY < 0 ? 1 : -1, point(e));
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
// Small date selectors work with touch as well as the existing SELECT D-pad path.
function fillBirth(i,packed) {
  const year=Math.floor(localDay()/10000), d=dateParts(packed || defaultBirth());
  const day=$('day'+i), month=$('month'+i), y=$('year'+i);
  const choices=(el,lo,hi,selected,label)=>{
    el.textContent='';
    for (let v=lo;v<=hi;v++) el.add(new Option(label(v),String(v)));
    el.value=String(selected);
  };
  choices(y,Math.min(year-121,d.year),year,d.year,String);
  choices(month,1,12,d.month,v=>MONTHS[v-1].slice(0,3));
  const update=()=>{
    const max=monthDays({year:+y.value,month:+month.value});
    choices(day,1,max,Math.min(max,+day.value || d.day),v=>String(v).padStart(2,'0'));
  };
  day.textContent='';
  month.onchange=y.onchange=update;
  update();
}
function cardBirth(i) {
  const v=k=>+$(k+i).value;
  return dateNumber({year:v('year'),month:v('month'),day:v('day')});
}
function validCards() {
  syncCalendar();
  for (let i=0;i<3;i++) {
    const age=api.isla_age(cardBirth(i));
    if (age<0 || age>120) {
      say('Personaje '+(i+1)+': revisa la fecha de nacimiento.');
      return false;
    }
  }
  return true;
}
function readCard(i) {
  const v = k => +$(k + i).value;
  write($('name' + i).value.trim() || `Vecino ${i + 1}`);
  return [v('energy'), v('talk'), v('expression'), v('decision'), v('gender'),
    $('f' + i).checked | ($('m' + i).checked << 1) | ($('n' + i).checked << 2), v('look'), cardBirth(i)];
}
function exportCode() {
  if (!validCards()) return;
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
    $('look' + i).value = values[6]; fillBirth(i,values[7]); face(i);
  });
  say('Personajes cargados.');
}
function tinyPreview(pen, p) {
  const previous = ctx;
  ctx = pen;
  try {
    pen.save(); pen.scale(0.5, 0.5); sprite(p, 0, 32, 'down', false); pen.restore();
  } finally { ctx = previous; }
}
function face(i) {
  const c = $('face' + i).getContext('2d'), image = sheetOf({ look: +$('look' + i).value, outfit: 0 });
  c.clearRect(0, 0, 16, 32);
  if (image) c.drawImage(image, 18 * 16, 32, 16, 32, 0, 0, 16, 32);
  else tinyPreview(c, { look: +$('look' + i).value, outfit: 0 });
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
      `<div class="createBirth">Nacimiento<select id="day${i}" aria-label="Día"></select><select id="month${i}" aria-label="Mes"></select><select id="year${i}" aria-label="Año"></select></div>` +
      `<div>Romance con: <label><input type="checkbox" id="f${i}">mujeres</label> <label><input type="checkbox" id="m${i}">hombres</label> <label><input type="checkbox" id="n${i}">no binarios</label></div>`;
    box.className = i === 0 ? 'active' : '';
    $('cards').append(box);
    fillBirth(i);
    for (const [id, step] of [['prev', 19], ['next', 1]]) $(id + i).onclick = () => { $('look' + i).value = (+$('look' + i).value + step) % 20; face(i); };
    face(i);
  }
  let current = 0;
  function stepCard(step) {
    current = (current + step + 3) % 3;
    Array.from($('cards').children).forEach((box, n) => { box.className = n === current ? 'active' : ''; });
    $('pageNumber').textContent = (current + 1) + ' / 3';
  }
  $('cardPrev').onclick = () => stepCard(-1);
  $('cardNext').onclick = () => stepCard(1);
  $('export').onclick = exportCode; $('import').onclick = importCode;
  $('start').onclick = () => {
    if (!validCards()) return;
    api.isla_new(Date.now() >>> 0, localDay());
    for (let i = 0; i < 3; i++) {
      if (api.isla_add(...readCard(i))!==i) return say('Revisa el personaje '+(i+1)+'.');
    }
    play(); save();
  };
}
function play(stored = null) {
  heard.clear(); userInput(true);
  indoor.clear(); drawnRoom = -1;
  $('create').hidden = true; $('game').hidden = false;
  syncClock();
  refresh(false, stored);
  playing = true;
  let ticks = 0;
  setInterval(() => {
    if (pausedAt !== null || plan || origin) return;
    api.isla_hold?.(lift && !lift.up ? lift.i : -1);
    syncClock();
    api.isla_tick();
    if (lift?.up && api.isla_lifted()!==lift.i) {
      // Night or an ended visit: never put them back in the old room.
      pointCursor(lift.source!=='pointer');
      drag=lift=null;
    }
    tickedAt = performance.now(); refresh(true);
    if (++ticks % 10 === 0) save();
  }, STEP);
  const frame = () => {
    if (!document.hidden) {
      gamepad();
      if (visiting()) drawVisitor(); else if (!editing) draw();
    }
    requestAnimationFrame(frame);
  };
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
  loadCatalog(JSON.parse(read(api.isla_catalog())));
  api.isla_new(1,localDay());
  syncClock();
  let stored = null;
  try { stored = JSON.parse(localStorage.getItem(KEY)); } catch (e) {}
  if (stored) {
    write(stored.data);
    if (api.isla_load()) {
      const hours = Math.floor((Date.now() - stored.at) / 3600000);
      if (hours > 0) {
        stored.indoor = null; // Catch-up can include a departure and return to the same house.
        api.isla_catch_up(hours);
        say('Mientras no estabas pasaron cosas. Mira las noticias.');
      }
      return play(stored);
    }
    say('No se pudo leer la partida guardada.');
  }
  creator();
  function creatorInput() {
    if (playing) return;
    gamepad(); requestAnimationFrame(creatorInput);
  }
  requestAnimationFrame(creatorInput);
}
boot().catch(error => say('No se pudo iniciar el juego: ' + error.message));
