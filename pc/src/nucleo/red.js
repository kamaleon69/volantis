// Todo lo de la red se pregunta a este PC y a su propio router; nunca a una página externa.
const os = require('node:os');
const net = require('node:net');
const dgram = require('node:dgram');
const http = require('node:http');

const PUERTOS = { TCP: [47984, 47989, 48010], UDP: [47998, 47999, 48000] };

const numero = (ip) => ip.split('.').reduce((n, p) => n * 256 + Number(p), 0);
const dentro = (ip, base, bits) => Math.floor(numero(ip) / 2 ** (32 - bits)) === Math.floor(numero(base) / 2 ** (32 - bits));
const esCompartida = (ip) => dentro(ip, '100.64.0.0', 10);
const esPrivada = (ip) => dentro(ip, '10.0.0.0', 8) || dentro(ip, '172.16.0.0', 12) || dentro(ip, '192.168.0.0', 16) || dentro(ip, '169.254.0.0', 16) || dentro(ip, '127.0.0.0', 8) || ip === '0.0.0.0';

// 'directa': el router tiene su propia dirección en Internet. 'compartida': la operadora la reparte entre varios clientes.
function claseDeSalida(ip) {
  if (!net.isIPv4(ip || '')) return 'desconocida';
  if (esCompartida(ip)) return 'compartida';
  return esPrivada(ip) ? 'doble-router' : 'directa';
}

const VIRTUAL = /(virtual|vmware|vethernet|hyper-v|wsl|docker|loopback|tap|tun|vpn|hamachi|zerotier|tailscale|bluetooth)/i;
function interfaces(datos = os.networkInterfaces()) {
  const salida = [];
  for (const [nombre, direcciones] of Object.entries(datos)) {
    for (const d of direcciones || []) {
      if (d.family !== 'IPv4' || d.internal || dentro(d.address, '169.254.0.0', 16)) continue;
      salida.push({ nombre, ip: d.address, mac: (d.mac || '').toUpperCase(), virtual: VIRTUAL.test(nombre), wifi: /wi-?fi|wlan|inal/i.test(nombre) });
    }
  }
  return salida.sort((a, b) => a.virtual - b.virtual || a.wifi - b.wifi);
}

function interfazPrincipal(datos) {
  // La que usa Windows para salir: abrir un socket UDP no envía nada, solo elige la ruta.
  return new Promise((listo) => {
    const lista = interfaces(datos);
    const s = dgram.createSocket('udp4');
    const fin = (ip) => { try { s.close(); } catch { /* ya cerrado */ } listo(lista.find((i) => i.ip === ip) || lista[0] || null); };
    s.on('error', () => fin(null));
    s.connect(9, '192.0.2.1', (e) => { if (e) return fin(null); fin(s.address().address); });
  });
}

function buscarRouter(ipLocal, espera = 2500) {
  return new Promise((listo) => {
    const hallados = new Map();
    const s = dgram.createSocket({ type: 'udp4', reuseAddr: true });
    const fin = () => { try { s.close(); } catch { /* ya cerrado */ } listo([...hallados.values()]); };
    s.on('error', fin);
    s.on('message', (m, origen) => {
      const lugar = /^location:\s*(\S+)/im.exec(m.toString());
      if (!lugar) return;
      try {
        const u = new URL(lugar[1]);
        // Un aparato de la red solo puede hablar de sí mismo.
        if (u.protocol === 'http:' && u.hostname === origen.address) hallados.set(u.href, u.href);
      } catch { /* dirección mal escrita */ }
    });
    s.bind(0, ipLocal, () => {
      for (const tipo of ['urn:schemas-upnp-org:device:InternetGatewayDevice:1', 'urn:schemas-upnp-org:device:InternetGatewayDevice:2', 'urn:schemas-upnp-org:service:WANIPConnection:1']) {
        const m = Buffer.from(`M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: "ssdp:discover"\r\nMX: 1\r\nST: ${tipo}\r\n\r\n`);
        s.send(m, 1900, '239.255.255.250', () => {});
        setTimeout(() => { try { s.send(m, 1900, '239.255.255.250', () => {}); } catch { /* cerrado */ } }, 400);
      }
    });
    setTimeout(fin, espera);
  });
}

function pedir(url, { metodo = 'GET', cabeceras = {}, cuerpo, espera = 4000 } = {}) {
  return new Promise((listo, fallo) => {
    const p = http.request(url, { method: metodo, headers: cabeceras }, (r) => {
      let texto = ''; r.setEncoding('utf8');
      r.on('data', (t) => { texto += t; if (texto.length > 512 * 1024) p.destroy(new Error('respuesta demasiado larga')); });
      r.on('end', () => listo({ codigo: r.statusCode, texto }));
    });
    p.setTimeout(espera, () => p.destroy(new Error('el router no contesta')));
    p.on('error', fallo); p.end(cuerpo);
  });
}

const valor = (xml, n) => { const r = new RegExp(`<(?:\\w+:)?${n}>([^<]*)</(?:\\w+:)?${n}>`).exec(xml); return r ? r[1].trim() : ''; };

function servicioDeSalida(xml, base) {
  for (const bloque of xml.match(/<service>[\s\S]*?<\/service>/g) || []) {
    const tipo = valor(bloque, 'serviceType');
    if (!/:WAN(IP|PPP)Connection:/.test(tipo)) continue;
    const control = new URL(valor(bloque, 'controlURL'), valor(xml, 'URLBase') || base);
    if (control.hostname === new URL(base).hostname) return { tipo, control: control.href };
  }
  return null;
}

class Router {
  constructor(servicio, origen) { this.servicio = servicio; this.origen = origen; }

  static async encontrar(ipLocal) {
    for (const lugar of await buscarRouter(ipLocal)) {
      try {
        const s = servicioDeSalida((await pedir(lugar)).texto, lugar);
        if (s) return new Router(s, new URL(lugar).hostname);
      } catch { /* se prueba el siguiente */ }
    }
    return null;
  }

  async accion(nombre, datos = {}) {
    const campos = Object.entries(datos).map(([k, v]) => `<${k}>${v}</${k}>`).join('');
    const cuerpo = `<?xml version="1.0"?><s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" s:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body><u:${nombre} xmlns:u="${this.servicio.tipo}">${campos}</u:${nombre}></s:Body></s:Envelope>`;
    const r = await pedir(this.servicio.control, { metodo: 'POST', cuerpo, cabeceras: { 'Content-Type': 'text/xml; charset="utf-8"', 'Content-Length': Buffer.byteLength(cuerpo), SOAPAction: `"${this.servicio.tipo}#${nombre}"` } });
    if (r.codigo !== 200) { const e = new Error(valor(r.texto, 'errorDescription') || `el router respondió ${r.codigo}`); e.codigo = Number(valor(r.texto, 'errorCode')) || r.codigo; throw e; }
    return r.texto;
  }

  async direccionFuera() { const ip = valor(await this.accion('GetExternalIPAddress'), 'NewExternalIPAddress'); return net.isIPv4(ip) ? ip : ''; }

  async puertoAbierto(protocolo, puerto, ipLocal) {
    try {
      const r = await this.accion('GetSpecificPortMappingEntry', { NewRemoteHost: '', NewExternalPort: puerto, NewProtocol: protocolo });
      return valor(r, 'NewInternalClient') === ipLocal && valor(r, 'NewEnabled') !== '0';
    } catch { return false; }
  }

  async puertosQueFaltan(ipLocal) {
    const faltan = [];
    for (const [protocolo, lista] of Object.entries(PUERTOS)) for (const p of lista) if (!await this.puertoAbierto(protocolo, p, ipLocal)) faltan.push(`${protocolo} ${p}`);
    return faltan;
  }
}

const esDominio = (t) => t.length <= 253 && /[a-z]/i.test(t) && /^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/i.test(t);
const direccionValida = (t) => net.isIPv4(t) ? claseDeSalida(t) === 'directa' : esDominio(t);

module.exports = { PUERTOS, Router, claseDeSalida, interfaces, interfazPrincipal, servicioDeSalida, direccionValida };
