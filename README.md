# ARECSON DJ STUDIO

**Arecson DJ Virtual Studio** — primera versión funcional para Linux y navegadores modernos.

## Estado de esta versión

- Dos reproductores de audio independientes (Deck A / Deck B).
- Carga de archivos locales de audio.
- Play / pausa, Cue, reinicio y loops de 4, 8 y 16 beats aproximados.
- Volumen por deck y crossfader.
- Ganancia master y ajuste manual de BPM.
- Detección MIDI del Numark Party Mix Live y asignación básica de controles.
- Interfaz adaptable, sin dependencias externas.

> Esta versión reproduce audio por sí misma. La conexión bidireccional con VirtualDJ todavía no está implementada.

## Ejecutar en Linux Mint

1. Descarga el repositorio o abre `index.html` con Firefox o Chromium.
2. Pulsa **LOAD TRACK** en cada deck y selecciona tus archivos.
3. Para MIDI, usa Chromium, conecta la controladora y pulsa **CONNECT MIDI**.
4. Concede el permiso MIDI cuando el navegador lo solicite.

También puedes ejecutar `./launch.sh` desde una terminal.

## MIDI

La aplicación escucha mensajes MIDI Note On y Control Change. El mapeo inicial es provisional y se debe ajustar con los mensajes reales de la Party Mix Live. No sustituye todavía al mapeo nativo de VirtualDJ.

## Próximas fases

1. Afinar el mapeo real de la Party Mix Live.
2. Añadir biblioteca, búsqueda, BPM/tiempo y forma de onda real.
3. Implementar y probar integración con VirtualDJ mediante una interfaz soportada.
4. Empaquetar como aplicación de escritorio para ARECSON NEXUS.

## Licencia

Proyecto personal ARECSON.