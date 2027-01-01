const $ = (s, d = document) => d.querySelector(s);
const panel = $('#panel');
let estado = null; let paso = null; let ocupado = false; let encontrados = null; let modos = []; let nuevo = null;

// Crea elementos sin escribir HTML a mano: los nombres de los juegos vienen de fuera.
function crear(tipo, datos = {}, ...hijos) {
  const e = document.createElement(tipo);
  for (const [k, v] of Object.entries(datos)) { if (k === 'clase') e.className = v; else if (k.startsWith('on')) e.addEventListener(k.slice(2), v); else if (k in e) e[k] = v; else e.setAttribute(k, v); }
  e.append(...hijos.flat().filter((h) => h !== null && h !== undefined && h !== false));
  return e;
}
const p = (t, clase = 'texto') => crear('p', { clase }, t);
const boton = (t, alPulsar, clase = '') => crear('button', { clase: `boton ${clase}`, onclick: alPulsar }, t);

let reloj;
function aviso(texto, bueno = false) {
  const a = $('#aviso'); a.textContent = texto; a.className = bueno ? 'bueno' : ''; a.hidden = false;
  clearTimeout(reloj); reloj = setTimeout(() => { a.hidden = true; }, 7000);
}

async function hacer(accion, exito) {
  if (ocupado) return undefined;
  ocupado = true; panel.querySelectorAll('button, input').forEach((b) => { b.disabled = true; });
  try { const r = await accion(); if (exito) aviso(exito, true); return r; } catch (e) { aviso(e.message); return undefined; } finally { ocupado = false; await refrescar(true); }
}

const listo = {
  preparar: () => estado.sunshine === 'listo' && !estado.faltaMando,
  vita: () => estado.consolas.length > 0,
  juegos: () => estado.juegos.some((j) => !['Desktop', 'Steam Big Picture', 'Low Res Desktop', 'Escritorio del PC'].includes(j)),
  fuera: () => !!estado.fuera && ['directa', 'manual'].includes(estado.fuera.clase) && estado.fuera.faltan.length === 0,
  archivos: () => estado.archivos.length > 0,
};
const detalle = {
  preparar: () => listo.preparar() ? 'PC preparado' : 'Empieza aquí',
  vita: () => listo.vita() ? (estado.consolas.length === 1 ? 'Uno conectado' : `${estado.consolas.length} conectados`) : 'Ninguno todavía',
  juegos: () => listo.juegos() ? `${estado.juegos.length} en tus dispositivos` : 'Elige cuáles',
  fuera: () => listo.fuera() ? 'Preparado' : 'Opcional',
  archivos: () => estado.esperando.length ? 'Pide permiso' : estado.archivos.length ? `${estado.archivos.length} colgado${estado.archivos.length === 1 ? '' : 's'}` : 'Duran 48 horas',
};

const peso = (b) => b >= 1048576 ? `${(b / 1048576).toFixed(1).replace('.', ',')} MB` : `${Math.max(1, Math.round(b / 1024))} KB`;
const queda = (s) => s >= 3600 ? `${Math.floor(s / 3600)} h` : `${Math.max(1, Math.ceil(s / 60))} min`;

// Un campo con su botón, para poner nombre a cada aparato.
function apodo(actual, etiqueta, guardar, hecho) {
  const campo = crear('input', { value: actual, maxLength: 30, 'aria-label': etiqueta, spellcheck: false });
  return crear('span', { clase: 'fila' }, campo, boton('Guardar', () => hacer(() => guardar(campo.value), hecho)));
}

// Qué se está emparejando: da el nombre con el que sale en la lista.
let tipo = 'vita';

// Lo que se va escribiendo sobrevive a los repintados.
const datosEnchufe = { servidor: '', clave: '', id: '' };
function cajaEnchufe() {
  const titulo = crear('summary', {}, 'Encender este PC desde fuera con un enchufe Shelly');
  if (estado.enchufe) return crear('details', { clase: 'caja', open: true }, titulo, p(`Enchufe ${estado.enchufe} puesto. Abre Volantis en la Vita una vez en casa para que lo aprenda. Después, estando fuera y con el PC apagado, sale el arco Encender.`, 'texto'), crear('div', { clase: 'fila' }, boton('Quitar el enchufe', () => hacer(() => volantis.quitarEnchufe(), 'Enchufe quitado'))));
  const campo = (k, t, tipo = 'text') => crear('label', { clase: 'fila' }, t, crear('input', { type: tipo, value: datosEnchufe[k], maxLength: 400, spellcheck: false, autocomplete: 'off', oninput: (e) => { datosEnchufe[k] = e.target.value; } }));
  return crear('details', { clase: 'caja', open: abiertoEnchufe, ontoggle: (e) => { abiertoEnchufe = e.target.open; } }, titulo,
    crear('ol', { clase: 'texto' },
      crear('li', {}, 'Conecta el PC al enchufe y añade el enchufe en la app Shelly del móvil, con una cuenta.'),
      crear('li', {}, 'En la BIOS del PC, pon «Restore on AC Power Loss» en «Power On».'),
      crear('li', {}, 'En la app Shelly: Ajustes de usuario, «Authorization cloud key». Copia el servidor y la clave.'),
      crear('li', {}, 'En el enchufe: Ajustes, Información del dispositivo. Copia el «Device Id».')),
    campo('servidor', 'Servidor'), campo('clave', 'Clave', 'password'), campo('id', 'Device Id'),
    crear('div', { clase: 'fila' }, boton('Guardar y probar', () => hacer(async () => { await volantis.ponerEnchufe(datosEnchufe); datosEnchufe.clave = ''; }, 'Enchufe guardado'), 'oro')));
}
let abiertoEnchufe = false;

const vistas = {
  archivos() {
    const hijos = [crear('h2', {}, 'Archivos'), p('Cuelga aquí un archivo, por ejemplo un VPK, y bájalo en la Vita desde el arco Archivos. A las 48 horas se borra de aquí. Solo funciona en casa, en la misma red.')];
    if (estado.archivosError) hijos.push(crear('div', { clase: 'caja' }, crear('p', {}, crear('span', { clase: 'punto regular' }), estado.archivosError)));
    for (const a of estado.esperando) hijos.push(crear('div', { clase: 'caja fila' }, crear('span', {}, crear('span', { clase: 'punto regular' }), `${a.nombre} quiere acceder a tus archivos y a tu enchufe.`), boton('Permitir', () => hacer(() => volantis.permitirAparato(a.huella, true), 'Permitido. En el aparato, vuelve a entrar en Archivos.'), 'oro'), boton('No', () => hacer(() => volantis.permitirAparato(a.huella, false)))));
    for (const a of estado.archivos) hijos.push(crear('div', { clase: 'caja fila' }, crear('span', {}, a.nombre, crear('small', {}, ` · ${peso(a.tam)} · quedan ${queda(a.quedan)}`)), boton('Quitar', () => hacer(() => volantis.quitarArchivo(a.id), 'Quitado'))));
    hijos.push(crear('div', { clase: 'fila' }, boton('Colgar un archivo', () => hacer(() => volantis.colgarArchivos()), 'oro')));
    for (const a of estado.permitidos) hijos.push(crear('div', { clase: 'fila' }, crear('span', { clase: 'texto suave' }, `${a.nombre} tiene permiso.`), boton('Quitar permiso', () => hacer(() => volantis.olvidarAparato(a.huella), 'Permiso quitado'))));
    return hijos;
  },
  preparar() {
    if (estado.sunshine === 'listo') {
      const hijos = [crear('h2', {}, 'Tu PC está preparado'), p(['Nombre: ', crear('b', {}, estado.nombrePc || 'PC'), '. Dirección en casa: ', crear('code', {}, estado.red?.ip || 'sin red')])];
      hijos.push(crear('div', { clase: 'fila' }, 'Apodo de este PC', apodo(estado.nombrePc || '', 'Apodo de este PC', (t) => volantis.ponerNombrePc(t), 'Apodo guardado. Así saldrá al añadirlo en tus dispositivos.')));
      if (estado.faltaMando) hijos.push(crear('div', { clase: 'caja' }, crear('p', {}, crear('span', { clase: 'punto regular' }), 'Falta el mando virtual, que es lo que recibe los botones de tus dispositivos.'), crear('div', { clase: 'fila', style: '' }, boton('Instalar el mando', () => hacer(() => volantis.mando(), 'Mando instalado. Si no responde, reinicia el PC.'), 'oro'))));
      hijos.push(crear('div', { clase: 'caja' }, crear('p', {}, crear('span', { clase: `punto ${estado.red?.wifi ? 'regular' : 'bien'}` }), estado.red?.wifi ? 'El PC va por Wi-Fi. Con cable al router los botones responden antes.' : 'El PC va por cable: es lo mejor para que los botones respondan rápido.')));
      const arranque = crear('input', { type: 'checkbox', onchange: (e) => volantis.arranque(e.target.checked).catch((x) => aviso(x.message)) });
      volantis.arranque().then((v) => { arranque.checked = v; }).catch(() => {});
      hijos.push(crear('label', { clase: 'fila' }, arranque, 'Abrir Volantis con Windows, para tener al día la dirección de casa'));
      hijos.push(crear('div', { clase: 'fila' }, estado.consolas.length ? boton('Ver los juegos', () => ir('juegos'), 'oro') : boton('Conectar un dispositivo', () => ir('vita'), 'oro'), boton('Revisar otra vez', () => hacer(() => volantis.preparar(), 'Todo en orden'))));
      return hijos;
    }
    const yaEstaba = estado.instalado;
    return [
      crear('h2', {}, yaEstaba ? 'Vamos a poner en marcha tu PC' : 'Vamos a preparar tu PC'),
      p(yaEstaba ? 'Sunshine, el programa que envía la imagen del juego, ya está en este PC. Volantis lo configura para tus dispositivos.' : 'Volantis instala Sunshine, un programa libre que envía la imagen del juego a tus dispositivos, y lo deja configurado. Se descarga de su página oficial y se comprueba antes de abrirlo.'),
      p('Windows te pedirá permiso. No hace falta crear ninguna cuenta y nada pasa por servidores de otros.', 'texto suave'),
      crear('div', { clase: 'fila' }, boton(yaEstaba ? 'Configurar' : 'Preparar mi PC', preparar, 'oro')),
    ];
  },
  vita() {
    if (estado.sunshine !== 'listo') return primeroPreparar();
    const hijos = [crear('h2', {}, 'Mis dispositivos')];
    for (const c of estado.consolas) hijos.push(crear('div', { clase: 'caja fila' }, crear('span', {}, crear('span', { clase: 'punto bien' }), c.nombre), apodo(c.nombre, `Apodo de ${c.nombre}`, (t) => volantis.ponerApodo(c.id, t), 'Apodo guardado'), boton('Quitar', () => { if (confirm(`¿Quitar ${c.nombre}? Habrá que conectarlo de nuevo para jugar.`)) hacer(() => volantis.quitarConsola(c.id), 'Dispositivo quitado'); })));
    hijos.push(crear('ol', { clase: 'texto' }, crear('li', {}, 'En la Vita o en el móvil, abre Volantis y pulsa Añadir PC.'), crear('li', {}, 'Elige este PC en la lista. Si no sale, escribe la dirección ', crear('code', {}, estado.red?.ip || 'sin red'), '.'), crear('li', {}, 'Escribe aquí el código de cuatro cifras que aparece en su pantalla.')));
    const elegir = (valor, texto) => crear('label', { clase: 'fila' }, crear('input', { type: 'radio', name: 'tipo', checked: tipo === valor, onchange: () => { tipo = valor; } }), texto);
    hijos.push(crear('div', { clase: 'fila' }, 'Vas a conectar:', elegir('vita', 'PS Vita'), elegir('movil', 'Móvil')));
    const casillas = [0, 1, 2, 3].map((n) => crear('input', { inputMode: 'numeric', maxLength: 1, autocomplete: 'off', 'aria-label': `Cifra ${n + 1}` }));
    const enviar = async () => {
      const pin = casillas.map((c) => c.value).join('');
      if (!/^\d{4}$/.test(pin)) return aviso('Faltan cifras del código');
      const bien = await hacer(() => volantis.emparejar(pin, tipo));
      if (bien) { aviso('Conectado. Ya puedes elegir los juegos.', true); ir('juegos'); } else if (bien === false) aviso('No coincide. Comprueba que el código sigue en la pantalla del dispositivo.');
      return undefined;
    };
    casillas.forEach((c, n) => {
      c.addEventListener('input', () => { c.value = c.value.replace(/\D/g, ''); if (c.value && casillas[n + 1]) casillas[n + 1].focus(); });
      c.addEventListener('keydown', (e) => { if (e.key === 'Backspace' && !c.value && casillas[n - 1]) casillas[n - 1].focus(); if (e.key === 'Enter') enviar(); });
      c.addEventListener('paste', (e) => { e.preventDefault(); [...e.clipboardData.getData('text').replace(/\D/g, '').slice(0, 4)].forEach((d, i) => { casillas[i].value = d; }); });
    });
    hijos.push(crear('div', { clase: 'fila' }, crear('div', { clase: 'pin' }, casillas), boton('Conectar', enviar, 'oro')));
    return hijos;
  },
  juegos() {
    if (estado.sunshine !== 'listo') return primeroPreparar();
    const hijos = [crear('h2', {}, 'Juegos para tus dispositivos'), p('Siguen en tu PC: en tus dispositivos solo se añade un acceso para abrirlos.')];
    if (!encontrados) { hijos.push(p('Buscando tus juegos...', 'suave')); buscar(); return hijos; }
    const cual = (todos, titulo, texto) => crear('label', { clase: `caja ${estado.todos === todos ? 'destacado' : ''}` },
      crear('input', { type: 'radio', name: 'cuales', checked: estado.todos === todos, onchange: async () => { await hacer(() => volantis.ponerTodos(todos), todos ? 'Todos tus juegos están en tus dispositivos' : 'Ahora eliges tú'); encontrados = null; pintar(); } }),
      crear('span', {}, titulo, crear('small', {}, texto)));
    hijos.push(crear('div', { clase: 'juegos modos' },
      cual(true, 'Todos los juegos', 'Los que tienes y los que instales más adelante'),
      cual(false, 'Elegir yo', 'Solo los que marques abajo')));
    const marcas = new Map(); const marcasModo = new Map();
    const explicacion = { steam: 'Tu biblioteca entera, con la pantalla de la Steam Deck', escritorio: 'Modo remoto: abre cualquier programa' };
    hijos.push(crear('div', { clase: 'juegos modos' }, modos.map((m) => {
      const c = crear('input', { type: 'checkbox', checked: m.puesto }); marcasModo.set(m, c);
      return crear('label', { clase: 'caja destacado' }, c, crear('span', {}, m.nombre, crear('small', {}, explicacion[m.clave])));
    })));
    if (!encontrados.length) hijos.push(p('No he encontrado juegos de Steam, Epic o GOG en este PC. Puedes añadir los tuyos abajo.', 'suave'));
    hijos.push(crear('div', { clase: 'juegos' }, encontrados.map((j) => {
      const c = crear('input', { type: 'checkbox', checked: j.puesto || j.destacado, disabled: estado.todos && !j.clave.startsWith('otro-') }); marcas.set(j, c);
      return crear('label', { clase: `caja ${j.destacado ? 'destacado' : ''}` }, c, crear('span', {}, j.nombre, crear('small', {}, j.tienda + (j.puesto && !j.clave.startsWith('otro-') ? ' · ya está puesto' : ''))));
    })));
    hijos.push(crear('div', { clase: 'fila' },
      boton('Guardar', async () => {
        const poner = [...marcas].filter(([j, c]) => c.checked && !j.puesto).map(([j]) => j.clave);
        const quitar = [...marcas].filter(([j, c]) => !c.checked && j.puesto).map(([j]) => j.nombre);
        await hacer(async () => { for (const [m, c] of marcasModo) if (c.checked !== m.puesto) await volantis.ponerModo(m.clave, c.checked); await volantis.ponerJuegos(poner); for (const n of quitar) await volantis.quitarJuego(n); encontrados = null; }, 'Lista guardada');
      }, 'oro'),
      boton('Añadir otro juego', anadir), boton('Buscar otra vez', () => { encontrados = null; pintar(); })));
    if (nuevo) hijos.push(fichaNuevo());
    if (modos.some((m) => m.clave === 'steam')) hijos.push(crear('details', { clase: 'caja' }, crear('summary', {}, 'Modo Steam: cómo sacarle partido en la Vita'), crear('ul', { clase: 'texto' },
      crear('li', {}, 'Abre Steam en el PC e inicia sesión una vez. Después ya puedes entrar desde tus dispositivos.'),
      crear('li', {}, 'Si la letra se ve pequeña, súbela en los ajustes de Steam, en Accesibilidad.'),
      crear('li', {}, 'Durante la partida, pulsa SELECT + START: ahí están el menú de Steam y su menú rápido, como los botones de la Steam Deck.'),
      crear('li', {}, 'Para ver aquí los juegos de otras tiendas, en Steam usa «Juegos» y «Añadir un producto que no es de Steam».'))));
    if (encontrados.some((j) => j.destacado)) hijos.push(crear('details', { clase: 'caja' }, crear('summary', {}, 'Cyberpunk 2077: cómo dejarlo para la Vita'), crear('ul', { clase: 'texto' },
      crear('li', {}, 'Vídeo: sin sincronización vertical y con un máximo de 60 FPS.'),
      crear('li', {}, 'Gráficos: DLSS o FSR en Rendimiento y sin trazado de rayos. Lo importante es que no baje de 60 FPS.'),
      crear('li', {}, 'Generación de fotogramas desactivada: da más FPS, pero añade retraso a los botones.'),
      crear('li', {}, 'NVIDIA Reflex activado, si tu tarjeta lo tiene.'),
      crear('li', {}, 'Interfaz: letra y subtítulos al tamaño más grande, porque la pantalla de la Vita es pequeña.'),
      crear('li', {}, 'En la Vita, deja Mandos en Acción: L apunta y R dispara.'))));
    return hijos;
  },
  fuera() {
    if (estado.sunshine !== 'listo') return primeroPreparar();
    const f = estado.fuera; const hijos = [crear('h2', {}, 'Jugar desde otra casa')];
    if (!f) return [...hijos, p('Volantis mira si tu router deja entrar a tus dispositivos desde fuera, lo prepara y guarda la dirección de tu casa. Se pregunta solo a tu router.'), crear('div', { clase: 'fila' }, boton('Comprobar', mirar, 'oro')), cajaEnchufe()];
    const caja = (color, ...t) => crear('div', { clase: 'caja' }, crear('p', {}, crear('span', { clase: `punto ${color}` }), ...t));
    if (f.clase === 'compartida') hijos.push(caja('mal', 'Tu operadora comparte una misma dirección entre varias casas (CG-NAT), así que nadie puede entrar desde fuera. Llama y pide «salir de CG-NAT» o «una IP pública». Suele ser gratis.'));
    else if (f.clase === 'doble-router') hijos.push(caja('mal', 'Hay dos routers, uno detrás de otro. Pon el de la operadora en modo puente, o abre los puertos también en él.'));
    else if (f.direccion) hijos.push(caja('bien', 'Dirección de tu casa: ', crear('code', {}, f.direccion), f.clase === 'manual' ? ' (puesta a mano)' : ''));
    else hijos.push(caja('regular', 'Tu router no dice cuál es la dirección de tu casa. Mírala en su página, en «IP pública» o «IP WAN», y escríbela abajo.'));
    if (f.clase !== 'compartida') {
      if (!f.faltan.length) hijos.push(caja('bien', 'El router ya deja pasar a tus dispositivos.'));
      else hijos.push(crear('div', { clase: 'caja' }, crear('p', {}, crear('span', { clase: 'punto regular' }), f.router ? 'El router aún no ha abierto la entrada. Espera un minuto y vuelve a comprobar. Si sigue igual, hazlo a mano:' : 'El router no se deja configurar solo. Hay que abrir la entrada a mano, una vez:'),
        crear('ol', {}, crear('li', {}, 'Abre la página de tu router y busca «Puertos», «NAT» o «Reenvío de puertos». También puedes activar ahí «UPnP» y volver a comprobar.'), crear('li', {}, 'Dirige estos puertos al PC ', crear('code', {}, f.ipLocal), ': TCP ', crear('code', {}, '47984, 47989, 48010'), ' y UDP ', crear('code', {}, '47998, 47999, 48000'), '.'), crear('li', {}, 'Guarda y vuelve a comprobar.'))));
    }
    const campo = crear('input', { value: estado.direccionManual, placeholder: 'Solo si no sale sola', 'aria-label': 'Dirección de fuera', spellcheck: false });
    hijos.push(crear('div', { clase: 'fila' }, boton('Comprobar otra vez', mirar, 'oro'), f.enlace && boton('Abrir mi router', () => volantis.abrirRouter()), campo, boton('Guardar dirección', () => hacer(() => volantis.ponerDireccion(campo.value), 'Dirección guardada'))));
    hijos.push(p('Después, abre Volantis en la Vita una vez con el Wi-Fi de casa: aprende la dirección sola. Ya puedes probar desde otra casa o con los datos del móvil.', 'texto suave'));
    hijos.push(crear('div', { clase: 'caja fila' }, crear('span', { clase: 'texto' }, crear('span', { clase: `punto ${estado.despertar ? 'bien' : ''}` }), estado.despertar ? 'La Vita puede despertar este PC en casa. Déjalo en Suspender, no lo apagues.' : 'Despertar el PC desde la Vita, estando en casa y con el PC suspendido.'), !estado.despertar && boton('Permitir', () => hacer(() => volantis.permitirDespertar(), 'Listo. Deja el PC en Suspender en vez de apagarlo.'))));
    hijos.push(cajaEnchufe());
    return hijos;
  },
};
const primeroPreparar = () => [crear('h2', {}, 'Antes, prepara el PC'), p('Es un solo botón.'), crear('div', { clase: 'fila' }, boton('Ir a Preparar', () => ir('preparar'), 'oro'))];

async function anadir() { const r = await hacer(() => volantis.elegirPrograma()); if (r) { nuevo = { ...r, abre: '' }; pintar(); $('#nombre-nuevo').focus(); } }
function fichaNuevo() {
  const nombre = crear('input', { id: 'nombre-nuevo', value: nuevo.nombre, maxLength: 60, 'aria-label': 'Nombre del juego', spellcheck: false, oninput: (e) => { nuevo.nombre = e.target.value; } });
  return crear('div', { clase: 'caja' }, crear('p', {}, 'Nombre del juego. Abre ', crear('code', {}, nuevo.archivo), nuevo.abre && ' con ', nuevo.abre && crear('code', {}, nuevo.abre)),
    crear('div', { clase: 'fila ficha' }, nombre,
      boton('Añadir', async () => { const bien = await hacer(async () => { await volantis.ponerAMano(nuevo.nombre); nuevo = null; encontrados = null; return true; }, 'Juego añadido. Ya sale en tus dispositivos.'); if (bien) pintar(); }, 'oro'),
      nuevo.admiteArchivo && boton('Es un emulador: elegir la ISO', async () => { const r = await hacer(() => volantis.elegirArchivo()); if (r) { nuevo.abre = r.archivo; nuevo.nombre = r.nombre; pintar(); } }),
      boton('Cancelar', () => { nuevo = null; pintar(); })));
}
async function buscar() { try { ({ modos, lista: encontrados } = await volantis.buscarJuegos()); } catch (e) { encontrados = []; aviso(e.message); } if (paso === 'juegos') pintar(); }
const mirar = () => { const t = p('Preguntando al router... tarda unos segundos.', 'suave'); panel.append(t); return hacer(() => volantis.mirarFuera()); };

async function preparar() {
  const texto = p('Empezando...'); const barra = crear('span'); panel.append(texto, crear('div', { clase: 'barra' }, barra));
  progreso = ({ texto: t, parte }) => { texto.textContent = t; barra.style.width = `${Math.round(parte * 100)}%`; };
  await hacer(() => volantis.preparar(), 'PC preparado');
  progreso = null;
}
let progreso = null;
volantis.alProgresar((d) => progreso?.(d));

function verNovedad(v) {
  const caja = $('#novedad'); if (!v) return;
  const texto = crear('span', {}, crear('b', {}, `Hay una versión nueva: ${v.version}`), v.notas && ` · ${v.notas}`);
  const b = boton('Actualizar', async () => {
    if (ocupado) return; b.disabled = true;
    progreso = ({ texto: t, parte }) => { texto.textContent = `${t} ${Math.round(parte * 100)} %`; };
    try { await volantis.actualizar(); texto.textContent = 'Instalando. Volantis se cierra y vuelve a abrirse solo.'; } catch (e) { aviso(e.message); verNovedad(v); } finally { progreso = null; }
  }, 'oro');
  caja.replaceChildren(texto, b); caja.hidden = false;
}
volantis.alHaberVersion(verNovedad);
volantis.version().then((v) => { $('#version').textContent = ` · ${v.actual}`; verNovedad(v.nueva); });

function ir(nuevo) { paso = nuevo; pintar(); panel.focus({ preventScroll: true }); panel.scrollTop = 0; }

function pintar() {
  for (const b of document.querySelectorAll('nav button')) {
    const n = b.dataset.paso; const hecho = listo[n]();
    b.classList.toggle('hecho', hecho); $('i', b).textContent = hecho ? '✓' : [...b.parentNode.children].indexOf(b) + 1; $('small', b).textContent = detalle[n]();
    if (n === paso) b.setAttribute('aria-current', 'step'); else b.removeAttribute('aria-current');
  }
  $('#resumen').textContent = estado.ocupado ? 'Jugando ahora' : listo.preparar() && listo.vita() && listo.juegos() ? 'Listo para jugar' : 'Falta poco';
  panel.replaceChildren(...vistas[paso]().filter(Boolean));
}

let ultimo = '';
async function refrescar(siempre = false) {
  if (ocupado) return;
  const nuevo = await volantis.estado(); const marca = JSON.stringify(nuevo);
  estado = nuevo;
  if (!paso) paso = ['preparar', 'vita', 'juegos'].find((n) => !listo[n]()) || 'preparar';
  // Sin cambios no se repinta: borraría lo que se esté escribiendo.
  if (siempre || marca !== ultimo) { ultimo = marca; pintar(); }
}
for (const b of document.querySelectorAll('nav button')) b.addEventListener('click', () => { if (estado && !ocupado) ir(b.dataset.paso); });
refrescar(true).catch((e) => aviso(e.message));
setInterval(() => { if (!document.hidden) refrescar().catch(() => {}); }, 8000);
