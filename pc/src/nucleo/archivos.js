// Archivos colgados en este PC para bajarlos desde tus otros aparatos. Caducan a las 48 horas.
// El aparato se identifica con su certificado, firma cada petición y la primera vez hay que
// permitirlo aquí. Nada sale de la red de casa.
const crypto = require('node:crypto');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const { pipeline } = require('node:stream/promises');

const PUERTO = 48020;
const CADUCIDAD = 48 * 60 * 60 * 1000;
const NONCE_DURA = 10 * 60 * 1000;

const huellaDe = (pem) => crypto.createHash('sha256').update(new crypto.X509Certificate(pem).raw).digest('hex');

// Solo la red de casa: direcciones privadas y este mismo PC.
function esDeCasa(ip) {
  const v4 = String(ip || '').replace(/^::ffff:/, '');
  return v4 === '::1' || /^(127\.|10\.|192\.168\.|169\.254\.|172\.(1[6-9]|2\d|3[01])\.|192\.0\.2\.)/.test(v4);
}

// El nombre viaja a otra máquina: sin rutas, controles ni caracteres que su disco no admita.
const limpiar = (nombre) => path.basename(String(nombre)).replace(/[\x00-\x1f\x7f<>:"/\\|?*]/g, '_').replace(/^\.+/, '_').slice(-120) || 'archivo';

class Archivos {
  constructor({ almacen, carpeta, ahora = Date.now, alPedirPermiso = () => {}, mientrasEnvia = () => () => {} }) {
    this.almacen = almacen; this.carpeta = carpeta; this.ahora = ahora; this.alPedirPermiso = alPedirPermiso; this.mientrasEnvia = mientrasEnvia;
    this.nonces = new Map(); this.pendientes = new Map(); this.servidor = null;
  }

  #lista() { return this.almacen.leer('archivos') || []; }
  #permitidos() { return this.almacen.leer('aparatosArchivos') || {}; }
  #ruta(a) { return path.join(this.carpeta, a.id); }

  // Borra lo caducado y lo que ya no esté en el disco, y devuelve lo que queda.
  lista() {
    const todos = this.#lista();
    const vivos = todos.filter((a) => a.caduca > this.ahora() && fs.existsSync(this.#ruta(a)));
    if (vivos.length !== todos.length) {
      for (const a of todos) if (!vivos.includes(a)) fs.rmSync(this.#ruta(a), { force: true });
      this.almacen.guardar('archivos', vivos);
    }
    return vivos;
  }

  // Se guarda una copia: el original se puede mover o borrar sin que deje de estar colgado.
  async colgar(origen) {
    const info = await fs.promises.stat(origen);
    if (!info.isFile()) throw new Error('Solo se pueden colgar archivos, no carpetas');
    fs.mkdirSync(this.carpeta, { recursive: true });
    const id = crypto.randomBytes(8).toString('hex');
    const destino = path.join(this.carpeta, id);
    const huella = crypto.createHash('sha256');
    let tam = 0;
    try {
      await pipeline(fs.createReadStream(origen), async function* contar(trozos) { for await (const t of trozos) { huella.update(t); tam += t.length; yield t; } }, fs.createWriteStream(destino));
    } catch (e) {
      fs.rmSync(destino, { force: true });
      throw new Error(e.code === 'ENOSPC' ? 'No queda sitio en el disco' : 'No se pudo copiar el archivo');
    }
    const a = { id, nombre: limpiar(origen), tam, sha256: huella.digest('hex'), caduca: this.ahora() + CADUCIDAD };
    this.almacen.guardar('archivos', [...this.#lista(), a]);
    return a;
  }

  quitar(id) {
    const a = this.#lista().find((x) => x.id === id);
    if (!a) return;
    fs.rmSync(this.#ruta(a), { force: true });
    this.almacen.guardar('archivos', this.#lista().filter((x) => x.id !== id));
  }

  // Aparatos que han llamado y aún no tienen permiso.
  esperando() { return [...this.pendientes].map(([huella, p]) => ({ huella, nombre: p.nombre })); }
  permitidos() { return Object.entries(this.#permitidos()).map(([huella, p]) => ({ huella, nombre: p.nombre })); }
  permitir(huella, si) {
    const p = this.pendientes.get(huella);
    this.pendientes.delete(huella);
    if (p && si) this.almacen.guardar('aparatosArchivos', { ...this.#permitidos(), [huella]: { nombre: p.nombre } });
  }
  olvidar(huella) { const { [huella]: _fuera, ...resto } = this.#permitidos(); this.almacen.guardar('aparatosArchivos', resto); }

  // La huella del aparato si la firma es suya; si no, null.
  #quien(peticion) {
    const nonce = String(peticion.headers['x-volantis-nonce'] || '');
    if (!(this.nonces.get(nonce) > this.ahora())) return null;
    try {
      const pem = Buffer.from(String(peticion.headers['x-volantis-cert'] || ''), 'base64').toString('utf8');
      const firma = Buffer.from(String(peticion.headers['x-volantis-firma'] || ''), 'base64');
      const firmado = `${nonce} ${peticion.method} ${peticion.url}`;
      if (!crypto.verify('sha256', Buffer.from(firmado), new crypto.X509Certificate(pem).publicKey, firma)) return null;
      return huellaDe(pem);
    } catch { return null; }
  }

  async atender(peticion, respuesta) {
    const fin = (codigo, texto = '') => { respuesta.writeHead(codigo, { 'Content-Type': 'text/plain; charset=utf-8', 'Content-Length': Buffer.byteLength(texto) }); respuesta.end(texto); };
    if (!esDeCasa(peticion.socket.remoteAddress) || peticion.method !== 'GET') return fin(404);
    if (peticion.url === '/hola') {
      const ahora = this.ahora();
      for (const [n, hasta] of this.nonces) if (hasta <= ahora) this.nonces.delete(n);
      if (this.nonces.size >= 100) this.nonces.delete(this.nonces.keys().next().value);
      const nonce = crypto.randomBytes(16).toString('hex');
      this.nonces.set(nonce, ahora + NONCE_DURA);
      return fin(200, nonce);
    }
    const huella = this.#quien(peticion);
    if (!huella) return fin(401);
    // Sin enchufe puesto no se molesta pidiendo permiso.
    const enchufe = this.almacen.leer('enchufe');
    if (peticion.url === '/enchufe' && !enchufe) return fin(404);
    if (!this.#permitidos()[huella]) {
      if (!this.pendientes.has(huella) && this.pendientes.size < 4) {
        this.pendientes.set(huella, { nombre: limpiar(peticion.headers['x-volantis-nombre'] || 'Aparato').slice(0, 30) });
        this.alPedirPermiso();
      }
      return fin(403, 'pendiente');
    }
    if (peticion.url === '/enchufe') return fin(200, `${enchufe.servidor}\n${enchufe.clave}\n${enchufe.id}\n`);
    if (peticion.url === '/archivos') {
      return fin(200, this.lista().map((a) => `${a.id}\t${a.tam}\t${Math.round((a.caduca - this.ahora()) / 1000)}\t${a.sha256}\t${a.nombre}\n`).join(''));
    }
    const a = this.lista().find((x) => peticion.url === `/archivo/${x.id}`);
    if (!a) return fin(404);
    respuesta.writeHead(200, { 'Content-Type': 'application/octet-stream', 'Content-Length': a.tam });
    const soltar = this.mientrasEnvia(); // que el PC no se suspenda a medias
    try { await pipeline(fs.createReadStream(this.#ruta(a)), respuesta); } catch { respuesta.destroy(); } finally { soltar(); }
    return undefined;
  }

  escuchar(puerto = PUERTO) {
    return new Promise((listo, fallo) => {
      this.servidor = http.createServer((q, r) => { this.atender(q, r).catch(() => r.destroy()); });
      this.servidor.once('error', fallo);
      this.servidor.listen(puerto, '0.0.0.0', () => listo(this.servidor.address().port));
    });
  }

  cerrar() { this.servidor?.close(); this.servidor?.closeAllConnections(); this.servidor = null; }
}

module.exports = { Archivos, PUERTO, CADUCIDAD, esDeCasa, limpiar, huellaDe };
