const { spawn } = require('node:child_process');
const { app, BrowserWindow, dialog, Menu, Tray, ipcMain, nativeImage, powerSaveBlocker, safeStorage, session, shell } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
const { Volantis } = require('./nucleo/volantis');
const actualizar = require('./nucleo/actualizar');
const windows = require('./nucleo/windows');
const { Archivos } = require('./nucleo/archivos');
const enchufe = require('./nucleo/enchufe');
const { urlDeAcceso } = require('./nucleo/juegos');

const PRUEBA = !app.isPackaged && process.env.VOLANTIS_PRUEBA;
if (PRUEBA) app.setPath('userData', PRUEBA);
const OCULTO = process.argv.includes('--oculto');
const recurso = (n) => path.join(__dirname, '..', 'recursos', n);

// Ajustes propios. La contraseña de Sunshine se guarda cifrada con la cuenta de Windows.
class Almacen {
  constructor(archivo) { this.archivo = archivo; try { this.datos = JSON.parse(fs.readFileSync(archivo, 'utf8')); } catch { this.datos = {}; } }
  leer(k) {
    const v = this.datos[k];
    if (!v || v.cifrado === undefined) return v;
    try { return JSON.parse(safeStorage.decryptString(Buffer.from(v.cifrado, 'base64'))); } catch { return null; }
  }
  guardar(k, v) {
    if (k === 'acceso' || (k === 'enchufe' && v)) {
      if (!safeStorage.isEncryptionAvailable() && !PRUEBA) throw new Error('Windows no deja guardar la contraseña de forma segura');
      if (!PRUEBA) v = { cifrado: safeStorage.encryptString(JSON.stringify(v)).toString('base64') };
    }
    this.datos[k] = v;
    fs.mkdirSync(path.dirname(this.archivo), { recursive: true });
    fs.writeFileSync(`${this.archivo}.nuevo`, JSON.stringify(this.datos, null, 2));
    fs.renameSync(`${this.archivo}.nuevo`, this.archivo);
  }
}

let ventana = null; let bandeja = null; let volantis = null; let saliendo = false;
let archivos = null; let archivosError = '';

// La Vita enseña portadas pequeñas: se reducen aquí para que carguen al instante.
async function portada(ruta) {
  const imagen = nativeImage.createFromPath(ruta);
  return imagen.isEmpty() ? null : imagen.resize({ width: 300, quality: 'best' }).toPNG();
}

function crearVentana() {
  ventana = new BrowserWindow({
    width: 1080, height: 740, minWidth: 900, minHeight: 640, show: false, title: 'Volantis', icon: recurso('icono.png'), backgroundColor: '#0e0406', autoHideMenuBar: true,
    webPreferences: { preload: path.join(__dirname, 'puente.js'), contextIsolation: true, sandbox: true, nodeIntegration: false, spellcheck: false },
  });
  ventana.webContents.setWindowOpenHandler(() => ({ action: 'deny' }));
  ventana.webContents.on('will-navigate', (e) => e.preventDefault());
  ventana.loadFile(path.join(__dirname, 'interfaz', 'index.html'));
  ventana.once('ready-to-show', () => { if (!OCULTO && !volantis.almacen.leer('reabrirOculto')) ventana.show(); volantis.almacen.guardar('reabrirOculto', false); });
  ventana.on('close', (e) => { if (!saliendo && bandeja) { e.preventDefault(); ventana.hide(); } });
}
const enseñar = () => { if (!ventana) crearVentana(); ventana.show(); ventana.focus(); };

let elegido = null;
async function elegir(titulo, filtros) {
  if (PRUEBA && process.env.VOLANTIS_ELEGIR) return process.env.VOLANTIS_ELEGIR;
  const r = await dialog.showOpenDialog(ventana, { title: titulo, filters: filtros, properties: ['openFile', 'dontAddToRecent'] });
  return r.canceled ? '' : r.filePaths[0];
}
function leerElegido(ruta) {
  const tipo = path.extname(ruta).toLowerCase();
  if (tipo === '.url') return { url: urlDeAcceso(fs.readFileSync(ruta, 'latin1')) || 'vacio' };
  if (tipo === '.lnk' && windows.enWindows) { const l = shell.readShortcutLink(ruta); return { programa: l.target, argumentos: l.args || '' }; }
  return { programa: ruta };
}

const tiendasDePrueba = () => (PRUEBA && process.env.VOLANTIS_TIENDAS ? JSON.parse(process.env.VOLANTIS_TIENDAS) : undefined);
const avisar = (texto, parte) => ventana?.webContents.send('progreso', { texto, parte });
const ordenes = {
  estado: async () => {
    const tramo = (s) => (s > 3600 ? Math.ceil(s / 3600) * 3600 : Math.ceil(s / 600) * 600); // cambia poco: repintar borraría lo escrito
    const colgados = archivos.lista().map(({ id, nombre, tam, caduca }) => ({ id, nombre, tam, quedan: tramo((caduca - Date.now()) / 1000) }));
    return { ...await volantis.estado(), archivos: colgados, esperando: archivos.esperando(), permitidos: archivos.permitidos(), archivosError, enchufe: volantis.almacen.leer('enchufe')?.id || '' };
  },
  colgarArchivos: async () => {
    let rutas = PRUEBA && process.env.VOLANTIS_ELEGIR ? [process.env.VOLANTIS_ELEGIR] : null;
    if (!rutas) { const r = await dialog.showOpenDialog(ventana, { title: 'Elige qué colgar', properties: ['openFile', 'multiSelections', 'dontAddToRecent'] }); rutas = r.canceled ? [] : r.filePaths; }
    for (const ruta of rutas) await archivos.colgar(ruta);
  },
  quitarArchivo: (id) => archivos.quitar(String(id)),
  // Solo se guarda si Shelly contesta por ese enchufe.
  ponerEnchufe: async (datos) => { const e = enchufe.validar(datos); await enchufe.probar(e); volantis.almacen.guardar('enchufe', e); },
  quitarEnchufe: () => volantis.almacen.guardar('enchufe', null),
  permitirAparato: (huella, si) => archivos.permitir(String(huella), si === true),
  olvidarAparato: (huella) => archivos.olvidar(String(huella)),
  preparar: () => volantis.preparar(avisar),
  mando: () => volantis.mandoVirtual(),
  emparejar: (pin, tipo) => volantis.emparejar(String(pin), tipo === 'movil' ? 'Móvil' : 'PS Vita'),
  quitarConsola: (id) => volantis.sunshine.quitarConsola(String(id)),
  ponerNombrePc: (t) => volantis.ponerNombrePc(String(t)),
  ponerApodo: (id, t) => volantis.ponerApodo(String(id), String(t)),
  ponerTodos: (valor) => volantis.ponerTodos(valor === true, tiendasDePrueba()),
  buscarJuegos: async () => {
    const { modos, lista } = await volantis.buscarJuegos(tiendasDePrueba());
    encontrados = new Map(lista.map((j) => [j.clave, j]));
    return { modos, lista: lista.map(({ clave, nombre, tienda, puesto, destacado }) => ({ clave, nombre, tienda, puesto, destacado })) };
  },
  ponerJuegos: (claves) => volantis.ponerJuegos(claves.map((c) => encontrados.get(c)).filter(Boolean)),
  ponerModo: (clave, puesto) => volantis.ponerModo(String(clave), puesto === true),
  // Las rutas se quedan aquí; la ventana solo recibe el nombre del archivo.
  elegirPrograma: async () => {
    const ruta = await elegir('Elige el juego, el programa o su acceso directo', [{ name: 'Juegos y programas', extensions: ['exe', 'lnk', 'url', 'bat', 'cmd'] }]);
    if (!ruta) return null;
    elegido = leerElegido(ruta);
    return { nombre: path.parse(ruta).name, archivo: path.basename(ruta), admiteArchivo: !elegido.url };
  },
  elegirArchivo: async () => {
    const ruta = await elegir('Elige el juego que abre el emulador', [{ name: 'Todos los archivos', extensions: ['*'] }]);
    if (!ruta || !elegido) return null;
    elegido.archivo = ruta;
    return { nombre: path.parse(ruta).name, archivo: path.basename(ruta) };
  },
  ponerAMano: async (nombre) => {
    if (!elegido) throw new Error('Elige primero el juego');
    await volantis.ponerAMano({ ...elegido, nombre: String(nombre) }); elegido = null;
  },
  quitarJuego: (nombre) => volantis.sunshine.quitarJuego(String(nombre)),
  mirarFuera: () => volantis.mirarFuera(),
  ponerDireccion: (t) => volantis.ponerDireccion(String(t)),
  permitirDespertar: () => volantis.permitirDespertar(),
  arranque: (valor) => { if (typeof valor === 'boolean' && windows.enWindows) app.setLoginItemSettings({ openAtLogin: valor, args: ['--oculto'] }); return app.getLoginItemSettings({ args: ['--oculto'] }).openAtLogin; },
  abrirRouter: () => { const ip = volantis.almacen.leer('fuera')?.enlace || ''; if (/^\d{1,3}(\.\d{1,3}){3}$/.test(ip)) return shell.openExternal(`http://${ip}/`); return undefined; },
};
let encontrados = new Map();

let nueva = null;
const ORIGEN = (PRUEBA && process.env.VOLANTIS_ORIGEN) || undefined;
async function buscarVersion() {
  try { nueva = await actualizar.buscar(app.getVersion(), ORIGEN); } catch { return; } // sin conexión se prueba luego
  if (!nueva) return;
  ventana?.webContents.send('version', { version: nueva.version, notas: nueva.notas });
  await actualizarSola();
}

// Se actualiza sin preguntar, pero nunca en mitad de una partida ni dos veces para la misma versión:
// si esa instalación falló, queda el botón.
let actualizando = false;
async function actualizarSola() {
  if (PRUEBA && !process.env.VOLANTIS_SOLA) return;
  if (actualizando || !nueva || volantis.almacen.leer('intentada') === nueva.version) return;
  try {
    if (await volantis.sunshine.situacion() === 'listo' && (await volantis.sunshine.servidor()).ocupado) { setTimeout(actualizarSola, 10 * 60 * 1000); return; }
    actualizando = true;
    volantis.almacen.guardar('intentada', nueva.version);
    await ordenes.actualizar();
  } catch { volantis.almacen.guardar('intentada', ''); setTimeout(actualizarSola, 60 * 60 * 1000); } finally { actualizando = false; }
}
Object.assign(ordenes, {
  version: () => ({ actual: app.getVersion(), nueva: nueva && { version: nueva.version, notas: nueva.notas } }),
  // El instalador cierra Volantis, lo cambia y lo vuelve a abrir. No toca Sunshine ni la Vita conectada.
  actualizar: async () => {
    if (!nueva) throw new Error('Ya tienes la última versión');
    const exe = await actualizar.bajar(nueva, path.join(app.getPath('temp'), 'volantis-version'), (p) => avisar(`Descargando Volantis ${nueva.version}...`, p), ORIGEN);
    if (PRUEBA) return exe;
    volantis.almacen.guardar('reabrirOculto', !ventana?.isVisible()); // como estaba antes de actualizar
    spawn(exe, ['--updated', '/S', '--force-run'], { detached: true, stdio: 'ignore' }).unref();
    saliendo = true; setTimeout(() => app.quit(), 500);
    return true;
  },
});

// Solo responde a la propia ventana y devuelve los errores como texto que se entiende.
for (const [nombre, hacer] of Object.entries(ordenes)) {
  ipcMain.handle(nombre, async (evento, ...datos) => {
    if (evento.senderFrame !== ventana?.webContents.mainFrame) return { error: 'No permitido' };
    try { return { valor: await hacer(...datos) }; } catch (e) { return { error: e.message, tipo: e.tipo }; }
  });
}

// La dirección de casa puede cambiar: se revisa de vez en cuando y se pone al día sola.
async function repasar() {
  try { if (volantis.almacen.leer('fuera') && await volantis.sunshine.situacion() === 'listo') await volantis.mirarFuera(); } catch { /* se vuelve a intentar luego */ }
}

// Con «Todos los juegos», lo recién instalado llega solo a la Vita.
async function repasarJuegos() { try { await volantis.repasarJuegos(tiendasDePrueba()); } catch { /* se vuelve a intentar luego */ } }

if (!app.requestSingleInstanceLock()) app.quit();
else {
  app.on('second-instance', enseñar);
  app.whenReady().then(() => {
    Menu.setApplicationMenu(null);
    session.defaultSession.setSpellCheckerEnabled(false); // si no, baja diccionarios
    volantis = new Volantis({ almacen: new Almacen(path.join(app.getPath('userData'), 'volantis.json')), windows, portada, opciones: { temporal: path.join(app.getPath('temp'), 'volantis') } });
    archivos = new Archivos({ almacen: volantis.almacen, carpeta: path.join(app.getPath('userData'), 'colgados'), alPedirPermiso: () => { if (ventana) enseñar(); },
      mientrasEnvia: () => { const id = powerSaveBlocker.start('prevent-app-suspension'); return () => powerSaveBlocker.stop(id); } });
    archivos.escuchar().catch(() => { archivosError = 'Otro programa ocupa el puerto de los archivos. Cierra Volantis y vuelve a abrirlo.'; });
    setInterval(() => archivos.lista(), 10 * 60 * 1000);
    crearVentana();
    if (windows.enWindows) {
      bandeja = new Tray(nativeImage.createFromPath(recurso('bandeja.png')));
      bandeja.setToolTip('Volantis'); bandeja.on('click', enseñar);
      bandeja.setContextMenu(Menu.buildFromTemplate([{ label: 'Abrir Volantis', click: enseñar }, { type: 'separator' }, { label: 'Salir', click: () => { saliendo = true; app.quit(); } }]));
    }
    setTimeout(buscarVersion, 3000); setInterval(buscarVersion, 6 * 60 * 60 * 1000);
    setTimeout(repasar, 60 * 1000); setInterval(repasar, 15 * 60 * 1000);
    setTimeout(repasarJuegos, 15 * 1000); setInterval(repasarJuegos, 5 * 60 * 1000);
  });
  app.on('before-quit', () => { saliendo = true; });
  app.on('window-all-closed', () => app.quit());
}
