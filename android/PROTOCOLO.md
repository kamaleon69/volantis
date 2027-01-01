# Enlace entre los tres aparatos

Propuesta acordada, sin programar. Irá en la versión siguiente a la 1.2.0.

## Reglas

- Solo dos aparatos conectados a la vez. Nunca tres.
- Si un tercero quiere entrar, el aviso sale en los dos conectados. Vale la primera respuesta.
  - **Aceptar**: se corta la conexión y entra el nuevo.
  - **Ahora no**: ese aparato no puede volver a pedirlo en 30 minutos.
  - Sin respuesta en 60 segundos: no entra, pero puede volver a pedirlo.
- Reparte los turnos el aparato controlado. Así funciona también con el PC apagado.

## Transporte

HTTP con JSON en el puerto TCP 47800, solo en la red de casa.

Los aparatos enlazados comparten una **clave común** de 32 bytes al azar, creada por el PC.

`GET /v1/hola` no va firmada. Responde `{"v":1,"id","apodo","clase":"pc|vita|movil","ocupado","reto"}`. El reto son 16 bytes al azar, sirve una vez y caduca a los 30 segundos.

Las demás llevan `X-Volantis: <id>:<reto>:<firma>`, con

    firma = HMAC-SHA256(clave, reto \n método \n ruta \n SHA-256(cuerpo))

La respuesta lleva `X-Volantis: HMAC-SHA256(clave, "r" \n reto \n SHA-256(cuerpo))`, para saber que contesta quien debe. No se usan relojes: el de la Vita puede estar mal.

## Peticiones

| Petición | Quién la hace | Para qué |
|---|---|---|
| `POST /v1/pedir` `{"id","apodo","clase"}` | el que quiere entrar, cada 2 s mientras espera | `libre`, `esperando`, `aceptado`, `rechazado` con `segundos`, u `ocupado` con `reparte: {"id","ip"}` |
| `GET /v1/estado` | el conectado, cada 3 s | `{"sigue":true,"aviso":{"pedido","apodo","clase","segundos"}}` |
| `POST /v1/respuesta` `{"pedido","acepta"}` | el conectado | contestar al aviso |
| `POST /v1/fin` | el conectado | dejar libre el turno |

Si el conectado deja de preguntar durante 15 segundos, el turno queda libre.

## Instalar y enlazar

- El QR del PC es `http://<IP del PC>:47800/#<datos>`. Los datos, con la clave, van tras `#`: el navegador no los envía por la red.
- Esa página la sirve el PC, con el APK y un botón «Enlazar» que abre la app con `volantis://enlazar#<datos>`.
- El PIN de Sunshine lo calculan los dos con la clave y un reto, así que nadie lo escribe ni viaja por la red.
- La Vita no lee bien un QR: recibe la clave del PC justo después de emparejarse con el PIN. Falta decidir cómo protegerla en ese paso, porque un PIN de cuatro cifras no basta para cifrarla.
