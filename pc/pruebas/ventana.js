// Recorre la ventana con el Sunshine de esta máquina y guarda capturas.
const { _electron } = require('playwright-core');
const fs = require('node:fs'); const http = require('node:http'); const crypto = require('node:crypto');
(async () => {
  const exe = Buffer.alloc(3e6, 7); fs.writeFileSync('/tmp/Otro juego.exe', 'x');
  const s = http.createServer((q, r) => { if (q.url.endsWith('volantis.txt')) r.end(`version=9.0.0\npc.file=H.exe\npc.size=${exe.length}\npc.sha256=${crypto.createHash('sha256').update(exe).digest('hex')}\nnotes.es=Modo Steam y mejoras.\n`); else r.end(exe); });
  await new Promise((r) => s.listen(0, r));
  const app = await _electron.launch({ args: ['--no-sandbox', '.'], env: { ...process.env, VOLANTIS_PRUEBA: '/tmp/vp', VOLANTIS_ORIGEN: `http://127.0.0.1:${s.address().port}`, VOLANTIS_ELEGIR: '/tmp/Otro juego.exe', VOLANTIS_TIENDAS: JSON.stringify({ steam: '/tmp/tiendas/Steam', epic: '/nada' }) } });
  const v = await app.firstWindow(); const errores = []; v.on('console', (m) => { if (m.type() === 'error') errores.push(m.text()); }); v.on('pageerror', (e) => errores.push(String(e)));
  await v.waitForSelector('nav [aria-current]');
  for (const paso of ['preparar', 'vita', 'juegos', 'fuera']) { await v.click(`[data-paso=${paso}]`); await v.waitForTimeout(900); await v.screenshot({ path: `/tmp/pc-${paso}.png` }); }
  await v.click('[data-paso=juegos]'); await v.click('text=Añadir otro juego'); await v.waitForSelector('#nombre-nuevo'); await v.screenshot({ path: '/tmp/pc-nuevo.png' });
  await v.click('text=Es un emulador'); await v.waitForTimeout(500); await v.fill('#nombre-nuevo', 'Mi ISO'); await v.click('text="Añadir"'); await v.waitForTimeout(2500); await v.screenshot({ path: '/tmp/pc-juegos2.png' });
  console.log('en la lista:', (await v.evaluate(() => window.volantis.estado())).juegos);
  await v.uncheck('label:has-text("Mi ISO") input'); await v.uncheck('label:has-text("Escritorio del PC") input'); await v.click('text=Guardar'); await v.waitForTimeout(2500);
  console.log('tras quitar:', (await v.evaluate(() => window.volantis.estado())).juegos);
  await v.check('label:has-text("Escritorio del PC") input'); await v.click('text=Guardar'); await v.waitForTimeout(2500);
  console.log('al volver:', (await v.evaluate(() => window.volantis.estado())).juegos);
  await v.waitForSelector('#novedad:not([hidden])'); await v.click('#novedad button'); await v.waitForTimeout(1500); await v.screenshot({ path: '/tmp/pc-version.png' });
  console.log('novedad:', await v.textContent('#novedad'), '| errores:', errores); await app.close(); s.close();
})().catch((e) => { console.error(e); process.exit(1); });
