// Busca versiones nuevas donde se publica el código y las deja comprobadas para instalar.
const fs = require('node:fs'); const path = require('node:path');
const { descargar } = require('./windows');

const ORIGEN = 'https://github.com/kamaleon69/volantis/releases';
const MAXIMO = 300 * 1024 * 1024;

const numeros = (v) => (/^\d{1,4}\.\d{1,4}\.\d{1,4}$/.test(v) ? v.split('.').map(Number) : null);
function esNueva(candidata, actual) {
  const a = numeros(candidata); const b = numeros(actual);
  if (!a || !b) return false;
  const i = a.findIndex((n, k) => n !== b[k]);
  return i >= 0 && a[i] > b[i];
}

// Líneas «clave=valor», las mismas que lee la Vita. Devuelve null si falta algo o no cuadra.
function leerVersion(texto) {
  const v = Object.fromEntries(texto.split(/\r?\n/).filter((l) => l.includes('=')).map((l) => [l.slice(0, l.indexOf('=')), l.slice(l.indexOf('=') + 1).trim()]));
  const r = { version: v.version || '', archivo: v['pc.file'] || '', sha256: v['pc.sha256'] || '', tamano: Number(v['pc.size']), notas: v['notes.es'] || '' };
  return numeros(r.version) && /^[\w-][\w.-]*\.exe$/.test(r.archivo) && /^[0-9a-f]{64}$/.test(r.sha256) && Number.isInteger(r.tamano) && r.tamano > 0 && r.tamano <= MAXIMO ? r : null;
}

async function buscar(actual, origen = ORIGEN) {
  const r = await fetch(`${origen}/latest/download/volantis.txt`, { redirect: 'follow', signal: AbortSignal.timeout(15000) });
  if (!r.ok) return null;
  const v = leerVersion((await r.text()).slice(0, 65536));
  return v && esNueva(v.version, actual) ? v : null;
}

async function bajar(version, carpeta, avisar, origen = ORIGEN) {
  await fs.promises.rm(carpeta, { recursive: true, force: true });
  await fs.promises.mkdir(carpeta, { recursive: true });
  return descargar(path.join(carpeta, version.archivo), avisar, { url: `${origen}/download/v${version.version}/${version.archivo}`, sha256: version.sha256, tamano: version.tamano, nombre: 'la versión nueva' });
}

module.exports = { ORIGEN, esNueva, leerVersion, buscar, bajar };
