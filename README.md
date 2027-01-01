# Volantis

Juega en la PS Vita a los juegos de tu propio PC, con conexión directa entre los dos. Gratis, sin cuentas y sin servidores de por medio.

*Play your own PC's games on the PS Vita over a direct connection. Interface in Spanish and English on the console, Spanish on the PC.*

**Fan-made · Unofficial version · Port by kamaleon69**

## Instalar

Descarga los dos archivos de la [última versión](https://github.com/kamaleon69/volantis/releases/latest):

1. **Volantis-PC**: ábrelo en Windows 10 u 11 y pulsa «Preparar mi PC». Instala [Sunshine](https://github.com/LizardByte/Sunshine) y lo configura.
2. **Volantis-Vita**: instala el VPK con VitaShell, pulsa «Añadir PC» y escribe en el PC el código que salga.

Después, las dos apps avisan cuando hay una versión nueva y se actualizan con un botón.

## Qué hace

- Modo Steam: tu biblioteca con la pantalla de la Steam Deck, y sus menús desde la Vita.
- Juegos de Steam, Epic y GOG, el escritorio del PC y cualquier otro programa o emulador.
- Juega en casa o fuera: encuentra el PC solo. Fuera de casa todo va cifrado.
- L y R como gatillos y panel trasero para L1, R1, L3 y R3.

## Código

- [`vita/`](vita): app de PS Vita, derivada de [Moonlight Vita](https://github.com/xyzz/vita-moonlight).
- [`pc/`](pc): app de Windows, en Electron.
- [`publicar.py`](publicar.py): prepara los archivos de una versión.

Licencia [GPL-3.0](LICENSE). Créditos en [`vita/CREDITOS.txt`](vita/CREDITOS.txt). Proyecto sin relación con HBO, George R. R. Martin, Valve ni Sony.
