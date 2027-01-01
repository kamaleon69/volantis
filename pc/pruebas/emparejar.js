// node pruebas/emparejar.js PIN  — escribe un código como lo hace la ventana, contra el Sunshine de pruebas.
const { Volantis } = require('../src/nucleo/volantis');
const acceso = JSON.parse(require('node:fs').readFileSync(process.env.VOLANTIS_ACCESO || 'acceso.json', 'utf8'));
const h = new Volantis({ almacen: { leer: (k) => (k === 'acceso' ? acceso : undefined), guardar() {} }, windows: { enWindows: false } });
(async () => { console.log('emparejado:', await h.emparejar(process.argv[2])); await new Promise((r) => setTimeout(r, 1500)); console.log(await h.sunshine.consolas(), await h.sunshine.servidor()); })().catch((e) => { console.error(e.message); process.exit(1); });
