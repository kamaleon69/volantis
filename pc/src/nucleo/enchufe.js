// El enchufe Shelly que da corriente al PC. Se guarda aquí y los aparatos permitidos lo aprenden en casa,
// para encender el PC desde fuera con el servicio en la nube de Shelly. El PC nunca lo apaga.
const SERVIDOR = /^[a-z0-9-]+(\.[a-z0-9-]+)*\.shelly\.cloud(:\d{2,5})?$/;

function validar({ servidor, clave, id } = {}) {
  const s = String(servidor || '').trim().toLowerCase().replace(/^https?:\/\//, '').replace(/\/+$/, '');
  const c = String(clave || '').trim();
  const d = String(id || '').trim().toLowerCase();
  if (!SERVIDOR.test(s)) throw new Error('El servidor es el que termina en .shelly.cloud');
  if (!/^[A-Za-z0-9+/=_-]{20,400}$/.test(c)) throw new Error('Esa clave no tiene buena pinta: cópiala entera');
  if (!/^[a-z0-9]{6,32}$/.test(d)) throw new Error('El identificador son letras y números, sin espacios');
  return { servidor: s, clave: c, id: d };
}

// Pregunta a Shelly por el enchufe, sin tocarlo.
async function probar({ servidor, clave, id }, pedir = fetch) {
  let r;
  try {
    r = await pedir(`https://${servidor}/v2/devices/api/get?auth_key=${encodeURIComponent(clave)}`, {
      method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ids: [id] }), signal: AbortSignal.timeout(10000),
    });
  } catch { throw new Error('No se llega a Shelly. Revisa el servidor y la conexión.'); }
  if (r.status === 401 || r.status === 403) throw new Error('Shelly no acepta la clave');
  if (!r.ok) throw new Error(`Shelly respondió ${r.status}`);
  const [enchufe] = await r.json().catch(() => []);
  if (!enchufe) throw new Error('No hay ningún enchufe con ese identificador en tu cuenta');
  if (enchufe.online === 0) throw new Error('El enchufe está sin conexión');
}

module.exports = { validar, probar };
