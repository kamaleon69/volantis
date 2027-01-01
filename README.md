# Volantis

Juega en la PS Vita a los juegos de tu propio PC, con conexión directa entre los dos. Gratis, sin cuentas y sin servidores de por medio.

*Play your own PC's games on the PS Vita over a direct connection. Interface in Spanish and English on the console, Spanish on the PC.*

## Instalar

Descarga los archivos de la [última versión](https://github.com/kamaleon69/volantis/tree/versiones):

1. **Volantis-PC**: ábrelo en Windows 10 u 11 y pulsa «Preparar mi PC». Instala [Sunshine](https://github.com/LizardByte/Sunshine) y lo configura.
2. **Volantis-Vita**: instala el VPK con VitaShell, pulsa «Añadir PC» y escribe en el PC el código que salga.
3. **Volantis-Android** (opcional): instala el APK en un móvil o tableta con Android 8 o posterior para jugar y manejar el PC desde ahí.

Después, las apps se actualizan solas cuando hay una versión nueva.

## Qué hace

- Modo Steam: tu biblioteca con la pantalla de la Steam Deck, y sus menús desde la Vita.
- Juegos de Steam, Epic y GOG, el escritorio del PC y cualquier otro programa o emulador.
- Juega en casa o fuera: encuentra el PC solo. Fuera de casa todo va cifrado.
- Mandos a tu gusto: modos Clásico y Acción, o elige qué hace cada botón.
- Controla el PC desde la Vita: el táctil funciona como el touchpad de un portátil, con varios dedos.
- Ponle apodo a tu PC y a tu Vita.

## Código

- [`vita/`](vita): app de PS Vita, derivada de [Moonlight Vita](https://github.com/xyzz/vita-moonlight).
- [`pc/`](pc): app de Windows, en Electron.
- [`android/`](android): app de Android, derivada de [Moonlight Android](https://github.com/moonlight-stream/moonlight-android).
- [`publicar.py`](publicar.py): prepara los archivos de una versión.

Licencia [GPL-3.0](LICENSE). Créditos en [`vita/CREDITOS.txt`](vita/CREDITOS.txt). Proyecto sin relación con HBO, George R. R. Martin, Valve ni Sony.
