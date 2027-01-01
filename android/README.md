# Volantis para Android

Juega en el móvil a los juegos de tu PC y maneja el PC desde él. Habla con [Sunshine](https://github.com/LizardByte/Sunshine), igual que la app de la Vita.

- `app/src/main/java/volantis`: lo propio de Volantis (pantalla principal, touchpad, apodos, actualización).
- `app/src/main/java/com/limelight`: [Moonlight Android](https://github.com/moonlight-stream/moonlight-android) 12.2, commit `ac389578`, con cambios pequeños en `Game`, `ControllerHandler` y `PairingManager`.
- `app/src/main/jni/moonlight-core`: [moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c) `b9260364` y [mini-sps-patcher](https://github.com/cgutman/mini-sps-patcher) `722bb752`, copiados aquí.
- [`PROTOCOLO.md`](PROTOCOLO.md): cómo se enlazarán el PC, la Vita y el móvil. Aún no está programado.
- `arte/preparar.py`: prepara los grabados, las letras y el icono.

## Compilar

Java 21 y el SDK de Android con `platforms;android-37.0`, `build-tools;36.0.0` y `ndk;30.0.16248370`.

    ./gradlew testDebugUnitTest assembleDebug

Las pruebas dejan capturas de la pantalla principal en `app/build/capturas`.
Para publicar, `assembleRelease` con `VOLANTIS_KEYSTORE` y `VOLANTIS_KEYSTORE_PASS`. La clave de firma no está en el repositorio, y hace falta siempre la misma: con otra, Android no actualiza la app instalada.

Licencia GPL-3.0.
