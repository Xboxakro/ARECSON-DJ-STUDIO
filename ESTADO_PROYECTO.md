# ARECSON DJ STUDIO — Estado del proyecto

## Protección de escritorio

- La aplicación de escritorio existente (Web/Electron) permanece en sus rutas originales: `app.js`, `index.html`, `styles.css` y `electron/`.
- Los workflows existentes de Windows y Linux no se modifican.
- El trabajo Android se realiza en la rama `android-development`, separado de la rama de trabajo de escritorio.
- No se han cambiado archivos de escritorio para crear el módulo móvil.

## Nuevo módulo Android — base inicial

**Ubicación:** `/android`

**Arquitectura:** aplicación Android nativa ligera (Java + WebView) con interfaz HTML/CSS/JavaScript móvil aislada en `android/app/src/main/assets/www/`. La interfaz adapta conceptos y lógica de reproducción de la aplicación Web Audio de escritorio, pero tiene sus propios archivos y diseño de tres pestañas.

### Pestañas previstas / prototipo inicial

- **CABINA:** dos decks, visualización de forma de onda de apoyo, BPM, pitch, controles Play/Cue, pads 2×2, crossfader táctil y grabación de sesión.
- **BIBLIOTECA BPM:** selección múltiple de archivos de audio locales, listado ordenado por BPM y carga rápida a A/B.
- **ACID 303:** secuenciador táctil de 16 pasos con controles de oscilador, cutoff, resonancia y decay.

### Integración Android

- `MainActivity.java`: WebView, selector de audio del dispositivo y guardado de grabaciones en el espacio de archivos de la aplicación.
- `MidiBridge.java`: detección de dispositivos mediante `android.media.midi.MidiManager`, apertura de puertos MIDI de salida del controlador y envío de mensajes MIDI a la interfaz web.
- Audio: reproducción y procesamiento mediante Web Audio API dentro de Android System WebView. La salida física USB depende del enrutamiento del sistema Android y de la compatibilidad del teléfono/tablet.
- El proyecto Android no reutiliza ni compila el motor C++ desktop: la base verificada disponible para esta rama de escritorio es Qt/miniaudio y no se debe enlazar a Android sin un port específico. La primera fase móvil reutiliza/adapta la lógica real de la app Web Audio.

### Compilación

Workflow independiente: `.github/workflows/android.yml`

- Ejecuta Gradle 8.9 con JDK 17.
- Genera `android/app/build/outputs/apk/debug/app-debug.apk`.
- Publica el APK como artefacto `arecson-dj-studio-android-debug` durante 30 días.
- Solo se activa en cambios de `android/**`, cambios en el propio workflow o ejecución manual.
- No altera ni invoca los workflows de escritorio.

## Estado de verificación Android

**APK debug compilado correctamente por GitHub Actions en la ejecución #8** (histórico). La nueva revisión del puente MIDI y safe area está en proceso de compilación en la ejecución #17 (`9641c869312013b39922ac5dcfbf14d1d620abe8`); en este momento está en curso y todavía no ha publicado el APK.

No considerar todavía verificados:
- compilación real del APK hasta que GitHub Actions termine correctamente;
- validación física del nuevo puente MIDI y del mapeo completo de Numark Party Mix Live por USB-C OTG (la lectura dinámica y las asignaciones iniciales están implementadas, pero aún no se han contrastado con todos los controles reales);
- baja latencia y selección de salida USB en cada dispositivo Android;
- BPM automático real de la biblioteca (la lista inicial usa BPM provisional);
- grabación de mezcla final con todos los controles y fuentes;
- sincronización de ACID 303 con BPM de los decks (el secuenciador inicial usa tempo fijo de 128 BPM).

La validación física debe hacerse con la Numark, un móvil/tablet compatible con USB host/OTG y, si hace falta, un hub USB-C alimentado.


## Actualización USB Audio + MIDI para Red Magic — 2 de enero de 2027

- Añadido indicador separado de Audio USB y MIDI USB en la cabecera Android y selector de salidas USB detectadas.
- La interfaz solicita la enumeración/selección de la salida USB y consulta si el Web Audio del WebView admite `AudioContext.setSinkId`; si no está disponible, informa de que el enrutamiento depende de Android.
- El dispositivo de audio USB puede exponer canales múltiples; la detección informa del máximo de canales anunciado. La disponibilidad de 4 canales no demuestra por sí sola el ruteo independiente Master 1-2 / Cue 3-4.
- Pendiente de implementación/verificación física: ruteo independiente real de buses Master y Cue a canales 1-2 y 3-4. Web Audio `ctx.destination` del WebView no permite garantizarlo solo con `AudioManager`; requiere salida PCM nativa con selección de dispositivo y buses separados, o soporte real de `setSinkId` en el WebView.
- Pendiente de comprobar en Red Magic + Numark por USB-C OTG: permiso USB concedido, MIDI enumerado/abierto, sonido por altavoces Numark y salida de auriculares/Cue. La compilación APK se valida mediante el workflow Android independiente.


### Implementación USB de esta revisión (2 enero 2027)

- `UsbAudioRouter.java`: enumera salidas `TYPE_USB_DEVICE` y `TYPE_USB_HEADSET`, publica nombre y canales anunciados, y permite solicitar la selección de la salida USB. En Android 12+ intenta usarla como dispositivo de comunicación solo cuando Android la ofrece en esa lista.
- `UsbPermissionBridge.java`: enumera dispositivos USB OTG conectados y solicita permiso explícito mediante `UsbManager.requestPermission()`; escucha conexión/desconexión. No filtra por nombre.
- `MainActivity.java`: registra ambos puentes nativos en el WebView.
- Cabecera: estados separados `AUDIO:` y `MIDI:`, selector de salida USB y estado de permiso OTG.
- `mobile.js`: mantiene `MidiManager` para apertura MIDI; intenta `AudioContext.setSinkId` solo si el WebView lo soporta y si enumera un destino de audio USB.

**Límite técnico aún abierto:** `AudioManager.setCommunicationDevice()` no garantiza que el audio multimedia del WebView siga esa ruta en todos los fabricantes. Tampoco crea buses independientes. Por tanto no se declara terminado el ruteo Master 1-2 / Cue 3-4: para ello hace falta un motor PCM nativo con dos salidas/buses y un dispositivo USB que anuncie y acepte esos canales. No se debe mostrar “Cue 3-4 operativo” sin validación real en la Party Mix Live.

**Prueba pendiente en Red Magic:** conectar por OTG, aceptar el diálogo de permiso, comprobar que aparecen AUDIO USB y MIDI USB, abrir el MIDI y escuchar físicamente la salida Master de la Numark. La salida de auriculares/Cue requiere prueba independiente.


## Correcciones USB OTG, MIDI, audio y safe area — 2 de enero de 2027

En la rama `android-development` se han aplicado cambios dirigidos a la prueba con Red Magic + Numark Party Mix Live:

- Permiso USB: se enumeran los dispositivos conectados, se solicita permiso explícito al detectar dispositivos sin permiso y se usa `PendingIntent.FLAG_MUTABLE` en Android 12+ para que el resultado de `UsbManager` incluya el dispositivo y la concesión. Se reintenta el escaneo al volver a la actividad.
- MIDI: el puente enumera `MidiManager.getDevices()` y abre todos los puertos de entrada/salida anunciados sin filtrar por nombre de producto; gestiona conexión y desconexión.
- Audio: se enumeran salidas `TYPE_USB_DEVICE` y `TYPE_USB_HEADSET`; se intenta seleccionar la salida como dispositivo de comunicación cuando Android la ofrece y, desde WebView, usar `AudioContext.setSinkId()` si el motor lo expone. Android/WebView puede no permitir forzar audio multimedia por `setCommunicationDevice()`; el sonido por la Numark debe confirmarse físicamente y la interfaz no declara el ruteo como garantizado si `setSinkId` no está disponible.
- Safe area: se mantienen los insets nativos `WindowInsets` y se añade `viewport-fit=cover` con márgenes CSS superior e inferior para la cabecera y la navegación.

**Verificación pendiente:** compilación del APK en el workflow Android de esta rama y prueba física de MIDI y audio en el Red Magic con la Party Mix Live. La compilación correcta no demuestra por sí sola el funcionamiento de los puertos ni el ruteo de audio.
