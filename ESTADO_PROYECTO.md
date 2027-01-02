# ESTADO DEL PROYECTO — ARECSON DJ STUDIO PRO

**Rama activa:** `recovery-layout-2027-01-01`  
**Última actualización:** 2027-01-01  
**Último bloque funcional:** Roll/Stutter con temporización dinámica por deck, filtro vocal dedicado y transporte CUE; Pitch/Formant avanzado sigue pendiente.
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
- **Roll/Stutter:** selector 1/8, 1/4, 1/2 y 1 beat, con 1/4 por defecto. El retardo se calcula por deck desde BPM efectivo = BPM detectado × ratio del pitch fader; beatMs = 60000 / BPM efectivo y la subdivisión escala ese periodo. BPM ausente/no válido usa 120 BPM; BPM efectivo se limita a 30–300. El retardo se interpola y suaviza dentro del DSP; el buffer admite hasta 1 beat a 30 BPM.

### Transporte
- **SYNC:** se conserva la igualación de tempo y el alineamiento de fase usando BPM y beat offset analizados.
- **CUE:** al estar pausado fija el punto Cue y activa preescucha mientras se mantiene pulsado; al estar reproduciendo vuelve al punto Cue.
- **PLAY/PAUSE:** mantiene el control de reproducción existente y la indicación visual sincronizada.

### Monitor MIDI en tiempo real
- Añadido en **AJUSTES MIDI Y AUDIO** un monitor de solo lectura con hora, canal MIDI, tipo de mensaje, número de nota/CC, valor y byte de estado.
- Registra mensajes entrantes sin asumir números de nota/CC de la Numark.
- Incluye botones COPIAR LOG MIDI y LIMPIAR MONITOR. COPIAR LOG MIDI copia al portapapeles todas las líneas recibidas desde la última limpieza; el monitor ya no limita el historial a 500 bloques. Se conserva el aprendizaje MIDI existente.

### Límites de validación
- El monitor permite recopilar el mapa real de la Party Mix Live; el mapeo bidireccional definitivo no se fijará hasta recibir y verificar el registro físico del usuario.
- El envío de LED MIDI depende de los mensajes de salida que la controladora acepte; requiere prueba física.
- La selección de subdivisión del Roll se aplica a ambos decks y el periodo se calcula individualmente según el BPM efectivo de cada uno.
- El CUE momentáneo y los Pad FX deben comprobarse con pulsación y liberación MIDI reales, además de ratón.

## Verificación pendiente
- [ ] GitHub Actions: compilación Windows.
- [ ] GitHub Actions: compilación Linux.
- [ ] Pruebas DSP con audio real: seguimiento de BPM/pitch en Roll, ausencia de clics al variar pitch/filtro y liberación de Pad FX.
- [ ] Implementar y validar Pitch/Formant independiente con un procesador adecuado y medir latencia real.
- [ ] Probar las cuatro subdivisiones Roll con distintos BPM y pitch fader; verificar transición sin clics.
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
- Panel VOICE FX con selección de entrada, estado, medidor, MIC ON, nivel, echo, reverb y carácter CLEAN/RADIO/DISTORTION/ROBOT. Añadidos modos de filtro vocal OFF / paso alto / paso banda / paso bajo, con estados de filtro continuos y transición suavizada.
- Pitch/Formant independiente sigue pendiente: requiere un algoritmo real de pitch-shifting con preservación/desplazamiento de envolvente formántica y evaluación de latencia. No se ha añadido un control ficticio ni se declara implementado.
- Roll/Stutter usa ahora 1/4 beat dinámico por deck, con fallback 120 BPM y suavizado de retardo. Los controles de auto-loop existentes (1/4, 1/2, 1, 2, 4 y 8 beats) se conservan.
- Sin cambios en pads 2×2, jog wheels, faders, FX 4, controles centrales ni rutas de salida de audio.
- Pendiente de validación: CI Windows/Linux y captura nueva a 1920×1080 para confirmar proporciones y ausencia de recortes horizontales/verticales.


## DSP dinámico, filtro vocal y preparación de captura MIDI — 2027-01-01
- Roll/Stutter: eliminado el tap fijo de 6000 frames (125 ms). Cada deck publica al mixer un retardo de 1/4 beat calculado con `BPM_efectivo = BPM_detectado × pitchRatio`; `beatMs = 60000 / BPM_efectivo`; `quarterBeatFrames = beatMs × 0.25 × 48`. BPM ausente o inválido usa 120 BPM; se protege el rango efectivo 30–300 BPM.
- El retardo del Roll se interpola y se suaviza por muestra en el DSP, sin locks ni asignaciones en el callback.
- VOICE FX: añadidos filtro vocal OFF, high-pass, band-pass y low-pass. El DSP mantiene los estados de filtro y suaviza el cambio de modo para evitar discontinuidades abruptas.
- No se ha implementado todavía Pitch/Formant independiente: no se sustituye por un filtro de tono ni por una variación de velocidad. Falta integrar un algoritmo de pitch-shifting/formant preservation apropiado y medir su latencia.
- Selector Roll añadido en LOOPS: 1/8, 1/4, 1/2 y 1 beat; 1/4 predeterminado. Multiplicadores respecto al periodo de 1/4: 0.5, 1, 2 y 4. La memoria de delay se amplió para cubrir hasta un beat a 30 BPM.
- Monitor MIDI: el límite de 500 bloques se eliminó para conservar el registro completo de la sesión. COPIAR LOG MIDI copia el contenido completo del monitor al portapapeles; LIMPIAR MONITOR inicia una nueva captura.
- El registro incluye cada mensaje MIDI recibido por la entrada seleccionada, con hora, canal, tipo, dato y valor; aún falta que el usuario conecte la Party Mix Live y genere el registro real.
- Sin cambios intencionados en las rutas de salida de audio. No se declara validación auditiva ni prueba física MIDI.


## Preparación de captura MIDI y subdivisiones Roll — 2027-01-01
- Añadido selector en la pestaña LOOPS: 1/8, 1/4, 1/2 y 1 beat; valor inicial 1/4. Multiplicadores aplicados al periodo base de cuarto de beat: 0.5×, 1×, 2× y 4×.
- La selección se almacena como parámetro atómico y se aplica por separado a Deck A y Deck B con el BPM efectivo (BPM analizado × pitch ratio). El suavizado de retardo por muestra se mantiene en AudioMixerCore.
- Ampliado el historial DSP de delay a 96.000 frames para permitir un beat completo a 30 BPM sin recortar el periodo solicitado.
- Monitor MIDI: historial sin límite artificial de 500 bloques; botón COPIAR LOG MIDI copia todos los mensajes actualmente visibles al portapapeles; LIMPIAR MONITOR vacía el registro para iniciar una captura nueva.
- La captura depende de la entrada MIDI seleccionada. No se ha fabricado ni supuesto ningún evento: la prueba real de botones, faders, jogs y pads queda para cuando el usuario conecte y manipule la Numark Party Mix Live.
- Pendiente: CI Windows/Linux de esta revisión y verificación de compilación limpia. Después, conectar la controladora, seleccionar su entrada MIDI, pulsar y mover todos los controles, copiar el log y compartirlo para fijar el mapa real.


## Captura de micrófono independiente y corrección de FX Echo — 2027-01-01
- VOICE FX permite elegir un dispositivo de captura independiente del dispositivo Master de reproducción; se mantiene la salida principal (por ejemplo, Numark Party Mix Live) sin cambiar su ruta.
- Captura estéreo de dos canales desde la interfaz seleccionada y selector de reducción mono: In 1, In 2 o mezcla 1+2.
- El callback convierte la selección a mono y actualiza el medidor de pico de entrada en tiempo real antes de activar MIC ON; la monitorización no depende de activar los efectos.
- FX 1 (Echo) usa una toma de retardo de 250 ms en vez de leer la misma posición del buffer circular, que no producía eco audible dentro de la ventana habitual de prueba. Se garantiza un Wet mínimo del 50% al activar Echo.
- El test DSP mantiene una mezcla Wet explícita y compara energía de diferencia contra la señal seca. Pendiente de CI Windows/Linux y prueba física con micrófono conectado a In 1 e In 2 de Komplete Audio 6.


## Secuenciador ácido TB-303 y VOICE FX en columna derecha — 2027-01-02
- Sustituida la antigua página LOOPS por un secuenciador ácido de 16 pasos con mini piano-roll: clic para crear notas, arrastre para moverlas entre pasos y tonos, y extensión horizontal hasta cuatro pasos para generar Slide/portamento.
- Nuevo motor DSP dedicado AcidSynthCore: oscilador Sawtooth/Square, filtro resonante de cuatro etapas con realimentación, envolvente/Env Mod, Decay y Drive. El audio se suma al bus Master dentro del callback en tiempo real, sin abrir otra salida ni modificar las rutas de reproducción existentes.
- Transporte PLAY/STOP independiente y nivel MASTER LEVEL del sintetizador; tempo ligado automáticamente al BPM detectado multiplicado por el pitch ratio del deck activo. Si el deck activo se pausa, se selecciona el otro deck si sigue reproduciendo; si no hay BPM analizado se usa 120 BPM de referencia.
- VOICE FX se conserva en la parte inferior del mismo panel vertical: dispositivo de captura independiente, selector In 1 / In 2 / Mix 1+2 mono, medidor, MIC ON, Echo, Reverb y filtros vocales. No se ha eliminado ni sustituido su procesamiento.
- Se conserva el selector de subdivisión Roll/Stutter en el nuevo panel; no se han cambiado la biblioteca izquierda, el controlador Numark central, las dos formas de onda ni las demás pestañas del dock.
- Añadidas pruebas DSP de salida no silenciosa/finita y diferenciación Saw/Square para el nuevo sintetizador ácido, junto con los tests existentes de AudioMixerCore.
- Estado de validación: pendiente de GitHub Actions Windows/Linux. No declarar compilación ni tests aprobados hasta ver el resultado del workflow. Prueba auditiva y de sincronización con la Numark Party Mix Live queda pendiente de ejecución física.


## Biblioteca de música asíncrona y descargas Archive.org — 2027-01-02
- La acción principal AÑADIR CARPETA selecciona una raíz y recorre recursivamente sus subdirectorios en un trabajador de QThreadPool. Solo se importan MP3, WAV, FLAC y OGG; cada archivo conserva una sección basada en su subcarpeta relativa. Se mantiene la importación individual de archivos.
- El análisis de BPM utiliza AudioEngine::analyzeTrackBpmFile sobre el audio real en un hilo de trabajo, nunca en el callback de audio. Los temas pendientes muestran ANALIZANDO; si no se obtiene BPM válido (60–200), se muestra SIN BPM, sin valor predeterminado ficticio.
- Cada fila compacta muestra banda lateral por rangos: azul <120, verde 120–127, naranja 128–134 y rojo >134 BPM; BPM visible a una decimal, nombre elidido y accesos directos A/B. Hay ordenación por BPM/Color/Nombre y filtro por sección.
- La caché biblioteca_cache.json se guarda en AppLocalDataLocation con ruta, sección, BPM, tamaño y fecha de modificación. Solo reutiliza un análisis si el archivo no ha cambiado; la escritura se hace de forma atómica con QSaveFile.
- El buscador usa la API pública avanzada de Internet Archive y el endpoint de metadatos. La descarga directa no abre navegador; solo admite elementos cuya metadata declare dominio público o licencias CC BY/CC BY-SA, selecciona formatos MP3/WAV/FLAC/OGG y limita el archivo a 150 MB. Los datos se guardan bajo Music/Descargas_IA y se incorporan a esa sección.
- Las peticiones HTTP son asíncronas con QNetworkAccessManager y la escritura final se delega a QThreadPool. La nueva dependencia Qt6::Network queda enlazada en CMake. El procesamiento de audio en tiempo real no usa red, disco, JSON, locks de biblioteca ni espera de workers.
- Validación: pendiente de GitHub Actions Windows/Linux. No considerar implementado/terminado hasta compilar y pasar los tests existentes. La comprobación de latencia requiere además prueba de reproducción/mezcla prolongada en hardware real.


## Integración en el flujo principal — 2027-01-02

- La aplicación de escritorio objetivo para la interfaz profesional es la implementación nativa Qt/C++ de `native/`, no el prototipo Electron 0.3.0 de dos paneles.
- El workflow `Build ARECSON DJ STUDIO` se prepara para compilar la aplicación Qt en Windows y Linux, ejecutar las pruebas DSP y generar el instalador Windows con Inno Setup.
- La compilación Linux captura la ventana real de la aplicación a 1920×1080 como artefacto de CI para revisar la distribución.
- La interfaz nativa mantiene biblioteca a la izquierda, superficie completa de Party Mix Live en el centro y herramientas ACID 303 / VOICE FX a la derecha; las dos formas de onda profesionales se sitúan en la franja superior.
- `AJUSTES MIDI Y AUDIO` incluye conexión/selección de puertos, monitor de mensajes, aprendizaje MIDI y `COPIAR LOG MIDI`.
- La detección y apertura automática de la entrada Numark/Party Mix se conserva. No se autoaplican códigos MIDI comunitarios o de Party Mix MKII: el archivo JSON es solo referencia y los códigos definitivos deben proceder de capturas físicas verificadas. El código Android disponible implementa recepción USB MIDI genérica, pero no contiene una tabla de asignaciones físicas confirmadas.
- No se declara validada la comunicación física bidireccional ni la retroalimentación LED hasta probar la controladora real.
- Pendiente tras integrar en `main`: ejecutar el workflow, comprobar que Windows genera el instalador con el binario nativo Qt, revisar captura real 1920×1080 y validar los controles físicos MIDI.


## Corrección de compilación y ajuste de pantalla — 2027-01-02
- Run #1075: Windows y Linux fallaban durante la compilación de `MainWindow.cpp`; ambos reportaban la captura ausente de `updateLibraryContent` en `applyLibraryFilter` y la llamada a `addLibraryPath` mutable desde lambdas const.
- Corregidas ambas lambdas: captura explícita de `updateLibraryContent` y eliminación de `mutable` innecesario en `addLibraryPath`.
- La ventana toma el área disponible real de la pantalla primaria (Qt, coordenadas lógicas DPI-aware), limitada por el tamaño inicial y sin imponer una altura fija de ventana. Se reduce el mínimo vertical para equipos con barra de tareas y escalado.
- Se compactan márgenes, carril de ondas y área informativa; jog, pitch y faders permiten reducir su altura. La superficie central conserva su distribución y PAD MODE amplía su ancho para mostrar el texto completo.
- AJUSTES MIDI Y AUDIO: el monitor permanece conectado a los eventos MIDI entrantes; COPIAR LOG MIDI queda explícitamente habilitado. El panel se aloja en un área desplazable para que monitor, copiar/limpiar y aprendizaje MIDI sean accesibles en pantallas bajas.
- Validación pendiente de este commit: workflow Native C++ build and packages (compilación, tests DSP, captura UI e instaladores Windows/Linux). No se declara resuelto el recorte hasta revisar la captura generada por CI; la captura MIDI física requiere conectar y probar la Numark Party Mix Live.


## Corrección de arranque Windows y audio sin hardware — 2027-01-02
- Diagnóstico del run #1076: Windows compiló y pasó los tests DSP; el proceso terminó en el smoke test con código `-1073741571` (STATUS_STACK_OVERFLOW). El test ya usaba Qt `offscreen`, por lo que no era una simple ausencia de plataforma gráfica.
- Causa estructural localizada: `AudioMixerCore` contenía en línea los buffers de retardo de ambos decks (aprox. 1,5 MiB), dentro de `MainWindow` en la pila. Superaba el tamaño de pila predeterminado de Windows al construir la ventana.
- Corrección: buffers DSP grandes asignados en heap; el procesamiento y el tamaño/duración de los buffers no cambian.
- Audio: `ARECSON_HEADLESS_AUDIO=1` fuerza el backend nulo de miniaudio para CI. En ejecución normal, si no hay salida física enumerada o falla la inicialización del backend del sistema, se intenta el backend nulo silencioso para que la interfaz pueda abrir sin cerrar por error.
- Workflow Windows: smoke test con ventana normal, audio nulo y captura PNG de escritorio; la captura se publica como artefacto. El empaquetado Windows continúa condicionado a que el smoke test pase.
- Estado: cambios preparados para CI; no declarar Windows/Linux ni instaladores validados hasta que el nuevo run termine y sus artefactos estén disponibles. La prueba física con Numark/Komplete Audio 6 sigue pendiente.


## Corrección de proporciones y mixer central — 2027-01-02
- Se compactó el carril superior de información y formas de onda: panel multifunción 64–78 px, marca 20 px, ondas 36–42 px y márgenes internos reducidos. Se mantienen los dos decks, colores y datos en tiempo real.
- Se eliminó el límite artificial de 500 px de la superficie de controladora para que el área inferior pueda aprovechar la altura disponible de la ventana.
- Los ocho knobs del mixer siguen siendo los controles conectados existentes (GAIN/LEVEL, TREBLE/HIGH, BASS/LOW y FILTER por canal). Se fijó un tamaño compacto uniforme de 36×36 px, etiquetas centradas de 12 px y separación vertical de 6 px entre celdas y 3 px entre etiqueta/perilla para evitar solapamientos.
- No se modificaron callbacks, valores, asignaciones MIDI, DSP, rutas de audio, jogs, faders, pads ni transporte.
- Esta revisión está aplicada en la rama `fix-main-layout-2027-01-02`; compilación Windows/Linux y captura real de interfaz aún pendientes de CI.
