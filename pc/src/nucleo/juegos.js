// Busca los juegos instalados leyendo los archivos de Steam, Epic y GOG de este PC.
const crypto = require('node:crypto');
const fs = require('node:fs/promises');
const path = require('node:path');

function leerVdf(texto) {
  const raiz = {}; const pila = [raiz]; let clave = null;
  for (const [, cadena, signo] of texto.replace(/\/\/[^\n"]*$/gm, '').matchAll(/"((?:\\.|[^"\\])*)"|([{}])/g)) {
    const arriba = pila[pila.length - 1];
    if (signo === '{') { if (clave === null) break; arriba[clave] = {}; pila.push(arriba[clave]); clave = null; }
    else if (signo === '}') { if (pila.length > 1) pila.pop(); clave = null; }
    else { const t = cadena.replace(/\\(.)/g, '$1'); if (clave === null) clave = t; else { arriba[clave] = t; clave = null; } }
  }
  return raiz;
}

const leer = (r) => fs.readFile(r, 'utf8').catch(() => '');
const listar = (r) => fs.readdir(r).catch(() => []);
const existe = (r) => fs.access(r).then(() => true, () => false);
// Herramientas de Steam que no son juegos.
const NO_ES_JUEGO = /^(steamworks|proton|steam linux runtime|steamvr|steam controller|.*redistributable)/i;

async function portadaSteam(steam, id) {
  const base = path.join(steam, 'appcache', 'librarycache');
  const sueltas = [path.join(base, id, 'library_600x900.jpg'), path.join(base, `${id}_library_600x900.jpg`)];
  for (const carpeta of await listar(path.join(base, id))) sueltas.push(path.join(base, id, carpeta, 'library_600x900.jpg'), path.join(base, id, carpeta, 'library_capsule.jpg'));
  for (const r of sueltas) if (await existe(r)) return r;
  return '';
}

async function deSteam(steam) {
  if (!steam) return [];
  const vdf = leerVdf(await leer(path.join(steam, 'steamapps', 'libraryfolders.vdf')));
  const carpetas = new Set([steam]);
  for (const v of Object.values(vdf.libraryfolders || {})) { const r = typeof v === 'string' ? v : v.path; if (r && path.isAbsolute(r)) carpetas.add(r); }
  const juegos = new Map();
  for (const carpeta of carpetas) {
    for (const archivo of await listar(path.join(carpeta, 'steamapps'))) {
      if (!/^appmanifest_\d+\.acf$/.test(archivo)) continue;
      const { AppState: a } = leerVdf(await leer(path.join(carpeta, 'steamapps', archivo)));
      // El 4 de StateFlags significa «instalado del todo».
      if (!a || !/^\d+$/.test(a.appid || '') || !a.name || !(Number(a.StateFlags) & 4) || NO_ES_JUEGO.test(a.name)) continue;
      juegos.set(a.appid, { clave: `steam-${a.appid}`, nombre: a.name, tienda: 'Steam', orden: `steam://rungameid/${a.appid}`, portada: await portadaSteam(steam, a.appid) });
    }
  }
  return [...juegos.values()];
}

async function deEpic(manifiestos) {
  const juegos = [];
  for (const archivo of await listar(manifiestos)) {
    if (!archivo.endsWith('.item')) continue;
    let m; try { m = JSON.parse(await leer(path.join(manifiestos, archivo))); } catch { continue; }
    if (!m.bIsApplication || m.bIsIncompleteInstall || !m.DisplayName || !m.AppName || (m.MainGameAppName && m.MainGameAppName !== m.AppName)) continue;
    const id = [m.CatalogNamespace, m.CatalogItemId, m.AppName].every(Boolean) ? [m.CatalogNamespace, m.CatalogItemId, m.AppName].map(encodeURIComponent).join('%3A') : encodeURIComponent(m.AppName);
    juegos.push({ clave: `epic-${m.AppName}`, nombre: m.DisplayName, tienda: 'Epic', orden: `com.epicgames.launcher://apps/${id}?action=launch&silent=true`, portada: '' });
  }
  return juegos;
}

// GOG guarda sus juegos en el registro; aquí llega ya leído.
function deGog(entradas) {
  return entradas.filter((e) => e.gameName && e.exe && !e.dependsOn && !/["\r\n]/.test(e.exe)).map((e) => ({
    clave: `gog-${e.gameID}`, nombre: e.gameName, tienda: 'GOG', orden: `"${e.exe}"${e.launchParam ? ` ${e.launchParam}` : ''}`, carpeta: e.workingDir || path.win32.dirname(e.exe), portada: '',
  }));
}

const esCyberpunk = (nombre) => /cyberpunk\s*2077/i.test(nombre);

async function buscar({ steam, epic, gog = [] }) {
  const todos = [...await deSteam(steam), ...await deEpic(epic), ...deGog(gog)];
  const vistos = new Set();
  return todos.filter((j) => { const k = j.nombre.toLowerCase(); if (vistos.has(k)) return false; vistos.add(k); return true; })
    .sort((a, b) => esCyberpunk(b.nombre) - esCyberpunk(a.nombre) || a.nombre.localeCompare(b.nombre, 'es'));
}

// Forma en que Sunshine guarda cada juego. Los que abre una tienda se separan: el proceso que arranca termina enseguida.
function paraSunshine(juego, portada = '') {
  return { name: juego.nombre, cmd: juego.orden, 'auto-detach': true, 'wait-all': true, 'exit-timeout': 5, ...(juego.carpeta ? { 'working-dir': juego.carpeta } : {}), ...(portada ? { 'image-path': portada } : {}) };
}

// Los dos accesos que abren todo el PC. Sunshine ya los trae con otro nombre; aquí se ponen en español.
const MODOS = {
  steam: { nombre: 'Modo Steam', antes: 'Steam Big Picture', app: { cmd: 'steam://open/bigpicture', 'prep-cmd': [{ do: '', undo: 'steam://close/bigpicture', elevated: false }], 'auto-detach': true, 'wait-all': true, 'image-path': 'steam.png' } },
  escritorio: { nombre: 'Escritorio del PC', antes: 'Desktop', app: { 'image-path': 'desktop.png' } },
};
const esModo = (nombre) => Object.values(MODOS).some((m) => m.nombre === nombre || m.antes === nombre);

// Un programa o acceso directo elegido a mano. Con archivo, el programa lo abre: así va la ISO de un emulador.
function deArchivo({ nombre, programa, archivo = '', argumentos = '', url = '' }) {
  const limpio = String(nombre || '').replace(/[\u0000-\u001f]/g, '').trim();
  if (!limpio) throw new Error('Ponle un nombre al juego');
  if (limpio.length > 60) throw new Error('El nombre es demasiado largo');
  if (esModo(limpio)) throw new Error('Ese nombre ya lo usa Volantis. Pon otro.');
  const clave = `mano-${crypto.createHash('sha256').update(limpio).digest('hex').slice(0, 16)}`;
  const comun = { clave, nombre: limpio, tienda: 'Añadido a mano', portada: '' };
  if (url) {
    if (!/^[a-z][a-z0-9+.-]*:\/\/\S+$/i.test(url) || /^(https?|file):/i.test(url)) throw new Error('Ese acceso directo no abre un juego');
    return { ...comun, orden: url };
  }
  if (!programa || [programa, archivo].some((r) => /["\r\n]/.test(r))) throw new Error('No se puede abrir ese archivo');
  return { ...comun, orden: [`"${programa}"`, argumentos.trim(), archivo && `"${archivo}"`].filter(Boolean).join(' '), carpeta: path.win32.dirname(programa) };
}
const urlDeAcceso = (texto) => (/^URL=(.+)$/im.exec(texto)?.[1] || '').trim();

module.exports = { MODOS, esModo, deArchivo, urlDeAcceso, buscar, deSteam, deEpic, deGog, leerVdf, paraSunshine, esCyberpunk };
