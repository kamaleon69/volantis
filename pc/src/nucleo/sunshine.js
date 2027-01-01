// Cliente de la API local de Sunshine. Solo habla con este mismo PC.
const https = require('node:https');
const http = require('node:http');

const PUERTO_WEB = 47990;
const PUERTO_JUEGO = 47989;

class ErrorSunshine extends Error {
  constructor(tipo, mensaje) { super(mensaje); this.tipo = tipo; }
}

// El certificado de Sunshine es propio del PC y nadie lo avala: se acepta porque la dirección es siempre 127.0.0.1.
const agente = new https.Agent({ rejectUnauthorized: false, keepAlive: false });

function pedir({ seguro = true, puerto = PUERTO_WEB, metodo = 'GET', ruta, cuerpo, acceso, espera = 6000 }) {
  return new Promise((listo, fallo) => {
    const datos = cuerpo === undefined ? null : Buffer.from(JSON.stringify(cuerpo));
    const peticion = (seguro ? https : http).request({
      host: '127.0.0.1', port: puerto, method: metodo, path: ruta, agent: seguro ? agente : undefined,
      auth: acceso ? `${acceso.usuario}:${acceso.clave}` : undefined,
      headers: datos ? { 'Content-Type': 'application/json', 'Content-Length': datos.length } : {},
    }, (respuesta) => {
      const trozos = [];
      respuesta.on('data', (t) => trozos.push(t));
      respuesta.on('end', () => listo({ codigo: respuesta.statusCode, destino: respuesta.headers.location, texto: Buffer.concat(trozos).toString('utf8') }));
      respuesta.on('error', fallo);
    });
    peticion.setTimeout(espera, () => peticion.destroy(new ErrorSunshine('sin-respuesta', 'Sunshine no contesta')));
    peticion.on('error', (e) => fallo(e instanceof ErrorSunshine ? e : new ErrorSunshine('sin-respuesta', e.message)));
    peticion.end(datos);
  });
}

function etiqueta(xml, nombre) {
  const r = new RegExp(`<${nombre}>([^<]*)</${nombre}>`).exec(xml);
  return r ? r[1] : '';
}

class Sunshine {
  constructor({ acceso = null, puertoWeb = PUERTO_WEB, puertoJuego = PUERTO_JUEGO } = {}) {
    this.acceso = acceso; this.puertoWeb = puertoWeb; this.puertoJuego = puertoJuego;
  }

  async #api(metodo, ruta, cuerpo) {
    const r = await pedir({ metodo, ruta, cuerpo, puerto: this.puertoWeb, acceso: this.acceso });
    if (r.codigo === 401) throw new ErrorSunshine('acceso', 'La contraseña guardada no sirve');
    if (r.codigo >= 300 && r.codigo < 400) throw new ErrorSunshine('sin-estrenar', 'Sunshine aún no tiene contraseña');
    let json = {};
    try { json = JSON.parse(r.texto || '{}'); } catch { /* respuesta vacía */ }
    if (r.codigo >= 400) throw new ErrorSunshine('rechazado', json.error || `Sunshine respondió ${r.codigo}`);
    return json;
  }

  // 'apagado' | 'sin-estrenar' | 'acceso' | 'listo'
  async situacion() {
    try { await this.#api('GET', '/api/config'); return 'listo'; } catch (e) {
      if (e.tipo === 'sin-respuesta') return 'apagado';
      if (e.tipo === 'sin-estrenar' || e.tipo === 'acceso') return e.tipo;
      throw e;
    }
  }

  async estrenar(usuario, clave) {
    const r = await pedir({ metodo: 'POST', ruta: '/api/password', puerto: this.puertoWeb, cuerpo: { currentUsername: '', currentPassword: '', newUsername: usuario, newPassword: clave, confirmNewPassword: clave } });
    if (r.codigo !== 200) throw new ErrorSunshine('acceso', 'No se pudo crear la contraseña');
    this.acceso = { usuario, clave };
  }

  async ajustes() {
    const { status, platform, version, ...ajustes } = await this.#api('GET', '/api/config');
    return { ajustes, plataforma: platform, version };
  }

  // Sunshine reemplaza el archivo entero, así que se mezcla con lo que ya hubiera. Devuelve si cambió algo.
  async guardarAjustes(nuevos) {
    const { ajustes } = await this.ajustes();
    const mezcla = { ...ajustes };
    for (const [k, v] of Object.entries(nuevos)) { if (v === null || v === '') delete mezcla[k]; else mezcla[k] = String(v); }
    const iguales = Object.keys({ ...ajustes, ...mezcla }).every((k) => ajustes[k] === mezcla[k]);
    if (iguales) return false;
    await this.#api('POST', '/api/config', mezcla);
    return true;
  }

  async reiniciar() {
    try { await this.#api('POST', '/api/restart', {}); } catch (e) { if (e.tipo !== 'sin-respuesta') throw e; }
    for (let i = 0; i < 40; i++) {
      await new Promise((r) => setTimeout(r, 500));
      if (await this.situacion() === 'listo') return true;
    }
    return false;
  }

  juegos() { return this.#api('GET', '/api/apps').then((r) => r.apps || []); }

  async ponerJuego(juego) {
    const lista = await this.juegos();
    const indice = lista.findIndex((j) => j.name === juego.name);
    await this.#api('POST', '/api/apps', { ...(indice >= 0 ? lista[indice] : {}), ...juego, index: indice });
  }

  async renombrarJuego(antes, ahora) {
    const lista = await this.juegos();
    const indice = lista.findIndex((j) => j.name === antes);
    if (indice < 0) return;
    if (lista.some((j) => j.name === ahora)) await this.quitarJuego(antes);
    else await this.#api('POST', '/api/apps', { ...lista[indice], name: ahora, index: indice });
  }

  async quitarJuego(nombre) {
    const indice = (await this.juegos()).findIndex((j) => j.name === nombre);
    if (indice >= 0) await this.#api('DELETE', `/api/apps/${indice}`);
  }

  async subirPortada(clave, png) {
    const r = await this.#api('POST', '/api/covers/upload', { key: clave, data: png.toString('base64') });
    return r.path || '';
  }

  async emparejar(pin, nombre) {
    if (!/^\d{4}$/.test(pin)) return false;
    return (await this.#api('POST', '/api/pin', { pin, name: nombre })).status === true;
  }

  async consolas() {
    const r = await this.#api('GET', '/api/clients/list');
    return (r.named_certs || []).map((c) => ({ nombre: c.name || 'Dispositivo', id: c.uuid }));
  }

  quitarConsola(id) { return this.#api('POST', '/api/clients/unpair', { uuid: id }); }

  async mando() { return this.#api('GET', '/api/vigembus/status').catch(() => null); }
  instalarMando() { return this.#api('POST', '/api/vigembus/install', {}); }

  async servidor() {
    const r = await pedir({ seguro: false, puerto: this.puertoJuego, ruta: '/serverinfo?uniqueid=0123456789ABCDEF', espera: 3000 });
    return { nombre: etiqueta(r.texto, 'hostname'), id: etiqueta(r.texto, 'uniqueid'), direccionFuera: etiqueta(r.texto, 'ExternalIP'), ocupado: etiqueta(r.texto, 'state') === 'SUNSHINE_SERVER_BUSY' };
  }
}

module.exports = { Sunshine, ErrorSunshine, etiqueta, PUERTO_JUEGO, PUERTO_WEB };
