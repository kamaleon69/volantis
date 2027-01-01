const { contextBridge, ipcRenderer } = require('electron');

const ORDENES = ['estado', 'preparar', 'mando', 'emparejar', 'quitarConsola', 'buscarJuegos', 'ponerJuegos', 'quitarJuego', 'ponerModo', 'ponerTodos', 'ponerNombrePc', 'ponerApodo', 'elegirPrograma', 'elegirArchivo', 'ponerAMano', 'mirarFuera', 'ponerDireccion', 'permitirDespertar', 'arranque', 'abrirRouter', 'version', 'actualizar', 'colgarArchivos', 'quitarArchivo', 'permitirAparato', 'olvidarAparato', 'ponerEnchufe', 'quitarEnchufe'];
contextBridge.exposeInMainWorld('volantis', {
  ...Object.fromEntries(ORDENES.map((n) => [n, async (...datos) => { const r = await ipcRenderer.invoke(n, ...datos); if (r.error) throw new Error(r.error); return r.valor; }])),
  alHaberVersion: (hacer) => ipcRenderer.on('version', (_e, d) => hacer(d)),
  alProgresar: (hacer) => ipcRenderer.on('progreso', (_e, d) => hacer(d)),
});
