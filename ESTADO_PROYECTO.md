# ESTADO DEL PROYECTO — ARECSON DJ STUDIO PRO

**Rama activa:** `recovery-layout-2027-01-01`  
**Última actualización:** 2027-01-01  
**Último bloque funcional:** monitor MIDI en tiempo real, Pad FX momentáneos, Roll/Stutter inicial y transporte CUE.
**Último commit:** `4ddef1c5402e237bb71e423c237f0fc6d0956e82`

## Paso actual: controles esenciales de la superficie inferior

Se han hecho visibles controles que ya existían en la interfaz Qt pero estaban ocultos por estilos transparentes o etiquetas ocultas. Se han conservado sus conexiones y lógica existentes.

### Deck A y Deck B
- Cuatro pads numerados (1–4) en cuadrícula 2×2: 1 y 2 arriba; 3 y 4 abajo, con acento cian para A y ámbar para B.
- Selector PAD MODE conservado al lado de la cuadrícula, sin alterar sus conexiones.
- Selector **PAD MODE** visible junto al banco de pads.
- Fila inferior de transporte visible: **SYNC**, **CUE** y **PLAY/PAUSE**.
- Se mantienen los callbacks de Hot Cue, cambio de modo, SYNC, retorno al punto CUE y reproducción/pausa.

### Mezclador central
- Leyendas visibles sobre las perillas de canal: **GAIN**, **TREBLE**, **BASS** y **FILTER**.
- Leyenda **BROWSE** visible sobre el control central.
- Etiqueta y control horizontal **CROSSFADER** visibles, con pista y mando legibles.

### Alcance y protección
- Cambio limitado a visibilidad, leyendas y estilo Qt/QSS de los controles solicitados.
- No se ha sustituido ni duplicado la lógica de audio, MIDI, EQ, filtro, cue, transporte o crossfader.
- Se conservan las rutas de salida de audio ya operativas.
- No se declara validada la comunicación física con la Numark Party Mix Live: requiere prueba con la controladora conectada.
- No se declara terminado el paso hasta que CI compile y pruebe la aplicación en Windows y Linux y se revise la captura real de interfaz para comprobar que nada queda cortado o solapado.

## Ajustes visuales de esta revisión
- Cuadrícula de pads 2×2 en ambos decks, manteniendo el orden 1–2 / 3–4 y el selector PAD MODE lateral.
- Barra ARECSON visible encima de las dos formas de onda paralelas.
- Reducidos márgenes y alturas de las líneas de tiempo y del jog para priorizar la visibilidad completa de DECK A y DECK B en 1920×1080.
- Altura mínima del panel de control flexibilizada y controles de transporte compactados para evitar recortes inferiores.

## Bloque funcional: Pad Modes, transporte y diagnóstico MIDI

### Modos de Pad
- **CUE / Hot Cue:** conserva los cuatro puntos Hot Cue por deck y el disparo desde los pads.
- **LOOP:** pads 1–4 activan bucles de 1, 2, 4 y 8 beats; el acceso a 1/4 beat sigue disponible en los controles de loop.
- **SAMPLER:** cuatro slots por deck, con carga de archivos y disparo sobre la mezcla sin detener la reproducción.
- **EFFECT:** los pads son momentáneos (DSP activo mientras se mantienen pulsados): Echo, Reverb, Flanger y Roll/Stutter.
- **Roll/Stutter:** añadido un modo DSP de repetición de 1/4 beat con retardo nominal de 125 ms (referencia 120 BPM). La sincronización exacta del tamaño del roll al BPM detectado de cada pista queda pendiente de calibración.

### Transporte
- **SYNC:** se conserva la igualación de tempo y el alineamiento de fase usando BPM y beat offset analizados.
- **CUE:** al estar pausado fija el punto Cue y activa preescucha mientras se mantiene pulsado; al estar reproduciendo vuelve al punto Cue.
- **PLAY/PAUSE:** mantiene el control de reproducción existente y la indicación visual sincronizada.

### Monitor MIDI en tiempo real
- Añadido en **AJUSTES MIDI Y AUDIO** un monitor de solo lectura con hora, canal MIDI, tipo de mensaje, número de nota/CC, valor y byte de estado.
- Registra mensajes entrantes sin asumir números de nota/CC de la Numark.
- Incluye botón para limpiar el registro y conserva el aprendizaje MIDI existente.

### Límites de validación
- El monitor permite recopilar el mapa real de la Party Mix Live; el mapeo bidireccional definitivo no se fijará hasta recibir y verificar el registro físico del usuario.
- El envío de LED MIDI depende de los mensajes de salida que la controladora acepte; requiere prueba física.
- El Roll/Stutter usa por ahora un cuarto de beat nominal a 120 BPM; falta enlazar su longitud al BPM del deck para sincronía exacta.
- El CUE momentáneo y los Pad FX deben comprobarse con pulsación y liberación MIDI reales, además de ratón.

## Verificación pendiente
- [ ] GitHub Actions: compilación Windows.
- [ ] GitHub Actions: compilación Linux.
- [ ] Pruebas DSP (incluido Roll/Stutter y liberación de Pad FX).
- [ ] Revisar captura de interfaz a 1920×1080; comprobar barra ARECSON, ambas formas de onda completas, pads 2×2, transporte y crossfader sin recortes.
- [ ] Prueba física MIDI con Numark Party Mix Live: recopilar eventos de todos los controles, fijar mapa bidireccional y validar LEDs.

## Siguientes tareas conocidas
1. Verificar y corregir la comunicación MIDI real de los botones de la Numark.
2. Continuar con los requisitos funcionales pendientes de ARECSON DJ STUDIO PRO, sin dar por terminada una función que no haya sido probada.


## Ajuste de distribución 1920×1080 — 2027-01-01
- Limitado el ancho máximo de la biblioteca lateral a 540 px (aprox. 28% de 1920 px) y solicitado un ancho inicial de 500 px para dar más espacio al área de mezcla.
- Añadido margen superior/inferior y altura mínima de 226 px al carril superior de formas de onda para que la marca y las dos pistas (DECK A y DECK B) dispongan de espacio vertical completo.
- Reducida ligeramente la altura máxima de cada visor de onda a 78 px, conservando su altura mínima y su procesamiento.
- No se han cambiado la cuadrícula 2×2 de pads, los controles centrales ni la lógica de audio/MIDI.
- Pendiente: ejecutar CI Windows/Linux y revisar una nueva captura real a 1920×1080 para confirmar que no hay recortes y que FX 4 queda separado del borde derecho.


## Layout de tres columnas — 2027-01-01
- Biblioteca separada en una columna izquierda compacta (objetivo 340 px; límite 360 px), mostrando directamente el panel de música.
- Herramientas reubicadas a una columna derecha independiente (objetivo 340 px; límite 360 px), manteniendo las pestañas de LOOPS, PUERTOS, FX, SAMPLES y LUCES y añadiendo VOICE FX.
- La zona central conserva el carril superior con ambas formas de onda y el área de controladora; objetivo aproximado de 64% del ancho útil a 1920×1080.
- Añadido panel VOICE FX compacto con selección de entrada, estado, medidor real, MIC ON, nivel, echo, reverb y carácter CLEAN/RADIO/DISTORTION/ROBOT conectados a los parámetros existentes del motor.
- Pitch/Formant y filtro vocal dedicado requieren ampliar el DSP del micrófono y quedan pendientes; no se muestran como controles ficticios.
- Roll/Stutter continúa con periodo nominal de 1/4 beat a 120 BPM; sincronización dinámica al BPM real queda pendiente. Los controles de auto-loop existentes (1/4, 1/2, 1, 2, 4 y 8 beats) se conservan.
- Sin cambios en pads 2×2, jog wheels, faders, FX 4, controles centrales ni rutas de salida de audio.
- Pendiente de validación: CI Windows/Linux y captura nueva a 1920×1080 para confirmar proporciones y ausencia de recortes horizontales/verticales.
