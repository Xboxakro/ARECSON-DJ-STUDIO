# ARECSON DJ STUDIO

Aplicación DJ nativa de dos decks para Windows 10/11 y Linux x86_64, desarrollada en C++20 y Qt 6. El hardware objetivo es la Numark Party Mix Live.

## Funciones presentes en el desarrollo

- Dos decks de audio independientes y carga de archivos locales.
- Menú CANCIONES, biblioteca musical persistente y selección de deck.
- Reproducción, pausa, parada, CUE, búsqueda y visualización de forma de onda.
- Volumen por canal, volumen master y crossfader.
- Pitch por deck, ecualización LOW/MID/HIGH y filtro.
- Hot Cues y loops básicos (1, 2, 4 y 8 beats).
- ARECSON FX STUDIO por deck: cuatro algoritmos DSP seleccionables (Echo, Reverb, Flanger y Phaser), controles Dry/Wet y Feedback/Rate/Depth. El banco PAD MODE → EFFECT selecciona los cuatro efectos con los pads; FX4 ofrece además un acceso rápido al Phaser en el espacio adicional del deck derecho. Requiere validación auditiva con música real.
- Análisis automático de BPM por deck en segundo plano; el resultado se calcula sobre el audio cargado y puede tardar unos segundos.
- Ocho slots de samples one-shot (cuatro por deck): WAV/MP3/FLAC/AIFF, hasta 30 segundos por slot, disparo one-shot en la primera pulsación y ruteo por el canal de deck correspondiente (ganancia y crossfader).
- Entrada MIDI mediante RtMidi en Linux y WinMM en Windows.
- MIDI USB nativo: RtMidi cuando está disponible y WinMM en Windows como backend del sistema. El perfil JSON Party Mix Live/Party Mix II se carga al detectar el nombre del dispositivo, conserva los mapeos aprendidos y traduce PLAY, CUE, SYNC, jog, pitch, faders, EQ, PFL y pads. El perfil se basa en el mapping comunitario de Mixxx para Party Mix MK2 y su hilo vinculado a Party Mix Live; requiere validación con la revisión física concreta antes de dar por confirmados todos los controles.
- Selección de dispositivo MIDI, monitor de eventos y MIDI Learn con asignaciones persistentes; los cuatro mensajes de estado PAD MODE se interpretan por deck.
- Selección automática de la salida de audio Party Mix cuando el sistema la expone y no hay otra salida guardada.
- Base de motor de audio para jog con velocidad positiva/negativa y detección de toque.
- Guía de aprendizaje en español integrada.
- PARTY MODE a pantalla completa con tres haces de luz y modos CLUB, AMBIENT y STROBE; el visualizador usa el espectro calculado después del crossfader sobre la mezcla maestra.
- Paneles laterales de conexiones con sondeo de dispositivos MIDI y audio; la detección de auriculares depende de que el sistema operativo publique un nombre de dispositivo reconocible.
- Interruptor de vista previa RGB en pantalla. No controla tiras LED físicas: para ello hace falta un controlador RGB compatible.
- Logotipo propio ARECSON en el centro de ambos platos, con giro visual mientras reproduce cada deck.

## Referencia funcional

Serato DJ se utiliza como referencia de experiencia y flujo de trabajo, junto con la documentación pública de DJ. ARECSON implementa su propio código y diseño; no incorpora código propietario de Serato.

Las áreas de referencia para desarrollo son biblioteca, análisis de BPM, beatgrids, Hot Cues, loops, efectos, grabación de sesiones y representación de formas de onda.

## Estado de validación

El éxito de compilación no certifica que el programa esté terminado. El proyecto sigue en desarrollo y requiere:

- Confirmar compilación, despliegue de Qt y arranque de la aplicación Windows en CI.
- Verificar estabilidad y reproducción de audio real en Windows.
- Probar con una Numark Party Mix Live física cada botón, pad, potenciómetro, fader, encoder y sensor de toque.
- Ajustar scratching audible hacia delante y atrás, latencia y recuperación al soltar el jog.
- Verificar el MIDI OUT y LEDs si el hardware ofrece un protocolo compatible; MIDI OUT aún no está implementado.
- Verificar preescucha CUE independiente con una salida multicanal adecuada.
- Comparar la interfaz con la controladora física para certificar la correspondencia visual 1:1; la calcomanía fotográfica fiel sigue pendiente y la interfaz actual aún usa una cara vectorial.
- SYNC básico ya aplica ajuste de BPM y una fase aproximada basada en el inicio de cada archivo. No equivale todavía a un beatgrid/downbeat detectado: validar con música real y mejorar la alineación antes de considerarlo definitivo.

Las pruebas DSP cubren el núcleo de mezcla y comprueban que los cuatro algoritmos FX procesan audio finito; no sustituyen las pruebas de hardware ni las escuchas reales.

## Instalador de Windows

Se está preparando un instalador con Inno Setup. El destino previsto es `C:\\Program Files\\ARECSON DJ STUDIO`, con accesos directos y desinstalador de Windows. No se considera listo hasta superar las pruebas de arranque y empaquetado.

## Manual

La guía en español está integrada en el menú **GUÍA PARA APRENDER**. Su fuente es `docs/party-mix-live-guide.html`.

## Compilación

Consulta `native/README.md` para los requisitos y pasos de compilación en Windows y Linux Mint.

## Estado del proyecto

Desarrollo activo. No es todavía una versión estable ni una réplica 1:1 certificada de la Numark Party Mix Live.
