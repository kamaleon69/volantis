const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs'); const os = require('node:os'); const path = require('node:path'); const http = require('node:http'); const crypto = require('node:crypto');
const red = require('../src/nucleo/red'); const juegos = require('../src/nucleo/juegos'); const windows = require('../src/nucleo/windows');

test('clase de salida a Internet', () => {
  for (const [ip, c] of [['83.45.12.7', 'directa'], ['100.64.0.1', 'compartida'], ['100.127.255.255', 'compartida'], ['100.128.0.1', 'directa'], ['192.168.1.1', 'doble-router'], ['172.31.0.1', 'doble-router'], ['172.32.0.1', 'directa'], ['', 'desconocida'], ['0.0.0.0', 'doble-router']]) assert.equal(red.claseDeSalida(ip), c, ip);
});
test('dirección escrita a mano', () => {
  for (const t of ['83.45.12.7', 'casa.duckdns.org']) assert.ok(red.direccionValida(t), t);
  for (const t of ['192.168.1.5', 'hola', '-a.com', 'a..com', '300.1.1.1', 'http://a.com', 'a.com/x']) assert.ok(!red.direccionValida(t), t);
});
test('elige la red física antes que las virtuales', () => {
  const l = red.interfaces({ 'vEthernet (WSL)': [{ family: 'IPv4', address: '172.20.0.1', mac: 'a' }], 'Wi-Fi': [{ family: 'IPv4', address: '192.168.1.9', mac: 'b' }], Ethernet: [{ family: 'IPv4', address: '192.168.1.8', mac: 'c' }, { family: 'IPv6', address: '::1' }], lo: [{ family: 'IPv4', address: '127.0.0.1', internal: true }] });
  assert.deepEqual(l.map((i) => i.nombre), ['Ethernet', 'Wi-Fi', 'vEthernet (WSL)']);
});
const temporal = () => fs.mkdtempSync(path.join(os.tmpdir(), 'volantis-'));
const poner = (r, t) => { fs.mkdirSync(path.dirname(r), { recursive: true }); fs.writeFileSync(r, t); };
test('juegos de Steam, Epic y GOG', async () => {
  const d = temporal(); const s = path.join(d, 'Steam'); const b = path.join(d, 'Disco "D"');
  poner(path.join(s, 'steamapps', 'libraryfolders.vdf'), `"libraryfolders"\n{\n "0" { "path" "${s}" }\n "1"\n {\n  "path" "${b.replace(/(["\\])/g, '\\$1')}"\n  "apps" { "1091500" "1" }\n }\n}`);
  const acf = (id, n, e = 4) => `"AppState"\n{\n"appid" "${id}"\n"name" "${n}"\n"StateFlags" "${e}"\n}`;
  poner(path.join(b, 'steamapps', 'appmanifest_1091500.acf'), acf(1091500, 'Cyberpunk 2077'));
  poner(path.join(s, 'steamapps', 'appmanifest_228980.acf'), acf(228980, 'Steamworks Common Redistributables'));
  poner(path.join(s, 'steamapps', 'appmanifest_10.acf'), acf(10, 'A medias', 1026));
  poner(path.join(s, 'steamapps', 'appmanifest_20.acf'), acf(20, 'Ábaco'));
  poner(path.join(s, 'appcache', 'librarycache', '1091500', 'abc', 'library_600x900.jpg'), 'x');
  poner(path.join(d, 'epic', 'a.item'), JSON.stringify({ bIsApplication: true, DisplayName: 'Control', AppName: 'Calluna', CatalogNamespace: 'n', CatalogItemId: 'i' }));
  poner(path.join(d, 'epic', 'b.item'), '{roto');
  const l = await juegos.buscar({ steam: s, epic: path.join(d, 'epic'), gog: [{ gameID: '1', gameName: 'Cyberpunk 2077', exe: 'C:\\x\\c.exe' }, { gameID: '2', gameName: 'Gwent', exe: 'C:\\g\\g.exe' }, { gameID: '3', gameName: 'DLC', exe: 'C:\\d.exe', dependsOn: '1' }] });
  assert.deepEqual(l.map((j) => `${j.tienda}:${j.nombre}`), ['Steam:Cyberpunk 2077', 'Steam:Ábaco', 'Epic:Control', 'GOG:Gwent']);
  assert.match(l[0].portada, /library_600x900/);
  assert.equal(juegos.paraSunshine(l[0]).cmd, 'steam://rungameid/1091500');
  assert.equal(juegos.paraSunshine(l[3])['working-dir'], 'C:\\g');
  assert.deepEqual(await juegos.buscar({ steam: '/no/existe', epic: '/no/existe' }), []);
});
test('todos los juegos: pone los nuevos y retira solo los suyos', async () => {
  const { Volantis } = require('../src/nucleo/volantis');
  const datos = {}; const v = new Volantis({ almacen: { leer: (k) => datos[k], guardar: (k, x) => { datos[k] = x; } }, windows: {} });
  let apps = [{ name: 'Escritorio del PC' }, { name: 'Mi ISO' }]; let ocupado = false;
  v.sunshine = { situacion: async () => 'listo', servidor: async () => ({ ocupado }), juegos: async () => apps, ponerJuego: async (j) => { apps = [...apps.filter((a) => a.name !== j.name), j]; }, quitarJuego: async (n) => { apps = apps.filter((a) => a.name !== n); } };
  const gog = (...n) => ({ steam: '', epic: '/no/existe', gog: n.map((x) => ({ gameID: x, gameName: x, exe: `C:\\${x}.exe` })) });
  const nombres = () => apps.map((a) => a.name).sort();
  assert.deepEqual(await v.repasarJuegos(gog('A')), { puestos: 0, quitados: 0 }); // apagado no hace nada
  assert.deepEqual(await v.ponerTodos(true, gog('A')), { puestos: 1, quitados: 0 });
  ocupado = true; await v.repasarJuegos(gog('A', 'B')); assert.ok(!nombres().includes('B')); ocupado = false;
  await v.repasarJuegos(gog('A', 'B')); assert.deepEqual(nombres(), ['A', 'B', 'Escritorio del PC', 'Mi ISO']);
  assert.deepEqual(await v.repasarJuegos(gog('A', 'B')), { puestos: 0, quitados: 0 });
  await v.repasarJuegos(gog('B')); assert.deepEqual(nombres(), ['B', 'Escritorio del PC', 'Mi ISO']);
  await v.ponerTodos(false); await v.repasarJuegos(gog('C')); assert.deepEqual(nombres(), ['B', 'Escritorio del PC', 'Mi ISO']);
});
test('apodos del PC y de cada aparato', async () => {
  const { Volantis } = require('../src/nucleo/volantis');
  const datos = {}; const v = new Volantis({ almacen: { leer: (k) => datos[k], guardar: (k, x) => { datos[k] = x; } }, windows: {} });
  let puesto = null; v.sunshine = { guardarAjustes: async (a) => { puesto = a; return true; }, reiniciar: async () => true };
  await v.ponerNombrePc('  PC de <camaleón> '); assert.deepEqual(puesto, { sunshine_name: 'PC de camaleón' });
  v.ponerApodo('abc', 'Mi Vita'); assert.deepEqual(datos.apodos, { abc: 'Mi Vita' });
  assert.throws(() => v.ponerApodo('abc', '   ')); await assert.rejects(v.ponerNombrePc('x'.repeat(31)));
});
test('juegos añadidos a mano', () => {
  const d = (x) => juegos.paraSunshine(juegos.deArchivo({ nombre: 'Mi juego', ...x }));
  assert.equal(d({ programa: 'D:\\J\\a b.exe' }).cmd, '"D:\\J\\a b.exe"'); assert.equal(d({ programa: 'D:\\J\\a.exe' })['working-dir'], 'D:\\J');
  assert.equal(d({ programa: 'C:\\e.exe', argumentos: '-f', archivo: 'D:\\x y.iso' }).cmd, '"C:\\e.exe" -f "D:\\x y.iso"');
  assert.equal(d({ url: juegos.urlDeAcceso('[InternetShortcut]\r\nURL=uplay://launch/1/0\r\n') }).cmd, 'uplay://launch/1/0');
  for (const x of [{ url: 'https://a.com' }, { url: 'file:///c:/a' }, { url: 'vacio' }, { programa: '' }, { programa: 'a"b.exe' }, { nombre: ' ', programa: 'a.exe' }, { nombre: 'Modo Steam', programa: 'a.exe' }]) assert.throws(() => d(x), undefined, JSON.stringify(x));
});
test('router UPnP: dirección y puertos', async () => {
  const s = http.createServer((q, r) => {
    let c = ''; q.on('data', (t) => { c += t; }); q.on('end', () => {
      if (c.includes('GetExternalIPAddress')) return r.end('<s:Body><u:R xmlns:u="x"><NewExternalIPAddress>83.45.12.7</NewExternalIPAddress></u:R></s:Body>');
      const puerto = /<NewExternalPort>(\d+)/.exec(c)[1];
      if (puerto === '48000') { r.statusCode = 500; return r.end('<errorCode>714</errorCode>'); }
      return r.end(`<NewInternalClient>${puerto === '48010' ? '192.168.1.99' : '192.168.1.8'}</NewInternalClient><NewEnabled>1</NewEnabled>`);
    });
  });
  await new Promise((r) => s.listen(0, '127.0.0.1', r)); const base = `http://127.0.0.1:${s.address().port}/d.xml`;
  const servicio = red.servicioDeSalida('<service><serviceType>urn:x:service:Layer3Forwarding:1</serviceType><controlURL>/no</controlURL></service><service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>/ctl</controlURL></service>', base);
  const router = new red.Router(servicio, '127.0.0.1');
  assert.equal(await router.direccionFuera(), '83.45.12.7');
  assert.deepEqual(await router.puertosQueFaltan('192.168.1.8'), ['TCP 48010', 'UDP 48000']);
  s.close();
});
test('versiones nuevas', async () => {
  const a = require('../src/nucleo/actualizar');
  for (const [x, y, r] of [['1.10.0', '1.9.9', true], ['2.0.0', '1.9.9', true], ['1.1.0', '1.1.0', false], ['1.0.9', '1.1.0', false], ['1.2', '1.1.0', false]]) assert.equal(a.esNueva(x, y), r, x);
  const datos = Buffer.from('instalador'); const sha = crypto.createHash('sha256').update(datos).digest('hex');
  const ficha = `version=1.2.0\r\npc.file=Volantis-PC-1.2.0.exe\npc.size=${datos.length}\npc.sha256=${sha}\nnotes.es=Modo a=b\n`;
  assert.equal(a.leerVersion(ficha).notas, 'Modo a=b');
  for (const [x, y] of [['Volantis-PC', '../x'], ['.exe', '.bat'], [sha, 'zz'], ['size=1', 'size=-1']]) assert.equal(a.leerVersion(ficha.replace(x, y)), null, y);
  let servido = datos;
  const s = http.createServer((q, r) => { if (q.url === '/volantis.txt') r.end(ficha); else if (q.url === '/Volantis-PC-1.2.0.exe') r.end(servido); else { r.statusCode = 404; r.end(); } });
  await new Promise((r) => s.listen(0, r)); const o = `http://127.0.0.1:${s.address().port}`; const d = path.join(temporal(), 'v');
  const v = await a.buscar('1.1.0', o); assert.equal(v.version, '1.2.0'); assert.equal(await a.buscar('1.2.0', o), null); assert.equal(await a.buscar('1.0.0', `${o}/no`), null);
  assert.ok(fs.existsSync(await a.bajar(v, d, () => {}, o)));
  servido = Buffer.from('otracosa..'); await assert.rejects(a.bajar(v, d, () => {}, o), /original/); assert.deepEqual(fs.readdirSync(d), []);
  s.close();
});
test('una descarga cambiada no se queda en el disco', async () => {
  const datos = Buffer.from('programa'); const s = http.createServer((q, r) => r.end(datos)); await new Promise((r) => s.listen(0, r));
  const url = `http://127.0.0.1:${s.address().port}/`; const d = path.join(temporal(), 'i.exe');
  await assert.rejects(windows.descargar(d, () => {}, { url, sha256: 'mal', tamano: 100 }), /original/); assert.ok(!fs.existsSync(d));
  await windows.descargar(d, () => {}, { url, sha256: crypto.createHash('sha256').update(datos).digest('hex'), tamano: 100 }); assert.ok(fs.existsSync(d));
  await assert.rejects(windows.descargar(d, () => {}, { url, sha256: 'x', tamano: 3 }), /esperada/);
  s.close();
});
