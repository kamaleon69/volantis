// Prueba contra un Sunshine de verdad recién instalado en esta máquina (no forma parte de «npm test»).
const assert = require('node:assert/strict');
const { Volantis, AJUSTES } = require('../src/nucleo/volantis');
const datos = {}; const almacen = { leer: (k) => datos[k], guardar: (k, v) => { datos[k] = v; } };
const h = new Volantis({ almacen, windows: { enWindows: false }, portada: async () => Buffer.from('89504e470d0a1a0a', 'hex') });
(async () => {
  assert.equal(await h.sunshine.situacion(), 'sin-estrenar');
  await h.preparar((t) => console.log(' ', t));
  assert.equal(await h.sunshine.situacion(), 'listo');
  const { ajustes, version } = await h.sunshine.ajustes(); console.log(version, ajustes);
  for (const [k, v] of Object.entries(AJUSTES)) assert.equal(ajustes[k], v);
  assert.equal(await h.sunshine.guardarAjustes(AJUSTES), false);
  await h.ponerJuegos([{ clave: 'x', nombre: 'Cyberpunk 2077', orden: 'sleep 600', portada: '/x' }]);
  await h.ponerJuegos([{ clave: 'x', nombre: 'Cyberpunk 2077', orden: 'sleep 500', portada: '' }]);
  const j = (await h.sunshine.juegos()).filter((x) => x.name === 'Cyberpunk 2077'); console.log(j); assert.equal(j.length, 1); assert.equal(j[0].cmd, 'sleep 500'); assert.ok(j[0]['image-path']);
  await h.ponerJuegos([{ clave: 'y', nombre: 'Sobra', orden: 'true', portada: '' }]); await h.sunshine.quitarJuego('Sobra'); assert.ok(!(await h.sunshine.juegos()).some((x) => x.name === 'Sobra'));
  assert.equal(await h.emparejar('1234'), false);
  const e = await h.estado(); console.log(e); assert.equal(e.ocupado, false);
  console.log(await h.publicar({ direccion: '83.45.12.7' }), await h.sunshine.servidor()); assert.equal((await h.sunshine.servidor()).direccionFuera, '83.45.12.7');
  assert.equal(await h.publicar({ direccion: '83.45.12.7' }), false);
  const mal = new Volantis({ almacen: { leer: () => ({ usuario: 'a', clave: 'b' }) }, windows: {} }); assert.equal(await mal.sunshine.situacion(), 'acceso');
  require('node:fs').writeFileSync((process.env.VOLANTIS_ACCESO || 'acceso.json'), JSON.stringify(datos.acceso)); console.log('BIEN');
})().catch((e) => { console.error(e); process.exit(1); });
