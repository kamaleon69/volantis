const test = require('node:test');
const assert = require('node:assert/strict');
const { validar, probar } = require('../src/nucleo/enchufe');

const bueno = { servidor: 'https://Shelly-49-eu.shelly.cloud/', clave: 'A'.repeat(60), id: 'A1B2C3D4E5F6' };

test('los datos del enchufe', () => {
  assert.deepEqual(validar(bueno), { servidor: 'shelly-49-eu.shelly.cloud', clave: bueno.clave, id: 'a1b2c3d4e5f6' });
  for (const malo of [{ servidor: 'otro.com' }, { servidor: 'shelly.cloud.evil.com' }, { servidor: 'x.shelly.cloud@evil.com' }, { clave: 'corta' }, { clave: `${'A'.repeat(30)}\nx` }, { id: '../x' }]) assert.throws(() => validar({ ...bueno, ...malo }));
});

test('probar no cambia nada y explica los fallos', async () => {
  const datos = validar(bueno); const vistas = [];
  const responde = (status, cuerpo) => async (url, o) => { vistas.push([url, o.body]); return { status, ok: status === 200, json: async () => cuerpo }; };
  await probar(datos, responde(200, [{ id: datos.id, online: 1 }]));
  assert.ok(vistas[0][0].startsWith('https://shelly-49-eu.shelly.cloud/v2/devices/api/get?auth_key='));
  await assert.rejects(probar(datos, responde(401)), /clave/);
  await assert.rejects(probar(datos, responde(200, [])), /ningún enchufe/);
  await assert.rejects(probar(datos, responde(200, [{ online: 0 }])), /sin conexión/);
});
