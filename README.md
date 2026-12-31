# ARECSON DJ STUDIO

**Arecson DJ Virtual Studio** — versión 0.2 para Linux Mint y navegadores modernos.

## Funciones implementadas
- Dos decks de audio independientes con carga de archivos locales.
- Play/pausa, Cue y memoria de punto Cue (Set Cue).
- Búsqueda por posición, tiempo transcurrido y duración.
- Loops de 4, 8 y 16 beats según el BPM introducido.
- Volumen por deck, master y crossfader.
- Pitch temporal de ±8% (cambia velocidad y tono).
- Ecualizador de tres bandas y filtro low-pass/high-pass.
- Detección MIDI Web MIDI con mapeo provisional editable en app.js.
- Interfaz adaptable y sin dependencias externas.

## Ejecutar
Abre `index.html` en Chromium/Chrome. Para acceso MIDI, usa localhost o un contexto seguro y concede permiso MIDI. También puedes usar `./launch.sh`.

## Importante
Esta aplicación mezcla archivos de audio cargados por el usuario. No controla todavía VirtualDJ ni se ha validado el mapeo físico de la Numark Party Mix Live. El mapeo MIDI es genérico/provisional. BPM se introduce manualmente; no analiza ni sincroniza automáticamente las canciones.

## Próximas fases
1. Aprender y guardar el mapeo MIDI real de la Party Mix Live.
2. Añadir biblioteca, análisis BPM, forma de onda y grabación del master.
3. Implementar integración comprobable con VirtualDJ usando su interfaz documentada.
4. Empaquetar como aplicación de escritorio para ARECSON NEXUS.
