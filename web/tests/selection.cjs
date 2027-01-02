// node --test web/tests/selection.cjs. No network, graphics packs or browser storage.
const test = require('node:test');
const assert = require('node:assert/strict');
const vm = require('node:vm');
const fs = require('node:fs');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '..', 'app.js'), 'utf8').split('\nboot().catch')[0];

function game() {
  let tick;
  const events = {}; let saved = null;
  let now = 0, writes = 0, reads = 0;
  const people = [5, 9].map((x, i) => ({
    x, y: 6, group: 0, home: -1, look: i, outfit: 0, wardrobe: 1, hunger: 20, happiness: 60, inside: -1, away: 0, name: 'Vecino ' + i
  }));
  const data = { w: 40, h: 30, tiles: '0'.repeat(1200), people, objects: [],
    level: 1, xp: 0, hour: 10, pairs: [], recipes: [], news: [],
    pantry: [2, 0, 1], gifts: [1, 1, 0, 0, 1, 0] };
  const context = new Proxy({getImageData:()=>({data:new Uint8Array(16*32*4)})}, {get: (o, k) => o[k] || (()=>{})});
  const elements = {};
  function element() {
    return { children: [], dataset: {}, style:{}, focus(){}, getContext: () => context,
      getBoundingClientRect: () => ({left: 10, top: 20, width: 480, height: 320}),
      setPointerCapture() {}, setAttribute(k,v){this[k]=v;}, add() {}, append(...nodes) { this.children.push(...nodes); },
      get textContent(){return this.text;}, set textContent(v) { this.text = v; this.children.length = 0; } };
  }
  const env = vm.createContext({
    setInterval: fn => { tick = fn; }, requestAnimationFrame: () => {},
    window: {addEventListener: (name, fn) => { events[name] = fn; }},
    document: {getElementById: id => elements[id] ||= element(), createElement: element},
    performance: {now: () => now}, Option: class {}, apiMock: {
      isla_age:birth=>Math.floor((20270101-birth)/10000),
      isla_state: () => { reads++; return JSON.stringify(data); },
      calm:i=>{people[i].worried=0;},
      isla_preview: () => 0, isla_mediate: () => 1, isla_save: () => 'save-data'
    },
    localStorage: {setItem: (key, value) => { writes++; saved = JSON.parse(value); }}
  });
  const run = code => vm.runInContext(code, env, {timeout: 2500});
  run(source + '\napi=apiMock; read = value => value; cam={x:0,y:0}; zoom=1; art.skin0=art.skin1=art.eyes0=art.eyes1=art.outfit0=art.hair0=art.hair1={}; loadCatalog([[1,2,3,-1],[1,2,2,-1],[1,5,5,3],[1,5,5,1],[2,2,3,-1],[3,6,9,3],[3,4,4,2],[1,2,3,-1]]); refresh();');
  people[0].x++; people[1].x--;
  run('refresh(true);');
  const event = (name, x, y, id = 1) => elements.c['onpointer'+name]({clientX:10+x/2,clientY:20+y/2,pointerId:id});
  const tapAt = (x,y) => {event('down',x,y); event('up',x,y);};
  return { run, people, event, tapAt, elements, events, data, tick: () => tick(), saved: () => saved, frame(t) {now=t;run('draw()');},
    counts: () => [writes, reads], positions: () => JSON.parse(run('JSON.stringify(visiblePeople.map(o => o.x))')) };
}

test('no saltos al seleccionar en las dos direcciones', () => {
  for (const ms of [100,350,600]) {
    const g=game(); g.frame(ms);
    const xs=g.positions();
    assert.deepEqual(xs,[32*(5+ms/700),32*(9-ms/700)]);
    for(const i of [0,1]){
      g.tapAt(xs[i]+16,6*32+14);
      assert.equal(g.run('selected'),i);
      assert.deepEqual(g.positions(),xs);
    }
    assert.deepEqual(g.counts(),[0,2]);
    g.run('refresh()'); assert.deepEqual(g.positions(),xs);
    g.frame(700); assert.deepEqual(g.positions(),xs);
    g.elements.cardClose.onclick();
    g.frame(1400-ms); assert.deepEqual(g.positions(),[192,256]);
    g.run('refresh(true)'); assert.deepEqual(g.positions(),[192,256]);
  }
});

test('la cabeza y los pies siguen al sprite con zoom y cámara',()=>{
  for(const z of [1,1.5,2,3]){
    const g=game();g.run('zoom='+z+';cam={x:1,y:2}');g.frame(350);
    for(const y of [-26, 27]){
      g.tapAt((g.positions()[0]+5)*z,(4*32+y)*z);
      assert.equal(g.run('selected'),0);
    }
    g.tapAt((5*32+20)*z,4*32*z);
    assert.equal(g.run('selected'),-1);
    assert.deepEqual(g.counts(),[0,2]);
  }
});
test('el carrusel, cambiar modo y la paleta no guardan ni reinician paseos',()=>{
  const g=game();g.frame(350);
  g.elements.menu.onclick();g.elements.who.onclick();g.elements.list.children[1].onclick();
  assert.equal(g.run('selected'),0);
  g.elements.menu.onclick();g.elements.pencil.onclick();g.elements.list.children[0].onclick();g.elements.list.children[1].onclick();
  assert.equal(g.run('mode'),'construir');
  assert.deepEqual(g.counts(),[0,2]);
  assert.equal(g.run('moves[0].fromX'),5);
  assert.equal(g.run('moves[1].fromX'),9);
});
test('arrastre, cancelación y pinza no tocan el mundo; editar sí guarda',()=>{
  const g=game();g.frame(350);
  g.run("mode='construir'; item=1; api.isla_paint=()=>0");
  for (const [name,x,id] of [['down',90,1],['move',160,1],['up',160,1],['down',90,1],['cancel',90,1],['up',90,1],
    ['down',90,1],['down',150,2],['move',190,2],['up',190,2],['up',90,1]]) g.event(name,x,70,id);
  assert.deepEqual(g.counts(),[0,2]);
  g.tapAt(100,110);assert.deepEqual(g.counts(),[1,3]);
  assert.equal(g.run('moves[1].fromX'),9);
});
function lifting() {
  const g=game();
  g.frame(700);
  g.run(`const calls=[];
    api.isla_lift=i=>(calls.push('up'+i),1);
    write=t=>{if(t.length!==2400)throw Error("room mask")};
    api.isla_room_floor=()=>{};api.isla_room_body=()=>{};
    api.isla_room_frame=()=>{};api.isla_restored_cell=()=>-1;
    api.isla_can_drop=()=>1;
    api.isla_drop=(i,x,y,commit)=>calls.push([i,x,y,commit].join(':'));
    const b=visiblePeople.find(v=>v.i===0);
    cursor.x=b.x+16;cursor.y=b.bottom-16;`);
  g.x=g.run('cursor.x');g.y=g.run('cursor.y');
  g.key=key=>g.events.keydown({key,target:{closest:()=>null}});
  return g;
}

test('450 ms capturan al vecino pintado; un toque corto abre la ficha y un arrastre desplaza el mapa',()=>{
  const g=lifting(), {x,y}=g;
  g.event('down',x,y);g.frame(1149);assert.equal(g.run('lift.up'),false);
  g.frame(1150);assert.equal(g.run('lift.up && personAt(cursor.x,cursor.y)===-1'),true);
  g.event('move',x+64,y);g.event('up',x+64,y);
  assert.equal(g.run('calls.join("/")'),'up0/0:8:6:1');
  assert.equal(g.run('selected'),-1);
  const m=lifting();
  m.event('down',x,y);m.event('move',x-80,y);m.frame(1300);m.event('up',x-80,y);
  assert.equal(m.run('!lift && cam.x>0 && !calls.length'),true);
  const t=lifting();t.tapAt(x,y);assert.equal(t.run('selected'),0);
});

test('al caminar durante la espera, sigue al vecino original aunque otro pase bajo el dedo',()=>{
  const g=lifting(),{x,y}=g;
  g.event('down',x,y);
  g.run('visiblePeople[0].x+=23;visiblePeople[1].x=cursor.x-16');
  assert.equal(g.run('personAt(cursor.x,cursor.y)'),1);
  g.frame(1150);g.event('up',x,y);
  assert.equal(g.run("calls.join('/')"),'up0/0:6:6:1');
  assert.equal(g.run('selected'),-1);
});

test('si el vecino ya no está a un paso no captura a nadie ni abre la ficha',()=>{
  const g=lifting(),{x,y}=g;
  g.event('down',x,y);g.run('visiblePeople[0].x+=80');g.frame(1150);g.event('up',x,y);
  assert.equal(g.run('!lift && selected<0 && !calls.length'),true);
});

test('un cruce de vecinos no cambia la identidad; un segundo dedo cancela sin colocar',()=>{
  const g=lifting(),{x,y}=g;
  g.event('down',x,y);g.run('visiblePeople[0].i=1');g.frame(1200);g.event('up',x,y);
  assert.equal(g.run('!calls.length && selected<0'),true);
  for(const time of [850,1200]) {
    const h=lifting();
    h.event('down',x,y);h.frame(time);h.event('down',x+80,y,2);
    h.event('move',x+230,y,2);h.event('up',x+230,y,2);h.event('up',x,y);
    assert.equal(h.run('!lift && selected<0'),true);
    assert.equal(h.run('zoom!==1'),time===850);
    assert.equal(h.run('calls.join("/")'),time===850?'':'up0/0:6:6:0');
  }
});

test('Enter y A distinguen pulsar de soltar; Escape y desconexión cancelan',()=>{
  const g=lifting();g.key('Enter');g.frame(1260);g.key('ArrowRight');
  g.events.keyup({key:'Enter'});
  assert.equal(g.run('calls.join("/")'),'up0/0:7:6:1');
  const h=lifting();
  h.run(`const pad={id:'Q',index:0,mapping:'standard',buttons:Array.from({length:16},()=>({pressed:false}))};
    let active=[pad];globalThis.navigator={getGamepads:()=>active};gamepad();
    pad.buttons[0].pressed=true; gamepad()`);
  h.frame(1200);h.run('gamepad();gamepad()');h.key('ArrowRight');
  h.run('active=[];gamepad()');
  assert.equal(h.run('calls.join("/")'),'up0/0:6:6:0');
  const j=lifting();j.key('Enter');j.frame(1200);j.key('Escape');j.events.keyup({key:'Enter'});
  assert.equal(j.run('!lift && selected<0 && calls.length===2'),true);
});

test('en la casa Esc cancela el traslado, no la habitación',()=>{
  const g=lifting();
  g.data.objects=[[17,2,2,1]];g.people[0].inside=17;
  g.run('inside=17;refresh();const body=visiblePeople[0];cursor.x=2*(body.x+16);cursor.y=2*(body.bottom-16)');
  g.key('Enter');g.frame(1220);g.key('Escape');
  assert.equal(g.run('!lift && inside===17 && calls.length===2'),true);
});

test('el botón secundario y el central no pintan ni guardan terreno',()=>{
  const g=game();g.frame(0);
  g.run("show(true,'edit'); mode='construir'; item=1; let painted=0;api.isla_paint=()=>(painted++,0)");
  const c=g.elements.c;
  for (const button of [2,1,3,4]) {
    const e={clientX:60,clientY:75,pointerId:1,button};
    c.onpointerdown(e); c.onpointerup(e);
  }
  assert.equal(g.run('painted'),0);
  assert.equal(g.counts()[0],0);
  const primary={clientX:60,clientY:75,pointerId:1,button:0};
  c.onpointerdown(primary); c.onpointerup(primary);
  assert.equal(g.run('painted'),1);
});

test('el suelo se pinta con cada toque y los edificios siguen pidiendo confirmar',()=>{
  const g=game();g.frame(0);
  g.run("show(true,'edit');mode='construir';item=1;let painted=0;api.isla_paint=()=>(painted++,0);api.isla_place=()=>0");
  g.tapAt(100,110);g.tapAt(170,110);g.tapAt(240,110);
  assert.equal(g.run('painted'),3);assert.equal(g.run('plan'),null);
  assert.equal(g.elements.plan.hidden,true);
  g.run('item=ITEMS.findIndex(it=>it[2]===null)');
  g.tapAt(100,200);
  assert.equal(g.elements.confirmPlan.hidden,false);assert.equal(g.run('painted'),3);
});
test('mover solo aplica al confirmar; no cobra ni guarda al cancelar o rechazar',()=>{
  const g=game();g.data.objects=[[9,2,2,1]];
  g.run("refresh();show(true,'edit');mode='mover';api.isla_move=(...a)=>{api.args=a;return 0}");
  g.tapAt(100,110);g.tapAt(430,300);
  assert.equal(g.run('origin[0]'),9);assert.equal(g.elements.confirmPlan.hidden,false);
  g.elements.cancelPlan.onclick();assert.equal(g.run('plan'),null);
  assert.deepEqual(g.counts(),[0,3]);
  g.tapAt(100,110);g.run('api.isla_preview=()=>4');g.tapAt(430,300);
  assert.equal(g.elements.confirmPlan.disabled,true);g.elements.confirmPlan.onclick();
  assert.deepEqual(g.counts(),[0,3]);
  g.run('api.isla_preview=()=>0');g.tapAt(430,300);g.elements.confirmPlan.onclick();
  assert.equal(g.run('JSON.stringify(api.args)'),'[2,1,11,5]');
  assert.deepEqual(g.counts(),[1,4]);assert.equal(g.run('origin'),null);
});

test('el mar cubre el borde y no admite construcción',()=>{
  const g=game();g.frame(0);
  g.run('state.w=20;state.h=15;zoom=1;draw();');
  assert.equal(g.run('cam.x'),-5);assert.equal(g.run('cam.y'),-2.5);
  assert.equal(g.run('let outsidePainted=0;const paintOcean=ocean;ocean=(...args)=>{outsidePainted++;paintOcean(...args)};draw();outsidePainted'), 330);
  g.run("mode='construir'; item=1;api.isla_paint=()=>{throw new Error('El mar no es editable')}");
  g.tapAt(14,30);assert.deepEqual(g.counts(),[0,2]);
});
test('zoom conserva el punto elegido y no cambia en interiores',()=>{
  const g=game();g.frame(20);
  g.run('cam={x:2,y:3};zoom=1.5;setZoom(1,{x:288,y:192});');
  assert.equal(g.run('cam.x+288/(zoom*T)'),8);
  assert.equal(g.run('cam.y+192/(zoom*T)'),7);
  assert.equal(g.run('inside=1;setZoom(-1);zoom'),2);assert.deepEqual(g.counts(),[0,2]);
});
test('menú cerrado, guardado manual, pensamiento y retratos sin contador',()=>{
  const g=game();g.frame(350);
  g.elements.menu.onclick();g.elements.who.onclick();
  assert.equal(g.elements.list.children.length,3); // editar + dos vecinos
  assert.equal(g.elements.list.children[2].children[1].text,'Vecino 1');
  assert.equal(g.elements.tools.hidden,true);
  g.tapAt(195,199);assert.equal(g.run('selected'),-1);
  assert.equal(g.elements.tools.hidden,true);
  g.people[0].worried=1;
  g.run('refresh()');g.tapAt(185,199);
  assert.match(g.elements.thought.text,/me preocupa/);
  assert.deepEqual(g.counts(),[0,3]);
  g.elements.menu.onclick();g.elements.store.onclick();assert.deepEqual(g.counts(),[1,3]);
});

test('la bandeja sustituye a los botones, retrocede paso a paso y dibuja la plaza',()=>{
  const g=game();g.frame(0);
  g.run('state.objects=[[1,7,3,3],[2,12,8,8],[3,40,1,1]];draw();');
  g.elements.menu.onclick();g.elements.pencil.onclick();
  assert.equal(g.elements.tools.hidden,true);
  g.elements.list.children[0].onclick();g.elements.menu.onclick();
  assert.equal(g.run('tray'),'edit');assert.equal(g.run('category'),null);
  g.elements.menu.onclick();
  assert.equal(g.elements.tools.hidden,false);assert.equal(g.elements.list.hidden,true);
  g.elements.pencil.onclick();g.tapAt(100,110);
  assert.equal(g.run('toolsOpen'),false);assert.deepEqual(g.counts(),[0,2]);
});

test('la ficha junta pensamiento y acciones, y la comida se abre dentro',()=>{
  const g=game();g.frame(350);
  g.tapAt(g.positions()[0]+16,6*32+14);
  assert.equal(g.elements.card.hidden,false);
  const names=()=>g.elements.choices.children.map(b=>b.text);
  assert.equal(g.elements.summary.hidden,false);
  assert.equal(g.elements.drawer.hidden,true);
  g.elements.actionsBtn.onclick();
  assert.deepEqual(names(),['‹ Volver','Comida','Vestimenta','Objeto']);
  g.elements.choices.children[1].onclick();
  assert.deepEqual(names(), ['‹ Volver','Arroz ×2','Pan ×1']);assert.deepEqual(g.counts(),[0,2]);
  g.elements.cardClose.onclick();assert.equal(g.elements.card.hidden,false);
  assert.equal(g.run('page'),'Acciones');
  g.elements.cardClose.onclick();assert.equal(g.elements.summary.hidden,false);
  g.elements.cardClose.onclick();assert.equal(g.elements.card.hidden,true);
});

test('no consume un espacio ni guarda al repetir una receta', () => {
  const g = game();
  g.run('write=()=>{};api.isla_invent=()=>-2');
  g.run("$('dish').value='Prueba';$('invent').onclick()");
  assert.match(g.elements.msg.text, /Ya creaste/);
  assert.equal(g.elements.dish.value, 'Prueba');
  assert.deepEqual(g.counts(), [0, 2]);
});

test('Esc, la puerta y una casa retirada cierran la ficha al salir', () => {
  for (const exit of ['tecla', 'puerta', 'retirada']) {
    const g = game();
    g.data.objects = [[17, 2, 2, 1]];
    g.people[0].inside = 17;
    g.run('inside=17;selected=0;refresh()');
    assert.equal(g.elements.card.hidden, false);
    g.elements.giftBtn.onclick();
    if (exit !== 'retirada') {
      const esc = () => g.events.keydown({ key: 'Escape', target: {closest: () => null} });
      esc(); assert.equal(g.run('page'), ''); assert.equal(g.run('selected'),0);
      esc(); assert.equal(g.run('inside'), 17); assert.equal(g.run('selected'),-1);
      if (exit === 'tecla') esc();
      else g.tapAt(480, 600);
    }
    if (exit === 'retirada') { g.data.objects = []; g.run('refresh()'); }
    assert.equal(g.run('inside'), -1);
    assert.equal(g.run('selected'), -1);
    assert.equal(g.elements.card.hidden, true);
    assert.equal(g.run('page'), '');
    assert.equal(g.counts()[0], 0);
  }
});

test('la vista general deja mar no editable en los cuatro lados al crecer', () => {
  const g = game();
  g.run('zoom=1.5;setZoom(-1)');
  for (const [w,h] of [[24,16],[30,20],[40,30]]) {
    Object.assign(g.data, {w,h,tiles:'0'.repeat(w*h)});
    g.run('refresh(); cam={x:100,y:-100}; draw()');
    assert.ok(g.run('cam.x <= -1 && cam.y <= -1'));
    assert.ok(g.run('cam.x+viewW() >= state.w+1 && cam.y+viewH() >= state.h+1'));
    assert.equal(g.run('T*zoom%2'),0);
    g.run("mode='construir';item=1;api.isla_paint=()=>{throw Error('No editar mar')}");
    g.tapAt(12,10);
    g.run("mode='mirar';setZoom(1);setZoom(-1)");
    assert.equal(g.run('zoom'),g.run('overview(state)'));
  }
  assert.equal(g.counts()[0],0);
});

test('F5 antes del autoguardado restaura cámara y seis noticias, sin duplicarlas', () => {
  const g = game();
  g.run("playing=true;zoom=2;cam={x:7.5,y:4.25};log=['A','B','C','D','E','F'];draw()");
  g.events.pagehide();
  const saved = g.saved();
  assert.equal(saved.data, 'save-data');
  const h = game();
  h.run('refresh(false,' + JSON.stringify(saved) + ')');
  assert.equal(h.run('zoom'),2);
  assert.equal(h.run('cam.x'),7.5);
  assert.equal(h.run('cam.y'),4.25);
  assert.equal(h.run("log.join('')"), 'ABCDEF');
  h.data.news = [[9,0,0]];
  h.run('refresh();save()');
  assert.match(h.saved().news[0], /Vecino 0/);
  assert.deepEqual(h.saved().news.slice(1), ['A','B','C','D','E']);
});

test('guardado v6 sin metadatos, datos inválidos y reinicio no resucitan la partida', () => {
  const g = game();
  g.events.pagehide();
  g.run("zoom=1.5;refresh(false,{data:'legacy'});refresh(false,{camera:{x:5,y:6,zoom:0},news:42})");
  assert.equal(g.run('zoom'),1.5);
  assert.equal(g.run('log.length'),0);
  g.run("playing=true;localStorage.removeItem=()=>{};globalThis.location={reload(){}};$('reset').onclick();$('reset').onclick()");
  g.events.pagehide();
  assert.equal(g.counts()[0],0);
});

test('la visita pausa el reloj y al salir no avanza de golpe', () => {
  const g=game(); g.run('let calls=0;api.isla_tick=()=>calls++;play()');
  g.run('selected=0;renderView()');
  g.tick();g.tick();g.tick();
  assert.equal(g.run('calls'),0);
  assert.equal(g.elements.card.hidden,false);
  g.run("shortcut('Back')");g.tick();
  assert.equal(g.run('calls'),1);
  assert.equal(g.elements.card.hidden,true);
});

test('armario personal: regalar no viste, cambiar no modifica el look', () => {
  const g=game();
  g.run('selected=0;renderView()');
  const buttons=()=>g.elements.choices.children;
  const names=()=>buttons().map(b=>b.text);
  g.elements.actionsBtn.onclick();buttons()[2].onclick();
  assert.deepEqual(names(), ['‹ Volver','Inicial']);
  buttons()[0].onclick();buttons()[0].onclick();
  g.elements.giftBtn.onclick();buttons()[1].onclick();
  assert.match(names()[1], /Cielo/);
  g.run('api.isla_give=(i,k)=>{if(i!==0||k!==0) throw Error();return true}');
  g.people[0].wardrobe=3;g.data.gifts[0]=0;
  buttons()[1].onclick();
  assert.ok(!names().some(name=>name.includes('Cielo')));
  buttons()[0].onclick();buttons()[0].onclick();g.elements.actionsBtn.onclick();buttons()[2].onclick();
  assert.deepEqual(names(), ['‹ Volver','Inicial','Cielo']);
  assert.equal(g.people[0].outfit,0);
  g.run('api.isla_wear=(i,k)=>i===0&&k===1');
  g.people[0].outfit=1;buttons()[2].onclick();
  assert.equal(g.run('state.people[0].look'),0);
  assert.equal(g.run('state.people[0].outfit'),1);
  g.run('selected=1;renderView()');
  g.elements.actionsBtn.onclick();buttons()[2].onclick();
  assert.deepEqual(names(), ['‹ Volver','Inicial']);
  assert.deepEqual(g.counts(),[2,4]);
});

test('la ruta de ida y vuelta rodea la cama, incluso si sale a mitad de un paso', () => {
  for (const turnBack of [false,true]) {
    const g=game();
    g.data.objects=[[17,2,2,1]];
    g.people[0].inside=17;
    // A bed blocks the straight line to the mirror. Coordinates are source pixels.
    g.run(`art.room2={}; globalThis.ROOM_BLOCKS={2:[[94,73,146,118]]};
      Math.random=()=>0.4; inside=17; refresh(true);`);
    assert.equal(g.run('indoor.get(0).spot'),2);
    let last=[224,272], leaving=false, finished=false;
    for (let frame=1;frame<=240;frame++) {
      g.frame(frame*50);
      const a=g.run('indoor.get(0)');
      if (!a) { finished=true; break; }
      assert.ok(a.x+32<=188 || a.x>=292 || a.y+32<=146 || a.y>=236);
      const speed=leaving?145:70;
      assert.ok(Math.abs(last[0]-a.x)+Math.abs(last[1]-a.y)<=speed*0.05+1e-6);
      last=[a.x,a.y];
      if (!leaving && (turnBack ? frame===27 : !a.moving)) {
        if (!turnBack) assert.ok(a.y<146 && a.x<188);
        g.people[0].inside=-1; g.run('refresh(true)');
        leaving=true;
        assert.equal(g.run('visiblePeople.some(e=>e.i===0)'),false);
      }
    }
    assert.ok(leaving && finished);
    assert.ok(g.run('onMat('+last[0]+'+16,'+last[1]+'+24)'));
  }
});

test('los puntos de interés y el tapete están conectados en cada interior sin gráficos',()=>{
  const g=game();
  for (const kind of [2,3,5,6]) {
    assert.equal(g.run(`(()=>{
      const {door,spots,exit,routes}=roomLayout(${kind});
      return new Set([door,...spots]).size===spots.length+1 &&
        spots.every((cell,i)=>exit[cell]>=0 && routes[i][door]>=0);
    })()`),true);
  }
});

test('guardar y recargar conserva el paso y la pausa de interiores sin visitas',()=>{
  const g=game();
  g.data.objects=[[17,2,2,1],[18,2,10,1]];
  g.people[0].inside=17;g.people[1].inside=18;
  g.run('inside=17;refresh(true)');
  for (let n=1;n<=17;n++) g.frame(50*n);
  g.run('stepRoom(18,2,occupants(18),6);save()');
  const pose = game => game.run(`JSON.stringify([0,1].map(i=>{
    const a=indoor.get(i);
    return [a.room,a.cell,a.next,a.x,a.y,a.facing,a.spot,a.rest,a.moving];
  }))`);
  assert.equal(g.run('indoor.get(0).next!=null && !indoor.get(1).moving'),true);
  const reload=game();
  reload.data.objects=g.data.objects;
  reload.people[0].inside=17; reload.people[1].inside=18;
  reload.run('play('+JSON.stringify(g.saved())+');inside=17;draw()');
  assert.equal(pose(reload),pose(g));
  g.frame(900);reload.frame(50);
  assert.equal(pose(reload),pose(g));
});

test('una partida antigua o una posición no válida usa la entrada sin perder la partida',()=>{
  for (const data of [{}, {indoor:[{room:17,kind:2,cell:0,x:0,y:0,rest:1,spot:0,facing:'up'}]}]) {
    const g=game();
    g.data.objects=[[17,2,2,1]];g.people[0].inside=17;
    g.run('play('+JSON.stringify(data)+');inside=17;draw()');
    assert.equal(g.run('indoor.get(0).cell===roomLayout(2).door'),true);
  }
});

test('cada vecino conserva su paso en su habitación; una salida real sí borra la posición',()=>{
  const g=game();
  g.data.objects=[[17,2,2,1],[18,2,10,1]];
  g.people[0].inside=17;g.people[1].inside=18;
  g.run('inside=17;refresh(true)');
  for (let n=1;n<=17;n++) g.frame(50*n);
  const pose=()=>g.run('JSON.stringify(indoor.get(0))');
  const before=pose();
  assert.equal(g.run('indoor.get(0).moving'),true);
  g.tapAt(480,600);
  g.run('inside=18;draw()');g.frame(3300);
  assert.equal(g.run('visiblePeople.length===1 && visiblePeople[0].i===1'),true);
  g.run('leaveRoom();renderView()');g.frame(9100);
  g.run('inside=17;draw()');
  assert.equal(pose(),before);
  g.frame(9150);
  assert.notEqual(pose(),before);
  g.run('leaveRoom();renderView()');
  g.people[0].inside=-1;g.run('refresh(true)');
  assert.equal(g.run('indoor.has(0)'),false);
  g.people[0].inside=17;g.run('refresh(true);inside=17;draw()');
  assert.equal(g.run('indoor.get(0).y'),g.run('MAT.y'));
  assert.deepEqual(g.counts(),[0,5]);
});

test('cuando llegan juntos esperan a que se despeje la puerta y reservan destinos distintos',()=>{
  const g=game();
  g.data.objects=[[17,2,2,1]];
  g.people[0].inside=g.people[1].inside=17;
  g.run('inside=17;Math.random=()=>0;refresh(true)');
  assert.equal(g.run('visiblePeople.length'),1);
  for(let n=1;n<=15;n++) g.frame(n*50);
  assert.equal(g.run('visiblePeople.length'),2);
  assert.equal(g.run('indoor.get(0).spot!==indoor.get(1).spot'),true);
  g.people[1].inside=-1;
  g.run('refresh(true);leaveRoom();draw()');
  assert.equal(g.run('indoor.has(0) && !indoor.has(1)'),true);
  g.data.objects=[];
  g.run('refresh()');
  assert.equal(g.run('indoor.size'),0);
});

test('el paso por la puerta no duplica al vecino, la salida alcanza el felpudo', () => {
  const g=game();
  g.data.objects=[[17,2,2,1]];
  g.people[0].inside=17;g.people[0].x=5;
  g.run('refresh(true)');
  assert.equal(g.run('atDoor(0)'), true);
  g.frame(570);
  assert.equal(g.run('atDoor(0)'),false);
  g.run("inside=17;indoor.clear();draw()");
  for(let k=1;k<=14;k++)g.frame(570+k*50);
  g.people[0].inside=-1;g.run('refresh(true)');
  assert.equal(g.run('indoor.get(0).leaving'),true);
  assert.equal(g.run('visiblePeople.some(v=>v.i===0)'),false);
  for(let k=1;k<=65;k++)g.frame(1270+k*50);
  assert.equal(g.run('indoor.has(0)'),false);
  g.tapAt(480,600);assert.equal(g.run('inside'),-1);
});


test('doble toque en terreno libre alterna el zoom, nunca en agua, edición ni interiores',()=>{
  const g=game();
  g.run("zoom=1.5;state.tiles='0'.repeat(1200);draw()");
  g.tapAt(156,118);g.tapAt(156,118);assert.equal(g.run('zoom'),2);
  g.run("state.tiles='2'.repeat(1200)");
  g.tapAt(130,130);g.tapAt(130,130);assert.equal(g.run('zoom'),2);
  g.run("mode='construir';item=1;api.isla_paint=()=>1"); // Same ground: nothing changes.
  g.tapAt(130,130);g.tapAt(130,130);
  assert.equal(g.run('zoom'),2);assert.deepEqual(g.counts(),[0,2]);
});
test('flechas, Enter, Esc y menú usan una sola acción y respetan la visita',()=>{
  const g=game();g.frame(350);
  const press=key=>g.events.keydown({key,target:{closest:()=>null}});
  g.run('cursor.x=160;cursor.y=208');
  press('ArrowRight');assert.equal(g.run('cursor.x'),192);
  press('Enter');g.events.keyup({key:'Enter'});assert.equal(g.run('selected'),0);
  press('ArrowRight');assert.equal(g.run('cursor.x'),192);
  press('Escape');press('m');assert.equal(g.run('toolsOpen'),true);
  press('Escape');assert.equal(g.run('toolsOpen'),false);assert.deepEqual(g.counts(),[0,2]);
});
test('mando estándar simulado: conexión, pulsación única, desconexión, sin pasos fantasma',()=>{
  const g=game();
  g.run(`const pad={id:'Prueba',index:0,mapping:'standard',buttons:Array.from({length:16},()=>({pressed:false})),axes:[0,0]};
    let active=[pad];globalThis.navigator={getGamepads:()=>active};gamepad()`);
  g.run('pad.buttons[9].pressed=true;gamepad();gamepad()');
  assert.equal(g.run('toolsOpen'),true);
  g.run('active=[];gamepad();active=[pad];gamepad();gamepad()');
  assert.equal(g.run('toolsOpen'),true);
  g.run('pad.buttons[9].pressed=false;gamepad();pad.buttons[1].pressed=true;gamepad()');
  assert.equal(g.run('toolsOpen'),false);
  g.run('pad.axes=[1,0];pad.buttons[15].pressed=true;gamepad();gamepad()');
  assert.equal(g.run('cursor.x'),512);assert.deepEqual(g.counts(),[0,2]);
});
test('Select centra el mapa en el vecino de la ficha tras cambiar con R1, no en el primero',()=>{
  const g=game();
  Object.assign(g.people[0],{x:12,y:9});
  Object.assign(g.people[1],{x:26,y:18});
  g.run(`refresh(); zoom=2;
    const pad={id:'Prueba',index:0,mapping:'standard',buttons:Array.from({length:16},()=>({pressed:false})),axes:[0,0]};
    globalThis.navigator={getGamepads:()=>[pad]}; gamepad();
    function press(i) {
      pad.buttons[i].pressed=true; gamepad();
      pad.buttons[i].pressed=false; gamepad();
    }
    press(5); press(5);`);
  assert.equal(g.run('selected'),1);
  g.run('press(8)');
  assert.equal(g.run('cam.x+viewW()/2'),26);
  assert.equal(g.run('cam.y+viewH()/2'),18);
  assert.equal(g.run('zoom'),2);
  assert.equal(g.run('inside'),-1);
  assert.equal(g.elements.card.hidden,true);
  assert.deepEqual(g.counts(),[0,3]);
});

test('Select sin selección vuelve al principal y no mueve la cámara si no hay vecinos',()=>{
  const g=game();
  g.run("Object.assign(state.people[0],{x:21,y:14}); zoom=1.5; command('Home')");
  assert.equal(g.run('cam.x+viewW()/2'),21);
  assert.equal(g.run('cam.y+viewH()/2'),14);
  assert.equal(g.run('selected'),-1);
  g.run("state.people=[]; command('Home')");
  assert.equal(g.run('cam.x+viewW()/2'),21);
  assert.deepEqual(g.counts(),[0,2]);
});

test('Select no apunta a la última posición de un viajero ni cambia al vecino principal',()=>{
  const g=game();
  g.people[1].away=5;
  g.run("refresh(); zoom=2; cam={x:10,y:7}; playing=true; goTo(1); renderView(); command('Home')");
  assert.equal(g.run('selected'),1);
  assert.equal(g.run('cam.x===10 && cam.y===7'),true);
  assert.match(g.elements.reply.text,/viaje/);
  assert.deepEqual(g.counts(),[0,3]);
});

test('teclado del mando escribe, borra, confirma y permite cancelar sin cambiar el nombre',()=>{
  const g=game();
  g.run("const targetName={maxLength:12,value:''}; openKeys(targetName);");
  const keys=()=>g.elements.letters.children;
  const key=ch=>keys().find(b=>b.text===ch).onclick();
  key('L');key('a');key('⌫');key('i');key('a');key('Listo');
  assert.equal(g.run('targetName.value'),'Lia');
  g.run('openKeys(targetName)');key('a');g.run("command('Back')");
  assert.equal(g.run('targetName.value'),'Lia');
});

test('la visita encuadra la casa o el terreno real sin cambiar la cámara del mapa',()=>{
  const g=game();
  g.data.objects=[[17,2,2,1]];
  g.people[0].inside=17;
  g.data.tiles='3'.repeat(1200);
  g.run('refresh(); cam={x:1,y:2}; zoom=2; selected=0; renderView()');
  assert.equal(g.elements.place.text,'Casa');
  assert.equal(g.run('visitPlace(state.people[0]).id'),17);
  g.run('selected=1;renderView()');
  assert.equal(g.elements.place.text,'Playa');
  assert.equal(g.run('ctx===canvas.getContext("2d") && cam.x===1 && cam.y===2 && zoom===2'),true);
  g.people[0].away=5;
  g.run('selected=0;refresh()');
  assert.equal(g.elements.place.text,'De viaje');
  assert.equal(g.elements.visitActions.hidden,true);
});

test('al comer cambian la saciedad y los gustos de ese vecino, no los del otro',()=>{
  const g=game(), el=g.elements;
  g.run('selected=0;renderView()');
  assert.equal(el.percent.text,'80%');
  assert.equal(el.favorites.children[0].children[1].text,'?');
  el.actionsBtn.onclick(); el.choices.children[1].onclick();
  g.run('api.isla_feed=(i,food)=>i===0 && food===0');
  Object.assign(g.people[0],{hunger:0, favorites:[0,-1,-1], reactions:[2]});
  g.data.pantry[0]--;
  el.choices.children[1].onclick();
  assert.equal(el.fill.style.width,'100%');
  assert.equal(el.favorites.children[0].children[1].text,'Arroz');
  assert.match(el.reply.text,/encanta.*100%/);
  g.run('selected=1;renderView()');
  assert.equal(el.percent.text,'80%');
  assert.equal(el.favorites.children[0].children[1].text,'?');
  assert.equal(el.reply.hidden,true);
  assert.deepEqual(g.counts(),[1,3]);
});


test('el fondo cubre toda la visita al centro y en los extremos de cada interior',()=>{
  const g=game();
  g.people[0].inside=17;
  g.data.objects=[[17,2,2,1]];
  g.run(`refresh();selected=0;
    const painted=[], pen=$('scenery').getContext('2d');
    let sx=1,sy=1,tx=0,ty=0;
    pen.setTransform=(x,b,c,y,u,v)=>{sx=x;sy=y;tx=u;ty=v};
    pen.translate=(x,y)=>{tx+=sx*x;ty+=sy*y};
    pen.scale=(x,y)=>{sx*=x;sy*=y};
    function bounds(x,y,w,h){painted.push([x*sx+tx,y*sy+ty,w*sx,h*sy])}
    pen.drawImage=(_,x,y,w,h)=>bounds(x,y,w,h);
    pen.fillRect=bounds;`);
  for (const kind of [2,3,5,6]) for (const packed of [true,false]) {
    for (const x of [0,224,448]) {
      g.run(`state.objects[0][1]=${kind}; art.room${kind}=${packed?'{}':'null'};
        indoor.set(0,{room:17,x:${x}}); painted.length=0; visitBackground(state.people[0]);`);
      // The first draw is the complete sprite, or the base floor without a pack.
      const [l,t,w,h]=JSON.parse(g.run('JSON.stringify(painted[0])'));
      assert.ok(l<=0 && t<=0 && l+w>=304 && t+h>=320, 'interior '+kind+' con x='+x);
      assert.equal(w,960);
      assert.equal(h,640);
      if(x===224) assert.equal(l+w/2,152);
    }
  }
});

test('el perfil respeta el orden del núcleo, sin inventar amigos para llenar el top',()=>{
  const g=game();
  g.people[1].closest=[0,-1,-1];
  g.data.pairs=[{a:0,b:1,bond:3,confess:-1}];
  g.run('selected=1;refresh()');
  const rows=g.elements.bonds.children;
  assert.equal(rows.length,3);
  assert.equal(rows[0].children[1].children[0].text,g.people[0].name);
  assert.equal(rows[0].children[1].children[1].text,'amigos');
  assert.equal(rows[1].children.length,0);
  assert.equal(rows[2].children.length,0);
});

test('solo la parte visible del tapete de 16 por 16 sirve de salida',()=>{
  const g=game();
  assert.equal(g.run('weave.length===16 && weave.every(row=>row.length===16)'),true);
  assert.equal(g.run('onMat(240,300) && !onMat(240,256) && !onMat(277,300)'),true);
});

test('Acciones no ofrece editar, amistar ni viajar; Regalar ofrece ropa y comida con dibujo',()=>{
  const g=game(), el=g.elements;
  g.data.pairs=[{a:0,b:1,bond:0,fight:true,confess:-1,breakup:false}];
  g.run('refresh(); selected=0; renderView()');
  el.actionsBtn.onclick();
  assert.equal(el.social.children.length,0);
  assert.equal(el.choices.children.length,4);
  g.run('backVisit()'); el.giftBtn.onclick();
  const names=()=>el.choices.children.map(b=>b.text);
  assert.deepEqual(names(),['‹ Volver','Vestimenta','Comida']);
  el.choices.children[1].onclick();
  assert.deepEqual(names(),['‹ Volver','Cielo ×1','Arena ×1']);
  assert.ok(el.choices.children.slice(1).every(b=>b.children.length===1));
  el.choices.children[0].onclick(); el.choices.children[2].onclick();
  assert.deepEqual(names(),['‹ Volver','Arroz ×2','Pan ×1']);
  assert.ok(el.choices.children.slice(1).every(b=>b.children.length===1));
});

test('el aviso de pelea se atiende desde su propia pantalla',()=>{
  const g=game(), el=g.elements;
  g.data.pairs=[{a:0,b:1,bond:0,fight:true,confess:-1,breakup:false}];
  g.run('refresh(); renderView()');
  g.run('selected=0;renderView()');
  assert.equal(g.run('page'),'Aviso');
  assert.equal(el.social.children.length,2);
  assert.match(el.social.children[0].text,/No creo/);
  assert.match(el.social.children[1].text,/Vecino 0/);
  el.social.children[1].onclick();
  assert.equal(g.run('page'),'Respuesta');
  assert.match(el.thought.textContent,/Gracias/);
  assert.equal(g.data.pairs[0].fight,true);
  assert.equal(g.run('needsYou()'),-1);
});

test('el reloj se detiene mientras se edita desde la bandeja',()=>{
  const g=game();
  g.run('let steps=0; api.isla_tick=()=>steps++; play(); openEditor(0)');
  g.tick(); assert.equal(g.run('steps'),0);
  g.elements.cancelEdit.onclick(); g.tick(); assert.equal(g.run('steps'),0);
  g.elements.closeGallery.onclick(); g.tick(); assert.equal(g.run('steps'),1);
});

test('no se consume ni guarda un plato rechazado',()=>{
  const g=game(),el=g.elements;
  g.run('selected=0;renderView();api.isla_feed=()=>false');
  el.actionsBtn.onclick(); el.choices.children[1].onclick();
  el.choices.children[1].onclick();
  assert.equal(el.reply.hidden,false);
  assert.equal(el.percent.text,'80%');
  assert.equal(g.run('state.pantry[0]'),2);
  assert.deepEqual(g.counts(),[0,2]);
});

test('silueta → galería → perfil: borrador aislado, sin ropa ni vínculos',()=>{
  const g=game(), el=g.elements;
  Object.assign(g.people[1],{outfit:2,wardrobe:5,birthDate:19950412,age:31,gender:1,openTo:2,traits:[2,4,1,5],
    face:[1,2,7,1]});
  g.run("refresh();show(true,'people')");
  el.list.children[0].onclick();
  assert.equal(el.gallery.hidden,false);
  assert.equal(el.residents.children.length,2);
  el.residents.children[1].onclick();
  assert.equal(el.gallery.hidden,true);
  assert.equal(el.profileForm.hidden,false);
  assert.deepEqual(el.profileTabs.children.map(b=>b.text),['Datos','Apariencia','Carácter','Romance']);
  const step = i=>el.editFields.children[i].children[3].onclick();
  step(0);
  el.profileTabs.children[1].onclick(); step(0); step(2);
  assert.equal(g.run('dateNumber(editing.birth)'),19950413);
  assert.equal(g.run('editing.face.join()'),'2,2,8,1');
  assert.equal(g.run('state.people[1].face.join()'),'1,2,7,1');
  g.run("command('Back')");
  assert.equal(el.gallery.hidden,false);
  el.residents.children[1].onclick();
  assert.equal(g.run('dateNumber(editing.birth)'),19950412);
  el.newName.value='  Mar  ';
  step(0);
  el.profileTabs.children[1].onclick(); step(1);
  el.profileTabs.children[2].onclick(); step(1);
  el.profileTabs.children[3].onclick();el.editFields.children[1].onclick();
  g.run('let payload,who;write=s=>{payload=s}; api.isla_profile=id=>{who=id;return true}');
  el.applyEdit.onclick();
  assert.equal(g.run('who'),1);
  assert.equal(g.run('payload'),'Mar\n2 5 1 5 1 3 19950413 1 3 7 1');
  assert.equal(g.run('state.people[1].outfit'),2);
  assert.equal(g.run('state.people[1].wardrobe'),5);
  assert.equal(g.counts()[0],1);
  assert.equal(el.gallery.hidden,false);
  g.run("command('Back')");
  assert.equal(el.editor.hidden,true);
});

test('un doble clic no regala ni sirve el siguiente plato cuando se reordena la lista',()=>{
  for (const gift of [true,false]) {
    const g=game(), el=g.elements, first=()=>el.choices.children[1];
    g.data.pantry=[1,1];
    g.people[0].snacks=gift ? [-1,-1,-1] : [0,1,-1];
    g.run('refresh();selected=0;renderView()');
    const api=g.run('api');
    api.isla_gift_food=(i,id)=>{ g.data.pantry[id]--; return true; };
    api.isla_eat_gift=i=>{ g.people[i].snacks.shift(); return true; };
    if (gift) { el.giftBtn.onclick();el.choices.children[2].onclick(); }
    else { el.actionsBtn.onclick();first().onclick(); }
    const click={clientX:40,clientY:150,detail:1};
    assert.match(first().text,/Arroz/);
    first().onclick(click);
    assert.match(first().text,/Sopa/);
    // A replacement button can start a fresh native click count.
    first().onclick(click);
    assert.equal(g.counts()[0],1);
    assert.equal(gift ? g.data.pantry[1] : g.people[0].snacks[0],1);
    g.frame(650);
    first().onclick(click);
    assert.equal(g.counts()[0],2);
  }
});

test('dos toques en filas distintas sí permiten dar dos platos',()=>{
  const g=game(), el=g.elements;
  g.run('selected=0;renderView();api.isla_feed=()=>true');
  Object.assign(g.people[0],{tasted:1,reactions:[-1,0,0]});
  el.actionsBtn.onclick(); el.choices.children[1].onclick();
  el.choices.children[1].onclick({clientX:50,clientY:110,detail:1});
  const title=el.choices.children[1].children[0];
  assert.equal(title.text,'Arroz ×2');
  assert.equal(title.children[1].text,'No le gusta');
  el.choices.children[2].onclick({clientX:50,clientY:155,detail:1});
  assert.equal(g.counts()[0],2);
});

test('regalar guarda comida; servir usa solo la porción del vecino',()=>{
  const g=game(), el=g.elements, buttons=()=>el.choices.children;
  g.people[0].snacks=[-1,-1,-1];
  g.run('refresh(); selected=0;renderView();api.isla_gift_food=(i,id)=>i===0&&id===2');
  el.giftBtn.onclick();buttons()[2].onclick();
  g.people[0].snacks[0]=2;g.data.pantry[2]=0;
  buttons()[2].onclick();
  assert.equal(g.run('state.people[0].hunger'),20);
  assert.equal(g.run('state.pantry[2]'),0);
  buttons()[0].onclick();buttons()[0].onclick();
  el.actionsBtn.onclick();buttons()[1].onclick();
  assert.match(buttons()[1].text,/Servir Pan/);
  g.run('api.isla_eat_gift=i=>i===0');
  g.people[0].snacks[0]=-1;
  buttons()[1].onclick();
  assert.equal(g.run('state.pantry[2]'),0);
  assert.equal(g.counts()[0],2);
});

test('una isla con varios grupos vuelve a la página del vecino y no guarda al cancelar',()=>{
  const g=game(), el=g.elements;
  g.people.push(...[2,3,4,5,6].map(i=>({...g.people[0],name:'Prueba '+i})));
  g.run('refresh();openEditor();command("Next")');
  assert.equal(el.galleryPage.text,'2 / 3');
  el.residents.children[2].onclick();
  assert.equal(g.run('editing.id'),5);
  g.run('command("Next")');
  assert.equal(g.run('editing.tab'),1);
  g.run('command("Back")');
  assert.equal(el.galleryPage.text,'2 / 3');
  el.nextGallery.onclick();
  assert.equal(el.residents.children.length,1);
  el.residents.children[0].onclick();
  el.newName.value='  ';
  el.applyEdit.onclick();
  assert.equal(g.run('editing.id'),6);
  assert.equal(g.counts()[0],0);
  assert.match(el.editMessage.text,/nombre/);
});

test('el retrato combina piel y ojos independientes con la prenda puesta',()=>{
  const g=game();
  g.run(`const layers=[];
    for (const k of ['skin2','eyes3','outfit2','hair9','hair8']) art[k]={id:k};
    $('preview').getContext('2d').drawImage=img=>{ if(img.id) layers.push(img.id) };
    const p={look:0,face:[2,3,4,1],outfit:2};
    sheetOf(p);sheetOf({...p,face:[2,3,4,0]});sheetOf(p)`);
  assert.equal(g.run('layers.join()'),'skin2,eyes3,outfit2,hair9,skin2,eyes3,outfit2,hair8');
});

test('nacimiento: 29 de febrero, meses cortos y rechazo de fechas futuras',()=>{
  const g=game(), el=g.elements;
  Object.assign(g.people[0],{birthDate:20000229,age:26});
  g.run("refresh();openEditor(0)");
  const step = i=>el.editFields.children[i].children[3].onclick();
  const ymd=()=>g.run('dateNumber(editing.birth)');
  assert.equal(el.draftAge.text,'26 años');
  step(2);
  assert.equal(ymd(),20010228);
  step(0);
  assert.equal(ymd(),20010201);
  step(1);
  assert.equal(ymd(),20010301);
  assert.equal(g.run('state.people[0].birthDate'),20000229);
  g.run('editing.birth=dateParts(20991231);api.isla_profile=()=>{throw Error("future")};');
  el.applyEdit.onclick();
  assert.equal(g.run('editing.tab'),0);
  assert.match(el.editMessage.text,/fecha/);
  assert.equal(g.counts()[0],0);
});

test('la fecha local no se convierte a UTC al guardar una partida',()=>{
  const g=game();
  assert.equal(g.run('localDay({getFullYear:()=>2026,getMonth:()=>11,getDate:()=>31})'),20261231);
  assert.equal(g.run('monthDays(dateParts(20000201))'),29);
  assert.equal(g.run('monthDays(dateParts(21000201))'),28);
  assert.equal(g.run('dateNumber(dateParts(19980207))'),19980207);
});

test('el catálogo completo expone 29 cortes y no inventa un séptimo tono en los tres últimos',()=>{
  const g=game(), el=g.elements;
  g.run(`for(let i=0;i<9;i++) art['skin'+i]={};
         for(let i=0;i<7;i++) art['eyes'+i]={};
         for(let h=0;h<29;h++) for(let c=0;c<(h<26?7:6);c++) art[hairKey(h,c)]={};
         openEditor(0);profileTab(1)`);
  assert.equal(g.run('setOptions(editing.face).join()'),'9,7,29,7');
  assert.equal(g.run('new Set(Array.from({length:29},(_,cut)=>Array.from({length:cut<26?7:6},(_,color)=>hairKey(cut,color))).flat()).size'),200);
  const step = i=>el.editFields.children[i].children[3].onclick();
  for (let i=0;i<6;i++) step(3);
  for (let i=0;i<26;i++) step(2);
  assert.equal(g.run('editing.face.join()'),'0,0,26,5');
  assert.equal(el.editFields.children[3].children[2].text,'6 / 6');
  step(3);
  assert.equal(g.run('editing.face[3]'),0);
  assert.equal(g.run('state.people[0].outfit'),0);
});

// A narrow bed across the middle leaves a clear strip near the lower wall.
test('la mira conserva la escala en ambos extremos y la cámara sigue solo al dedo en el borde',()=>{
  for (const z of ['overview(state)','3']) {
    const g=lifting();
    g.run('zoom='+z+';draw();const body=visiblePeople.find(b=>b.i===0)');
    const x=g.run('zoom*(body.x+16)'), y=g.run('zoom*(body.bottom-16)');
    g.event('down',x,y);g.frame(1200);
    assert.equal(g.run('lift?.up'),true);
    const before=g.run('cam.x'), scale=g.run('zoom');
    g.event('move',951,307);g.frame(1250);
    assert.equal(g.run('zoom'),scale);
    if(z==='3') assert.ok(g.run('cam.x')>before);
    g.events.blur();g.event('up',951,307);
    assert.equal(g.run('!lift && selected<0 && calls.length===2 && calls[1].endsWith(":0")'),true);
  }
});

test('no captura detrás de menús ni coloca al perder el toque',()=>{
  const g=lifting();
  g.run("show(true,'people')");
  g.event('down',g.x,g.y);g.frame(1450);g.event('up',g.x,g.y);
  assert.equal(g.run('calls.length===0 && selected<0'),true);
  const h=lifting();h.event('down',h.x,h.y);h.frame(1300);
  h.event('cancel',h.x,h.y);h.event('up',h.x,h.y);
  assert.equal(h.run("!lift && calls.join('/')==='up0/0:6:6:0'"),true);
});

// Same shape the core sends: who else is there and what is being said now.
const chatting = (others, speaker, line, more = {}) =>
  ({ with: others, speaker, line, about: -1, walk: 0, age: 3, t: 0, x: 0, y: 0, ...more });

test('encuentro exterior: se miran, se turnan y no se altera la amistad al dibujar',()=>{
  const g=game();
  Object.assign(g.people[0],{x:6,y:6,encounter:chatting([1],0,1)});
  Object.assign(g.people[1],{x:7,y:6,encounter:chatting([0],0,1)});
  g.run('refresh()');g.frame(800);
  assert.equal(g.run('!!encounterText(0) && !encounterText(1)'),true);
  assert.equal(g.run("talkFacing(0,id=>state.people[id])"),'right');
  assert.equal(g.run("talkFacing(1,id=>state.people[id])"),'left');
  for(const p of g.people)Object.assign(p.encounter,{speaker:1,line:19});
  g.run('refresh()');
  assert.equal(g.run('encounterText(0)'),"");
  assert.ok(['Otro día…','Ahora no puedo.'].includes(g.run('encounterText(1)')));
  for(const p of g.people)Object.assign(p.encounter,{speaker:-1,line:0});
  g.run('refresh()');
  assert.equal(g.run('encounterText(0)+encounterText(1)'),'');
  assert.equal(g.counts()[0],0);
});

test('presentación entre tres: nombra a quien presenta y cada cual mira al que habla',()=>{
  const g=game();
  g.people.push({...g.people[0],name:'Mara',x:9,y:6,gender:0});
  const who=[{name:'Ana',x:6,y:6},{name:'Leo',x:8,y:6},{}];
  who.forEach((o,i)=>Object.assign(g.people[i],o,{group:1,
    encounter:chatting([0,1,2].filter(n=>n!==i),0,12,{about:2})}));
  g.run('refresh()');g.frame(800);
  assert.equal(g.run('encounterText(0)'),'Leo, ella es Mara.');
  assert.equal(g.run("talkFacing(1,id=>state.people[id])"),'left');
  assert.equal(g.run("talkFacing(2,id=>state.people[id])"),'left');
  assert.equal(spoken(g).length,1);
});

test('encuentro interior: usa las rutas de la sala, mira a la pareja y sigue caminando',()=>{
  const g=game();
  g.data.objects=[[17,2,2,1]];
  g.people[0].inside=g.people[1].inside=17;
  g.run('inside=17;refresh();const seats=roomLayout(2).meeting;');
  for(let i=0;i<2;i++){
    const cell=g.run('seats['+i+']');
    g.people[i].encounter=chatting([1-i],0,1,{x:g.run('roomX('+cell+')'),y:g.run('roomY('+cell+')')});
    g.run('const pos'+i+'='+cell+';indoor.set('+i+',{room:17,kind:2,cell:pos'+i+',x:roomX(pos'+i+'),y:roomY(pos'+i+'),spot:-1,rest:0})');
  }
  g.run('refresh()');g.frame(30);
  assert.equal(g.run("indoor.get(0).facing==='right' && indoor.get(1).facing==='left' && !!indoor.get(0).line && !indoor.get(1).line"),true);
  assert.equal(spoken(g).length,1);
  for(const p of g.people) delete p.encounter;
  g.run('refresh()');g.frame(50);
  assert.equal(g.run('indoor.get(0).spot>=0 && indoor.get(1).spot>=0'),true);
});

function visitRoom() {
  const g = game();
  g.data.objects=[[17,2,2,1]];
  g.people[0].inside=g.people[1].inside=17;
  g.people[0].home=17;
  g.people[1].visit={host:0,phase:0,chatted:false};
  g.run(`art.room2={}; globalThis.ROOM_BLOCKS={2:[[94,73,146,118]]};
         inside=17;refresh(true)`);
  return g;
}

test('visita sin ficha: rodean la cama, se miran, toman turnos y siguen su rutina',()=>{
  const g=visitRoom();
  for (let k=1;k<=140;k++) {
    g.frame(k*50);
    const [a,b]=g.run('[indoor.get(0), indoor.get(1)]');
    for(const o of [a,b]) if(o) assert.ok(o.x+32<=188 || o.x>=292 || o.y+32<=146 || o.y>=236);
    if (b) assert.ok(Math.abs(a.x-b.x)>=32 || Math.abs(a.y-b.y)>=32);
  }
  const pose=()=>g.run('JSON.stringify([indoor.get(0),indoor.get(1)])');
  assert.equal(g.run('indoor.get(0).facing==="right" && indoor.get(1).facing==="left"'),true);
  assert.equal(g.run('indoor.get(1).x-indoor.get(0).x'),48);
  assert.equal(g.run('indoor.get(0).y===indoor.get(1).y && !indoor.get(0).line && !indoor.get(1).line'),true);
  g.people[1].visit={host:0,phase:1,chatted:true};
  g.run('refresh(true)');
  assert.equal(g.run('!indoor.get(0).line && !!indoor.get(1).line'),true);
  const before=pose();
  g.run('leaveRoom();renderView();inside=17;draw();renderView()');
  assert.equal(pose(),before);
  g.data.pairs=[{a:1,b:0,fight:true}];
  g.people[1].visit.phase=2;
  g.run('refresh(true)');
  assert.equal(g.run('indoor.get(0).line'), 'Necesito un rato.');
  assert.equal(g.run('indoor.get(1).line'), '');
  delete g.people[1].visit;
  g.run('refresh(true)');
  g.frame(7050);
  assert.equal(g.run('[0,1].every(i=>!indoor.get(i).greeting && indoor.get(i).moving)'),true);
});

test('sin mirar la casa siguen los pasos; al volver no reinician desde el tapete',()=>{
  const g=visitRoom();
  g.run('leaveRoom();renderView();for(let j=0;j<9;j++)refresh(true)');
  const pose=g.run('indoor.get(0).cell');
  assert.notEqual(pose,g.run('roomLayout(2).door'));
  g.people[1].visit.phase=2;
  g.run('inside=17;refresh(true)');
  assert.equal(g.run('indoor.get(0).cell'),pose);
  assert.equal(g.run('!!indoor.get(0).line && !indoor.get(1).line'),true);
  g.run('save()');
  const copy=visitRoom();
  copy.people[1].visit.phase=2;
  copy.run('play('+JSON.stringify(g.saved())+');inside=17;draw()');
  assert.equal(copy.run('indoor.get(0).cell'),pose);
  assert.equal(copy.run('!!indoor.get(0).line && !indoor.get(1).line'),true);
  g.people[0].inside=-1;
  delete g.people[1].visit;
  g.run('refresh(true)');
  assert.equal(g.run('indoor.get(0).leaving && !indoor.get(1).greeting'),true);
});

test('dos visitas toman turnos sin bloquearse en el pasillo ni amontonarse',()=>{
  const g=visitRoom();
  g.people.push({...g.people[0],name:'Nora',home:19});
  for (let k=1;k<=280;k++) {
    if(k===10) g.run('refresh(true)');
    if(k===141) {
      g.people[2].visit=g.people[1].visit;
      delete g.people[1].visit;
      g.run('refresh(true)');
    }
    g.frame(50*k);
    const actors=g.run('Array.from(indoor.values())');
    for(let i=0;i<actors.length;i++) for(let j=0;j<i;j++)
      assert.ok(Math.abs(actors[i].x-actors[j].x)>=32 || Math.abs(actors[i].y-actors[j].y)>=32);
    if(k===140 || k===280) {
      const guest=k===140?1:2;
      assert.equal(actors.length,3);
      assert.equal(g.run('indoor.get(0).greeting.other'),guest);
      assert.equal(g.run('indoor.get('+guest+').moving'),false);
    }
  }
});

test('una respuesta guardada en curso no empieza otra vez en la entrada',()=>{
  const g=game();
  g.data.objects=[[17,2,2,1]];
  g.people[0].inside=g.people[1].inside=17;
  g.people[0].visit={host:1,phase:2,chatted:true};
  g.run('inside=17;refresh()');
  assert.equal(g.run('indoor.get(1).cell===roomLayout(2).meeting[0] && !!indoor.get(1).line'),true);
  assert.equal(g.run('indoor.get(0).cell===roomLayout(2).meeting[1] && !indoor.get(0).line'),true);
  g.data.hour=23;
  g.run('refresh(true)');
  assert.equal(g.run('!indoor.get(0).greeting && !indoor.get(1).greeting'),true);
});

test('el sabor neutral se recuerda y no revela platos sin probar de otro vecino',()=>{
  const g=game(), el=g.elements;
  Object.assign(g.people[0],{tasted:1,reactions:[0,0,1]});
  g.run('refresh(); selected=0;renderView()');
  el.actionsBtn.onclick();el.choices.children[1].onclick();
  assert.equal(el.choices.children[1].children.some(c=>c.children.some(tag=>tag.text==='Neutral')),true);
  assert.equal(el.choices.children[2].children.some(c=>c.children.some(tag=>tag.text==='Le gusta')),false);
  g.run('selected=1;renderView()');
  el.actionsBtn.onclick();el.choices.children[1].onclick();
  assert.equal(el.choices.children[1].children.some(c=>c.children.some(tag=>tag.text==='Neutral')),false);
});

// Two neighbours talking outdoors at columns `at`, seen with the given camera.
function talking(z, cam, at, rows = [6, 6]) {
  const g = game();
  g.run(`zoom=${z};cam={x:${cam[0]},y:${cam[1]}}`);
  g.people.forEach((p, i) => Object.assign(p, { x: at[i], y: rows[i], encounter: chatting([1 - i], 1, 3) }));
  g.run('refresh()'); g.frame(800);
  return g;
}
const spoken = g => JSON.parse(g.run('JSON.stringify(placedSpeech)'));

test('la frase queda sobre la cabeza del que habla en todos los zooms y posiciones', () => {
  for (const z of [1, 1.5, 2, 3]) {
    const w = 960 / z / 32, h = 640 / z / 32;
    // left, centre and right of the view
    for (const col of [1, Math.floor(w / 2), Math.floor(w) - 2]) {
      const g = talking(z, [4, 2], [4 + col, 4 + col - 1], [2 + Math.floor(h / 2), 2 + Math.floor(h / 2)]);
      const [s] = spoken(g);
      assert.ok(['¡Qué gusto!', '¡Hola! ¿Qué tal?'].includes(s.text));
      const head = (col - 1) * 32 * z / 2 + 8 * z; // speaker 1 is one column to the left
      assert.ok(Math.abs(s.x - head) < 0.01, 'anchor');
      assert.ok(s.l >= 2 && s.r <= 478 && s.t >= 2 && s.b <= 318, 'on screen');
      assert.ok(s.l < s.x + 60 && s.r > s.x - 60 && Math.abs(s.b - s.head) < 60, `near z=${z} col=${col}`);
    }
  }
});

test('junto al borde superior no tapa la cara y fuera de cámara no habla', () => {
  const g = talking(2, [0, 0], [5, 6], [0, 0]);
  const [s] = spoken(g);
  assert.ok(s.side !== 'above' && s.t >= 2);
  assert.ok(s.b <= s.head || s.t >= s.head + 10 || s.r <= s.x - 8 || s.l >= s.x + 8);
  g.run('cam={x:20,y:15}'); g.frame(850);
  assert.equal(spoken(g).length, 0);
});

test('una frase larga ocupa dos líneas dentro del ancho visible', () => {
  const g = game();
  const lines = g.run("wrapSpeech('Me alegra muchísimo que hayas venido a verme')");
  assert.ok(lines.length >= 2 && lines.every(l => l.length * 6.6 <= 150));
});

test('sin actividad rota por la isla; al cerrar una ficha manda la selección hasta desplazar',()=>{
  const g=game();
  g.frame(11999);assert.equal(g.run('watch.id'),-1);
  g.frame(12001);assert.equal(g.run('watch.id'),0);
  g.frame(23500);assert.equal(g.run('watch.id'),1);
  const h=lifting();
  h.tapAt(h.x,h.y);h.elements.cardClose.onclick();
  h.frame(41000);
  assert.equal(h.run('watch.id===0 && watch.pinned'),true);
  h.event('down',460,400);h.event('move',330,380);h.event('up',330,380);
  assert.equal(h.run('watch.id'),-1);
  h.frame(53001);assert.equal(h.run('watch.pinned'),false);
});

test('el diagrama sigue solo al encuentro, con todos los enlaces de dos a cuatro vecinos',()=>{
  for(const n of [2,3,4]){
    const g=game(), all=Array.from({length:n},(_,i)=>i);
    for(let i=2;i<n;i++)g.people.push({...g.people[0],x:7,y:7+i,name:'Persona '+i});
    all.forEach(i=>g.people[i].encounter=chatting(all.filter(k=>k!==i),0,1));
    g.data.pairs=[{a:0,b:1,bond:3,confess:-1}];
    g.run('refresh();follow(1);zoom=3');g.frame(400);
    assert.equal(g.run("panelGroup.join()"),all.join());
    assert.equal(g.run('groupLayout(panelGroup).edges.length'),n*(n-1)/2);
    assert.equal(g.run('groupLayout(panelGroup).edges[0].kind'),'friend');
    assert.equal(g.run('state.people.every(p=>p.x>=cam.x && p.x+1<=cam.x+viewW() && p.y>=cam.y && p.y+1<=cam.y+viewH())'),true);
    g.people.forEach(p=>delete p.encounter);g.run('refresh()');g.frame(43000);
    assert.equal(g.run('panelGroup.length===0 && watch.id===1'),true);
  }
});

test('el conflicto tiene prioridad y no se inventan parentescos o matrimonios',()=>{
  const g=game();
  for(const [data,kind] of [[{bond:2},'known'],[{bond:4},'friend'],[{family:1},'family'],
    [{crush:1},'love'],[{bond:5,married:1},'married'],[{ex:1,bond:4},'former'],
    [{fight:1,bond:5},'fight'],[{bond:0},'unknown']]){
    assert.equal(g.run('linkKind('+JSON.stringify(data)+')'),kind);
  }
});

test('al sacar del encuadre el tejado también se retira el área de clic del retrato',()=>{
  const g=game();
  g.data.objects=[[17,2,6,5]];g.people[0].inside=17;
  g.run('refresh();zoom=3;cam.y=1');
  assert.equal(g.run('balloons().length'),1);
  g.run('cam.y=10');
  assert.equal(g.run('balloons().length'),0);
  g.run('cam.y=1;cam.x=18');
  assert.equal(g.run('balloons().length'),0);
});

test('el tapete exige una espera seguida y conserva la captura al cambiar de escena',()=>{
  const g=lifting();
  g.data.objects=[[17,2,2,1]];g.people[0].inside=17;
  g.run('globalThis').moveOut=i=>{g.people[i].inside=-1};
  g.run(`inside=17;refresh();const body=visiblePeople[0];
    api.isla_carry_out=i=>{calls.push('out'+i);moveOut(i);return 1};
    cursor.x=2*(body.x+16);cursor.y=2*(body.bottom-16)`);
  const x=g.run('cursor.x'), y=g.run('cursor.y');
  g.event('down',x,y);g.frame(1200);g.event('move',480,586);g.frame(1590);
  g.event('move',480,424);g.frame(1610);g.event('move',480,586);g.frame(2409);
  assert.equal(g.run('lift.up && inside===17 && calls.length===1'),true);
  g.frame(2410);
  assert.equal(g.run("lift.up && lift.i===0 && lift.room===-1 && inside===-1 && calls.join()==='up0,out0'"),true);
  g.event('move',365,290);g.frame(2630);g.event('up',365,290);
  assert.equal(g.run('!lift && calls.length===3 && watch.pinned && watch.id===0'),true);
});

test('la soledad solo pide compañía, no fuerza un vínculo y admite decir que no',()=>{
  const g=game();g.people[0].happiness=25;
  g.run('refresh();selected=0;renderView()');
  assert.equal(g.elements.social.children.length,2);
  g.elements.social.children[0].onclick();
  assert.equal(g.run('needsYou()'),-1);
  assert.equal(g.data.pairs.length,0);
  assert.match(g.elements.reply.textContent,/tiempo/);
});

test('mientras se mantiene presionado, el vecino no avanza; al soltar termina su paso',()=>{
  const g=lifting();
  g.run('const holds=[];api.isla_hold=i=>holds.push(i)');
  const seen=()=>g.run('visiblePeople.find(v=>v.i===0).x');
  g.event('down',g.x,g.y);
  const start=seen();
  g.frame(900);g.frame(1100);
  assert.equal(seen(),start);
  g.run('cancelLift()');g.frame(1101);
  assert.ok(Math.abs(seen()-start)<1,'no salta al soltar');
  g.frame(1400);
  assert.equal(seen(),g.run('state.people[0].x*32'));
});

test('el reloj avisa al núcleo a quién se está presionando',()=>{
  const g=game();g.frame(700);
  g.run(`const holds=[];api.isla_hold=i=>holds.push(i);api.isla_tick=()=>{};play();
    lift={i:0,up:false,source:'pointer',room:-1,p:{x:0,y:0},at:1e9}`);
  g.tick();
  g.run('lift=null');g.tick();
  assert.equal(g.run('holds.join()'),'0,-1');
});

test('el signo de exclamación va sobre el vecino y en la lista, no sobre la casa',()=>{
  const g=game();g.people[1].worried=1;g.run('refresh()');g.frame(800);
  assert.equal(g.run('badges.map(b=>b.i).join()'),'1');
  g.data.objects=[[17,2,6,5]];g.people[1].inside=17;
  g.run('refresh();zoom=3;cam.y=1');g.frame(1600);
  assert.equal(g.run('balloons().length'),1); // The portrait is still there.
  assert.equal(g.run('badges.length'),0);
  g.run('inside=17;renderView()');g.frame(2200);
  assert.equal(g.run('badges.map(b=>b.i).join()'),'1');
  g.run('inside=-1;zoom=1;renderView()');
  g.run("show(true,'people');renderView()");
  assert.ok(g.elements.list.children.some(b=>b.title==='Vecino 1 te necesita'));
  g.run('show(false);selected=1;renderView()');
  assert.equal(g.run('page'),'Aviso');
  assert.equal(g.elements.social.children.length,2);
});

test('una pelea escuchada no tapa «Algo me preocupa» al visitar su casa',()=>{
  for (const answer of [0,1]) {
    const g=game(), el=g.elements;
    g.data.objects=[[17,2,6,5]];g.people[0].inside=17;g.people[0].worried=1;
    g.data.pairs=[{a:0,b:1,fight:true,confess:-1,breakup:false}];
    g.run('refresh();heard.add(issueKey(state.pairs[0]));goTo(0);renderView()');
    assert.equal(g.run('page'),'Aviso');
    assert.match(el.thought.text,/me preocupa/);
    assert.equal(el.social.children.length,2);
    g.run('api.isla_worry=i=>{apiMock.calm(i);return 1}');
    el.social.children[answer].onclick();
    assert.equal(g.run('page'),'Respuesta');
    assert.equal(g.run('needsYou()'),-1);
    assert.match(el.thought.text,/Gracias|gracias/);
    assert.equal(g.data.pairs[0].fight,true);
    assert.equal(g.counts()[0],1);
  }
});

test('una pelea atendida no oculta otra pendiente; un Aviso viejo ofrece una salida',()=>{
  const g=game(), el=g.elements;
  g.people.push({...g.people[1],name:'Alba',x:14});
  g.data.pairs=[1,2].map(b=>({a:0,b,fight:true,confess:-1,breakup:false}));
  g.run('refresh();heard.add(issueKey(state.pairs[0]));selected=0;renderView()');
  assert.equal(el.social.children.length,2);
  assert.match(el.thought.text,/Alba/);
  g.data.pairs=[];g.run('refresh()');
  assert.equal(el.social.children.length,2);
  assert.doesNotMatch(el.thought.text,/Discutí|preocupa/);
  el.social.children[0].onclick();
  assert.equal(g.run('page'),'Acciones');
});

test('el vecino sigue alzado hasta soltarlo aunque otros conversen cerca',()=>{
  const g=lifting();
  g.event('down',g.x,g.y);g.frame(1200);
  assert.equal(g.run('lift.up'),true);
  g.people[1].encounter=chatting([],1,6);
  for(const now of [1900,2600,4000]){ g.run('refresh(true)'); g.frame(now); }
  assert.equal(g.run('lift.up && lift.i===0'),true);
  assert.equal(g.run("calls.join()"),'up0');
  g.event('up',g.x,g.y);
  assert.equal(g.run('!lift'),true);
});

for (const zoomed of [1,2,3]) test(`con zoom ${zoomed}, el vecino alzado se pinta a la escala del mapa aunque haya textos y avisos`,()=>{
  const g=lifting();
  g.event('down',g.x,g.y);g.frame(1200);
  g.people[1].encounter=chatting([],1,6);
  g.run(`refresh(true);
    zoom=${zoomed};
    var scale=0, painted=[];
    canvas.getContext('2d').setTransform=a=>{scale=a};
    var plain=sprite;
    sprite=(p,...rest)=>{ if(p===state.people[0]) painted.push(scale); return plain(p,...rest); };
    var seen=drawSpeech;
    drawSpeech=s=>{ speeches.push({text:'¡Hola!',x:100,top:100,bottom:130}); return seen(s); };`);
  g.run('draw()');
  assert.equal(g.run('painted.join()'),String(zoomed));
});

test('los temas salen en orden y nadie repite la misma frase dos turnos seguidos',()=>{
  const g=game(); g.frame(700);
  const out=g.run(`const said=[];
    for (let age=10;age<40;age+=4) {
      state.people[0].encounter={with:[1],speaker:0,line:25,about:2,age,t:0};
      said.push(encounterText(0));
    }
    said.join('|')`).split('|');
  assert.ok(out.every((t,k)=>t && t!==out[k-1]));
  assert.ok(g.run('TOPICS.length')===10);
  for (let line=29;line<=35;line++)
    assert.ok(g.run(`state.people[0].encounter={with:[1],speaker:0,line:${line},about:1,age:${line*3},t:0}; encounterText(0)`));
});
test('aceptar ayudar en una pelea solo registra la mediación; luego no vuelve a pedirlo',()=>{
  const g=game();
  assert.equal(g.run("pendingPair({a:0,b:1,fight:1,mediate:0,confess:-1})?.kind"),'fight');
  assert.equal(g.run("pendingPair({a:0,b:1,fight:1,mediate:1,confess:-1})"),null);
});

test('el reloj es el de Perú y se duerme de 23:00 a 04:00',()=>{
  const g=game();
  assert.equal(g.run('peruMinutes(Date.UTC(2027,0,2,16,35))'),11*60+35);
  assert.equal(g.run('peruMinutes(Date.UTC(2027,0,2,3,0))'),22*60);
  for (const [clock,asleep] of [[239,true],[240,false],[1379,false],[1380,true]])
    assert.equal(g.run(`state.clock=${clock};night()`),asleep);
  g.data.clock=695; g.run('refresh()');
  assert.match(g.elements.hud.text,/11:35$/);
});
