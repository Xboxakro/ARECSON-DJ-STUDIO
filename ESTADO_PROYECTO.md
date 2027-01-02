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
