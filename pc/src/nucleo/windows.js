// Lo que solo sabe hacer Windows: instalar, leer el registro, servicios y permisos de administrador.
const { execFile } = require('node:child_process');
const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

// Versión fijada y comprobada: si el archivo descargado no coincide, no se abre.
const INSTALADOR = {
  version: 'v2026.516.143833',
  url: 'https://github.com/LizardByte/Sunshine/releases/download/v2026.516.143833/Sunshine-Windows-AMD64-installer.exe',
  sha256: '25266f759e2ea974a31d9520ca8756f08ed643f250e00b170491b2fd0cfb4d17',
  tamano: 21847424,
};

const enWindows = process.platform === 'win32';

function powershell(guion, espera = 30000) {
  return new Promise((listo, fallo) => {
    const codigo = Buffer.from(`$ProgressPreference='SilentlyContinue';[Console]::OutputEncoding=[Text.Encoding]::UTF8;${guion}`, 'utf16le').toString('base64');
    execFile('powershell.exe', ['-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-EncodedCommand', codigo], { windowsHide: true, timeout: espera, maxBuffer: 8 * 1024 * 1024 }, (e, fuera, error) => {
      if (e) { const f = new Error((error || e.message).trim()); f.codigo = e.code; fallo(f); } else listo(fuera.trim());
    });
  });
}

const comillas = (t) => `'${String(t).replace(/'/g, "''")}'`;

// Windows enseña su aviso de permisos. Devuelve el código de salida; 1223 es «el usuario dijo que no».
async function comoAdministrador(programa, argumentos = [], espera = 15 * 60000) {
  const lista = argumentos.length ? `-ArgumentList ${argumentos.map(comillas).join(',')}` : '';
  const salida = await powershell(`try { $p = Start-Process -FilePath ${comillas(programa)} ${lista} -Verb RunAs -WindowStyle Hidden -Wait -PassThru -ErrorAction Stop; Write-Output $p.ExitCode } catch { Write-Output 1223 }`, espera);
  const codigo = Number(salida.split(/\s+/).pop());
  if (codigo === 1223) { const e = new Error('Has cancelado el permiso de Windows'); e.tipo = 'cancelado'; throw e; }
  return codigo;
}
const guionAdministrador = (guion) => comoAdministrador('powershell.exe', ['-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-EncodedCommand', Buffer.from(guion, 'utf16le').toString('base64')]);

function carpetaSunshine() {
  for (const base of [process.env.ProgramFiles, process.env.ProgramW6432, 'C:\\Program Files']) {
    if (base && fs.existsSync(path.join(base, 'Sunshine', 'sunshine.exe'))) return path.join(base, 'Sunshine');
  }
  return '';
}

async function descargar(destino, avisar = () => {}, { url, sha256, tamano, nombre = 'Sunshine' } = INSTALADOR) {
  const r = await fetch(url, { redirect: 'follow' });
  if (!r.ok || !r.body) throw new Error(`No se pudo descargar ${nombre} (${r.status})`);
  const resumen = crypto.createHash('sha256');
  const archivo = await fs.promises.open(destino, 'w');
  let leido = 0;
  try {
    for await (const trozo of r.body) {
      leido += trozo.length;
      if (leido > tamano) throw new Error('La descarga no es la esperada');
      resumen.update(trozo); await archivo.write(trozo); avisar(leido / tamano);
    }
  } finally { await archivo.close(); }
  if (resumen.digest('hex') !== sha256) { await fs.promises.rm(destino, { force: true }); throw new Error(`La descarga no es la original de ${nombre}, así que no se ha abierto`); }
  return destino;
}

async function instalar(carpetaTemporal, avisar) {
  await fs.promises.mkdir(carpetaTemporal, { recursive: true });
  const exe = await descargar(path.join(carpetaTemporal, 'Sunshine-instalador.exe'), avisar);
  avisar(1);
  const codigo = await comoAdministrador(exe, ['/S']);
  await fs.promises.rm(exe, { force: true }).catch(() => {});
  if (!carpetaSunshine()) throw new Error(`El instalador de Sunshine terminó sin instalar nada (código ${codigo})`);
}

const servicioCorriendo = () => powershell("(Get-Service SunshineService -ErrorAction SilentlyContinue).Status").then((t) => t === 'Running', () => false);
const arrancarServicio = () => guionAdministrador("Set-Service SunshineService -StartupType Automatic; Start-Service SunshineService");

// Para un Sunshine que ya estaba y cuya contraseña no se conoce: se pone una nueva con su propia orden.
function renovarAcceso(usuario, clave) {
  const exe = path.join(carpetaSunshine(), 'sunshine.exe');
  return guionAdministrador(`Stop-Service SunshineService -ErrorAction SilentlyContinue; Push-Location ${comillas(path.dirname(exe))}; & ${comillas(exe)} --creds ${comillas(usuario)} ${comillas(clave)}; Set-Service SunshineService -StartupType Automatic; Start-Service SunshineService`);
}

async function tiendas() {
  const guion = `
$s=(Get-ItemProperty 'HKCU:\\Software\\Valve\\Steam' -ErrorAction SilentlyContinue).SteamPath
if(-not $s){$s=(Get-ItemProperty 'HKLM:\\SOFTWARE\\WOW6432Node\\Valve\\Steam' -ErrorAction SilentlyContinue).InstallPath}
$g=@(Get-ChildItem 'HKLM:\\SOFTWARE\\WOW6432Node\\GOG.com\\Games' -ErrorAction SilentlyContinue | ForEach-Object { $p=Get-ItemProperty $_.PSPath; [ordered]@{gameID="$($p.gameID)";gameName="$($p.gameName)";exe="$($p.exe)";workingDir="$($p.workingDir)";launchParam="$($p.launchParam)";dependsOn="$($p.dependsOn)"} })
ConvertTo-Json -Depth 4 -Compress ([ordered]@{steam="$s";gog=$g})`;
  const r = JSON.parse(await powershell(guion) || '{}');
  return { steam: r.steam ? path.normalize(r.steam) : '', gog: [].concat(r.gog || []), epic: path.join(process.env.ProgramData || 'C:\\ProgramData', 'Epic', 'EpicGamesLauncher', 'Data', 'Manifests') };
}

// Deja que la Vita encienda el PC cuando está suspendido.
const permitirDespertar = (mac) => guionAdministrador(`
$a=Get-NetAdapter -Physical | Where-Object { ($_.MacAddress -replace '-','') -eq ${comillas(mac.replace(/[^0-9A-F]/gi, '').toUpperCase())} }
if(-not $a){ exit 3 }
Set-NetAdapterPowerManagement -Name $a.Name -WakeOnMagicPacket Enabled -ErrorAction SilentlyContinue
powercfg /deviceenablewake "$($a.InterfaceDescription)"
if($LASTEXITCODE -ne 0){ exit 4 }
exit 0`);

const puedeDespertar = (mac) => powershell(`
$a=Get-NetAdapter -Physical | Where-Object { ($_.MacAddress -replace '-','') -eq ${comillas(mac.replace(/[^0-9A-F]/gi, '').toUpperCase())} }
if($a -and ((powercfg /devicequery wake_armed) -contains $a.InterfaceDescription)){'si'}else{'no'}`).then((t) => t === 'si', () => false);

const tarjetas = () => powershell("(Get-CimInstance Win32_VideoController | Where-Object { $_.Name -notmatch 'Basic|Remote|Virtual' }).Name -join '|'").then((t) => t.split('|').filter(Boolean), () => []);
const puertaDeEnlace = () => powershell("(Get-NetRoute -DestinationPrefix '0.0.0.0/0' | Sort-Object RouteMetric | Select-Object -First 1).NextHop").catch(() => '');

module.exports = { INSTALADOR, enWindows, carpetaSunshine, descargar, instalar, servicioCorriendo, arrancarServicio, renovarAcceso, tiendas, permitirDespertar, puedeDespertar, tarjetas, puertaDeEnlace };
