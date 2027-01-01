// Junta las piezas: qué falta por preparar y cómo prepararlo. No sabe nada de ventanas.
const crypto = require('node:crypto');
const { Sunshine } = require('./sunshine');
const red = require('./red');
const juegos = require('./juegos');

const USUARIO = 'volantis';
// En casa no se cifra (menos trabajo para la Vita); fuera es obligatorio.
const AJUSTES = { upnp: 'enabled', lan_encryption_mode: '0', wan_encryption_mode: '2', origin_web_ui_allowed: 'pc', address_family: 'ipv4' };

class Volantis {
  constructor({ almacen, windows, opciones = {}, portada = async () => null }) {
    this.almacen = almacen; this.windows = windows; this.portada = portada; this.opciones = opciones;
    this.sunshine = new Sunshine({ ...opciones, acceso: almacen.leer('acceso') || null });
  }

  #nuevoAcceso() { return { usuario: USUARIO, clave: crypto.randomBytes(18).toString('base64url') }; }

  // Apodos. El del PC lo anuncia Sunshine; los de cada aparato conectado se guardan aquí.
  async ponerNombrePc(texto) {
    const nombre = limpiarApodo(texto);
    if (!await this.sunshine.guardarAjustes({ sunshine_name: nombre })) return;
    if (!await this.sunshine.reiniciar()) throw new Error('Sunshine no volvió a arrancar. Reinicia el PC.');
  }

  ponerApodo(id, texto) { this.almacen.guardar('apodos', { ...this.almacen.leer('apodos'), [id]: limpiarApodo(texto) }); }

  async estado() {
    const w = this.windows;
    const e = { windows: w.enWindows, instalado: !w.enWindows || !!w.carpetaSunshine(), sunshine: await this.sunshine.situacion(), consolas: [], juegos: [], fuera: this.almacen.leer('fuera') || null, direccionManual: this.almacen.leer('direccionManual') || '', despertar: !!this.almacen.leer('despertar'), todos: !!this.almacen.leer('todos') };
    const i = await red.interfazPrincipal(); e.red = i && { ip: i.ip, mac: i.mac, wifi: i.wifi };
    if (e.sunshine === 'listo') {
      const [consolas, lista, servidor, mando] = await Promise.all([this.sunshine.consolas(), this.sunshine.juegos(), this.sunshine.servidor().catch(() => null), this.sunshine.mando()]);
      const apodos = this.almacen.leer('apodos') || {}; e.consolas = consolas.map((c) => ({ ...c, nombre: apodos[c.id] || c.nombre })); e.juegos = lista.map((j) => j.name); e.ocupado = !!servidor?.ocupado; e.nombrePc = servidor?.nombre || '';
      e.faltaMando = w.enWindows && !!mando && !(mando.installed && mando.version_compatible);
    }
    return e;
  }

  // Un solo botón: instala lo que falte, crea la contraseña y deja los ajustes puestos.
  async preparar(avisar = () => {}) {
    const w = this.windows;
    if (w.enWindows && !w.carpetaSunshine()) {
      avisar('Descargando Sunshine, el programa que envía la imagen...', 0);
      await w.instalar(this.opciones.temporal, (p) => avisar(p < 1 ? 'Descargando Sunshine...' : 'Instalando. Windows te pedirá permiso...', p));
    }
    avisar('Arrancando...', 1);
    let situacion = await this.#esperar(w.enWindows ? 20 : 2);
    if (situacion === 'apagado' && w.enWindows) { await w.arrancarServicio(); situacion = await this.#esperar(40); }
    if (situacion === 'apagado') throw new Error('Sunshine no arranca. Reinicia el PC y vuelve a probar.');
    if (situacion === 'sin-estrenar') {
      const acceso = this.#nuevoAcceso();
      this.almacen.guardar('acceso', acceso); // antes de usarla, para no perderla si algo se corta
      await this.sunshine.estrenar(acceso.usuario, acceso.clave);
    } else if (situacion === 'acceso') {
      if (!w.enWindows) throw new Error('Sunshine ya tenía otra contraseña');
      avisar('Sunshine ya estaba en este PC. Windows te pedirá permiso para conectarlo con Volantis...', 1);
      const acceso = this.#nuevoAcceso();
      await w.renovarAcceso(acceso.usuario, acceso.clave);
      this.almacen.guardar('acceso', acceso); this.sunshine.acceso = acceso;
      if (await this.#esperar(40) !== 'listo') throw new Error('No se pudo cambiar la contraseña de Sunshine');
    }
    avisar('Poniendo los ajustes para la Vita...', 1);
    if (await this.sunshine.guardarAjustes(AJUSTES)) { avisar('Aplicando los cambios...', 1); if (!await this.sunshine.reiniciar()) throw new Error('Sunshine no volvió a arrancar. Reinicia el PC.'); }
  }

  async #esperar(intentos) {
    let s = 'apagado';
    for (let i = 0; i < intentos; i++) { s = await this.sunshine.situacion(); if (s !== 'apagado') return s; await new Promise((r) => setTimeout(r, 1000)); }
    return s;
  }

  async mandoVirtual() {
    const r = await this.sunshine.instalarMando();
    if (r.status === false) throw new Error('No se pudo instalar el mando. Hazlo desde la página de Sunshine.');
  }

  async emparejar(pin, nombre = 'PS Vita') {
    const antes = new Set((await this.sunshine.consolas()).map((c) => c.id));
    if (!await this.sunshine.emparejar(pin, nombre)) return false;
    // El «sí» llega antes de que la Vita termine: se espera a verla en la lista.
    for (let i = 0; i < 20; i++) {
      if ((await this.sunshine.consolas()).some((c) => !antes.has(c.id))) return true;
      await new Promise((r) => setTimeout(r, 400));
    }
    return false;
  }

  // Sin Steam en el PC, su acceso no abriría nada: se quita.
  async #traducirModos(haySteam) {
    for (const [clave, m] of Object.entries(juegos.MODOS)) {
      if (!(await this.sunshine.juegos()).some((j) => j.name === m.antes)) continue;
      if (clave === 'steam' && !haySteam) await this.sunshine.quitarJuego(m.antes);
      else await this.sunshine.renombrarJuego(m.antes, m.nombre);
    }
  }

  ponerModo(clave, puesto) {
    const m = juegos.MODOS[clave];
    if (!m) throw new Error('Ese acceso no existe');
    return puesto ? this.sunshine.ponerJuego({ name: m.nombre, ...m.app }) : this.sunshine.quitarJuego(m.nombre);
  }

  async ponerAMano(datos) {
    const j = juegos.deArchivo(datos);
    if ((await this.sunshine.juegos()).some((o) => o.name.toLowerCase() === j.nombre.toLowerCase())) throw new Error('Ya hay un juego con ese nombre en la Vita');
    await this.ponerJuegos([j]);
  }

  async buscarJuegos(origen) {
    const tiendas = origen || await this.windows.tiendas();
    await this.#traducirModos(!!tiendas.steam);
    const nombres = (await this.sunshine.juegos()).map((j) => j.name); const puestos = new Set(nombres);
    const modos = Object.entries(juegos.MODOS).filter(([c]) => c !== 'steam' || tiendas.steam).map(([c, m]) => ({ clave: c, nombre: m.nombre, puesto: puestos.has(m.nombre) }));
    const lista = (await juegos.buscar(tiendas)).map((j) => ({ ...j, puesto: puestos.has(j.nombre), destacado: juegos.esCyberpunk(j.nombre) }));
    const conocidos = new Set(lista.map((j) => j.nombre));
    for (const n of nombres) if (!conocidos.has(n) && !juegos.esModo(n)) lista.push({ clave: `otro-${n}`, nombre: n, tienda: 'Añadido a mano', puesto: true });
    return { modos, lista };
  }

  async ponerJuegos(lista) {
    for (const j of lista) {
      const png = j.portada ? await this.portada(j.portada).catch(() => null) : null;
      await this.sunshine.ponerJuego(juegos.paraSunshine(j, png ? await this.sunshine.subirPortada(j.clave, png).catch(() => '') : ''));
    }
  }

  // «Todos los juegos»: pone los que haya y, en cada repaso, los que se instalen después.
  // Solo retira los que puso este modo y ya no están en el PC; lo elegido a mano no se toca.
  async ponerTodos(valor, origen) {
    this.almacen.guardar('todos', valor === true);
    if (valor !== true) { this.almacen.guardar('automaticos', []); return { puestos: 0, quitados: 0 }; }
    return this.repasarJuegos(origen);
  }

  repasarJuegos(origen) {
    this.repaso ||= this.#repasarJuegos(origen).finally(() => { this.repaso = null; });
    return this.repaso;
  }

  async #repasarJuegos(origen) {
    const nada = { puestos: 0, quitados: 0 };
    if (!this.almacen.leer('todos') || await this.sunshine.situacion() !== 'listo') return nada;
    if ((await this.sunshine.servidor()).ocupado) return nada; // en mitad de una partida no se toca la lista
    const { lista } = await this.buscarJuegos(origen);
    const enElPc = new Set(lista.filter((j) => !j.clave.startsWith('otro-')).map((j) => j.nombre));
    const nuevos = lista.filter((j) => !j.puesto);
    const antes = this.almacen.leer('automaticos') || [];
    const sobran = antes.filter((n) => !enElPc.has(n));
    this.almacen.guardar('automaticos', [...new Set([...antes.filter((n) => enElPc.has(n)), ...nuevos.map((j) => j.nombre)])]);
    await this.ponerJuegos(nuevos);
    for (const n of sobran) await this.sunshine.quitarJuego(n);
    return { puestos: nuevos.length, quitados: sobran.length };
  }

  // Averigua si se puede entrar desde fuera preguntando al router de casa.
  async mirarFuera() {
    const i = await red.interfazPrincipal();
    if (!i) throw new Error('Este PC no tiene conexión');
    const manual = this.almacen.leer('direccionManual') || '';
    const router = await red.Router.encontrar(i.ip);
    const r = { fecha: Date.now(), ipLocal: i.ip, router: !!router, direccion: manual, clase: manual ? 'manual' : 'desconocida', faltan: [], enlace: '' };
    if (router) {
      const ip = await router.direccionFuera().catch(() => '');
      r.faltan = await router.puertosQueFaltan(i.ip);
      if (!manual) { r.clase = red.claseDeSalida(ip); r.direccion = r.clase === 'directa' ? ip : ''; }
      else if (ip && ['compartida', 'doble-router'].includes(red.claseDeSalida(ip))) r.clase = red.claseDeSalida(ip);
    } else r.faltan = Object.entries(red.PUERTOS).flatMap(([p, l]) => l.map((n) => `${p} ${n}`));
    r.enlace = router ? router.origen : this.windows.enWindows ? await this.windows.puertaDeEnlace() : '';
    this.almacen.guardar('fuera', r);
    await this.publicar(r);
    return r;
  }

  // La dirección va en la ficha del PC que la Vita lee en casa. Aplicarla reinicia Sunshine: nunca en mitad de una partida.
  async publicar(r) {
    const s = await this.sunshine.servidor();
    const ip = r.direccion;
    if (!ip || s.direccionFuera === ip) return false;
    if (s.ocupado) return false;
    if (!await this.sunshine.guardarAjustes({ external_ip: ip })) return false;
    return this.sunshine.reiniciar();
  }

  ponerDireccion(texto) {
    const t = texto.trim().toLowerCase();
    if (t && !red.direccionValida(t)) throw new Error('Esa dirección no sirve. Ejemplo: 83.45.12.7');
    this.almacen.guardar('direccionManual', t);
    return this.mirarFuera();
  }

  async permitirDespertar() {
    const i = await red.interfazPrincipal();
    if (!i) throw new Error('Este PC no tiene conexión');
    const c = await this.windows.permitirDespertar(i.mac);
    if (c !== 0) throw new Error('La tarjeta de red no lo permite. Mira en la BIOS la opción Wake-on-LAN.');
    this.almacen.guardar('despertar', true);
  }
}

function limpiarApodo(texto) {
  const t = String(texto || '').replace(/[\u0000-\u001f<>&"]/g, '').trim();
  if (!t) throw new Error('Escribe un nombre');
  if (t.length > 30) throw new Error('El nombre es demasiado largo');
  return t;
}

module.exports = { Volantis, AJUSTES };
