# Volantis para PS Vita 1.1.0

Juega en la PS Vita a los juegos de tu propio PC, con conexión directa entre los dos.
Fan-made · Unofficial version · Port by kamaleon69. Derivado de Moonlight Vita 1.0.0 (GPL-3.0); ver `CREDITOS.txt`.

## Compilar

Necesitas VitaSDK y las mismas librerías que Moonlight Vita (`docs/README-Moonlight-Vita.md`). Después:

    ./makepsv --gxm --release --no-deploy

El resultado queda en `cmake-build-psv-linux-gxm/moonlight.vpk`. Pruebas: `python3 -m unittest discover -s tests`.

## Cambios sobre Moonlight Vita

- Interfaz, nombre, iconos y textos propios; datos en `ux0:data/volantis`.
- Encuentra el PC en casa o fuera por sí sola y comprueba que es el mismo PC.
- La clave del PC queda fijada al conectar; fuera de casa el vídeo, el sonido y los mandos van cifrados.
- Mandos «Acción»: L y R son los gatillos y el panel trasero hace L1, R1, L3 y R3.
- El menú de la partida abre el menú de Steam y su menú rápido, como los botones de una Steam Deck.
- Retraso y FPS en pantalla; si la conexión se corta, reintenta y vuelve al inicio.
- La búsqueda del PC se repite hasta encontrarlo.
