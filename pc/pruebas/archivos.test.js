const test = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const { execFileSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { Archivos, CADUCIDAD, esDeCasa, limpiar } = require('../src/nucleo/archivos');

const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'vol-arch-'));
const aparato = (n) => {
  execFileSync('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '1', '-subj', '/CN=Vita', '-keyout', path.join(dir, `${n}.key`), '-out', path.join(dir, `${n}.pem`)], { stdio: 'ignore' });
  return { pem: fs.readFileSync(path.join(dir, `${n}.pem`), 'utf8'), clave: fs.readFileSync(path.join(dir, `${n}.key`), 'utf8') };
};

test('colgar, permitir, bajar y caducar', async () => {
  const datos = {}; let hora = 1e12; let avisos = 0;
  const a = new Archivos({ almacen: { leer: (k) => datos[k], guardar: (k, v) => { datos[k] = v; } }, carpeta: path.join(dir, 'colgados'), ahora: () => hora, alPedirPermiso: () => { avisos++; } });
  const origen = path.join(dir, 'juego.vpk'); const contenido = crypto.randomBytes(300000); fs.writeFileSync(origen, contenido);
  const colgado = await a.colgar(origen);
  assert.equal(colgado.tam, contenido.length);
  fs.rmSync(origen); // queda la copia
  const puerto = await a.escuchar(0);
  const vita = aparato('vita');
  const pedir = async (ruta, { quien = vita, firma, sinFirma } = {}) => {
    const base = `http://127.0.0.1:${puerto}`;
    const nonce = await (await fetch(`${base}/hola`)).text();
    const cabeceras = sinFirma ? {} : { 'x-volantis-nonce': nonce, 'x-volantis-nombre': 'PS Vita', 'x-volantis-cert': Buffer.from(quien.pem).toString('base64'), 'x-volantis-firma': crypto.sign('sha256', Buffer.from(firma || `${nonce} GET ${ruta}`), quien.clave).toString('base64') };
    const r = await fetch(base + ruta, { headers: cabeceras });
    return { codigo: r.status, cuerpo: Buffer.from(await r.arrayBuffer()) };
  };
  try {
    assert.equal((await pedir('/archivos', { sinFirma: true })).codigo, 401);
    assert.equal((await pedir('/archivos', { firma: 'otra cosa' })).codigo, 401);
    assert.equal((await pedir('/archivos')).codigo, 403);
    assert.equal((await pedir('/archivos')).codigo, 403);
    assert.equal(avisos, 1);
    const [p] = a.esperando(); assert.equal(p.nombre, 'PS Vita');
    a.permitir(p.huella, true);
    const lista = (await pedir('/archivos')).cuerpo.toString().trim().split('\t');
    assert.deepEqual([lista[0], lista[1], lista[4]], [colgado.id, '300000', 'juego.vpk']);
    assert.ok((await pedir(`/archivo/${colgado.id}`)).cuerpo.equals(contenido));
    assert.equal((await pedir('/archivo/volantis.json')).codigo, 404);
    assert.equal((await pedir('/archivos', { quien: aparato('otro') })).codigo, 403);
    hora += CADUCIDAD + 1;
    assert.equal((await pedir('/archivos')).cuerpo.length, 0);
    assert.deepEqual(fs.readdirSync(path.join(dir, 'colgados')), []);
  } finally { a.cerrar(); }
});

test('solo la red de casa y nombres sin rutas', () => {
  assert.ok(esDeCasa('::ffff:192.168.1.5') && esDeCasa('10.0.0.2') && esDeCasa('172.20.1.1'));
  assert.ok(!esDeCasa('8.8.8.8') && !esDeCasa('172.32.0.1') && !esDeCasa('::ffff:81.1.1.1'));
  assert.equal(limpiar('/a/b/..oculto:?.vpk'), '_oculto__.vpk');
});
