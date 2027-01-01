// node --test web/tests/selection.cjs. No network, graphics packs or browser storage.
const test = require('node:test');
const assert = require('node:assert/strict');
const vm = require('node:vm');
const fs = require('node:fs');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '..', 'app.js'), 'utf8').split('\nboot().catch')[0];

function game() {
  let now = 0, writes = 0, reads = 0;
  const people = [5, 9].map((x, i) => ({
    x, y: 6, group: 0, home: -1, look: i, inside: -1, away: 0, name: 'Vecino ' + i
  }));
  const data = { w: 40, h: 30, tiles: '0'.repeat(1200), people, objects: [],
    level: 1, xp: 0, hour: 10, pairs: [], recipes: [], news: [] };
  const context = new Proxy({}, {get: (o, k) => o[k] || (()=>{})});
  const elements = {};
  function element() {
    return { children: [], dataset: {}, getContext: () => context,
      getBoundingClientRect: () => ({left: 10, top: 20, width: 480, height: 320}),
      setPointerCapture() {}, setAttribute(k,v){this[k]=v;}, add() {}, append(...nodes) { this.children.push(...nodes); },
      get textContent(){return this.text;}, set textContent(v) { this.text = v; this.children.length = 0; } };
  }
  const env = vm.createContext({
    document: {getElementById: id => elements[id] ||= element(), createElement: element},
    performance: {now: () => now}, Option: class {}, apiMock: {
      isla_state: () => { reads++; return JSON.stringify(data); },
      isla_save: () => 'save-data'
    },
    localStorage: {setItem: () => { writes++; }}
  });
  const run = code => vm.runInContext(code, env, {timeout: 2500});
  run(source + '\napi=apiMock; read = value => value; cam={x:0,y:0}; zoom=1; art.person0={}; art.person1={}; refresh();');
  people[0].x++; people[1].x--;
  run('refresh(true);');
  const event = (name, x, y, id = 1) => elements.c['onpointer'+name]({clientX:10+x/2,clientY:20+y/2,pointerId:id});
  const tapAt = (x,y) => {event('down',x,y); event('up',x,y);};
  return { run, people, event, tapAt, elements, frame(t) {now=t;run('draw()');},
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
    g.frame(700); assert.deepEqual(g.positions(),[192,256]);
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
  assert.deepEqual(names(),['Comer','Viajar']);
  g.elements.choices.children[0].onclick();
  assert.equal(names()[1],'Arroz');assert.deepEqual(g.counts(),[0,2]);
  g.elements.cardClose.onclick();assert.equal(g.elements.card.hidden,true);
});
