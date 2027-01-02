> **AVISO — documento histórico.** Este blueprint contiene decisiones y descripciones antiguas que pueden contradecir las fotografías y las decisiones más recientes. Para la geometría y la calcomanía vigentes, la fuente de verdad es [`DECAL_MASTER_SPEC.md`](DECAL_MASTER_SPEC.md), junto con las fotos físicas indicadas allí. No implementar las secciones antiguas de huecos blancos de altavoz ni pads cuadrados si contradicen la especificación maestra.

# ARECSON DJ STUDIO — pantalla maestra

## Objetivo
Interfaz de escritorio de dos decks con jerarquía visual compacta y lectura rápida. La superficie virtual reproduce la lógica física de la Numark Party Mix Live: deck izquierdo, mixer central y deck derecho. No se colocan rótulos ni botones encima de los platos.

## Retícula de referencia
Resolución de diseño: 1920 × 1080. La interfaz debe reducirse sin perder controles en 1600 × 900 y 1366 × 768.

- Barra superior: 44 px (menús, nombre discreto, estado de MIDI/audio).
- Zona de mezcla: espacio restante, con tres columnas.
  - Deck A: 1 fracción flexible.
  - Mixer central: 260–300 px en escritorio; no más del 18 % del ancho disponible.
  - Deck B: misma anchura que Deck A.
- Biblioteca inferior: 150–190 px, redimensionable y plegable.
- Barra de estado: 22 px.

## Composición de cada deck
1. Cabecera compacta: A/B, título de pista, BPM, tonalidad, tiempo y botón abrir.
2. Waveform principal: banda horizontal dedicada, sin texto superpuesto.
3. Analizador de frecuencias y medidor: banda corta bajo waveform.
4. Superficie de plato: jog 3D/metal con aro, centro y marcador. Ninguna etiqueta o botón invade el círculo.
5. Transporte: PLAY, PAUSA, CUE, DETENER y FIJAR CUE en banda propia bajo o al lado del plato.
6. Pitch: fader y lectura numérica fuera del círculo del jog.
7. Pads y loops: bloque compacto separado, con estado LED inequívoco.

## Efectos por deck — requisito Party Mix Live
Cada deck dispone de su propio modo EFFECTS y de tres ranuras independientes:
- PAD 1: activa/desactiva el efecto asignado a FX Slot 1 del deck correspondiente.
- PAD 2: activa/desactiva FX Slot 2.
- PAD 3: activa/desactiva FX Slot 3.
- PAD 4: recorre el multiplicador/división de beats para los efectos sincronizados, desde 1/16 hasta 8 beats.
- Selector de modo PAD por deck: HOT CUE, LOOP, SAMPLER y EFFECTS. El modo seleccionado se indica claramente y no cambia el modo del otro deck.
- La interfaz muestra el nombre de cada efecto asignado, estado activo, sincronización y división rítmica.
- A y B tienen parámetros y estados separados; activar un FX en A no debe alterar B.
- Los pads deben trabajar como botones momentáneos/toggle según el comportamiento del efecto y el mapeo MIDI de la Party Mix Live. No usar cambios visuales que no correspondan a procesamiento audible real.
- Efectos iniciales previstos: Echo/Delay, Flanger y Reverb, con arquitectura preparada para sustituir o asignar otros efectos. El procesamiento debe ocurrir en el motor de audio, sin asignar efectos ficticios en la interfaz.

## Mixer central
Dos channel strips simétricos con LEVEL, HIGH, MID, LOW, FILTER, medidor y fader. En la base: master y crossfader. Potenciómetros con dial gráfico, indicador de posición y valor discreto. No comprimir el mixer hasta que las etiquetas sean ilegibles.

## Lenguaje visual
- Fondo grafito profundo; paneles con separación y bordes finos.
- Controles físicos con bisel, luz superior, sombra inferior y estado presionado.
- LED violeta/azul para estados y naranja para PLAY/alertas relevantes.
- Tipografía de interfaz compacta: 9–11 px para etiquetas, 12–14 px para valores importantes, 16 px máximo para títulos de sección.
- Iconos coherentes y reconocibles, siempre acompañados por texto cuando la función no sea obvia.
- Sin bloques planos de color como sustituto de botones físicos; sin glow permanente excesivo.

## Interacción y sincronización
Cada elemento visual corresponde a una acción real. Ratón y MIDI actualizan el mismo estado visual. La selección/estado del deck, PLAY, CUE, pads, loops y conexión MIDI se reflejan en pantalla. El scratching solo se activa con el contacto capacitivo del plato: los ticks relativos se convierten en velocidad de lectura continua y el cursor se detiene cuando cesa el giro; al soltar, vuelve al pitch normal. El aro exterior, sin contacto, aplica un pitch bend/nudge breve y nunca activa el modo scratch. Cada deck mantiene su estado de toque, velocidad y bend independiente.

## Criterios de aceptación
- Nada se solapa ni se corta en las tres resoluciones de referencia.
- Decks simétricos y mixer centrado.
- Jog despejado y de tamaño dominante.
- Textos compactos, con contraste y legibilidad.
- Botones con relieve e indicadores de estado funcionales.
- Biblioteca accesible sin tapar controles.
- Prueba MIDI con la Party Mix Live: detección, entrada, controles, jog touch, giro y liberación.
- No declarar terminado hasta probar audio, controles físicos y reinstalación de Windows.

## Nueva adaptación visual: zona de altavoces convertida en pantalla

La zona física que ocupa los altavoces en la Party Mix Live se reutiliza en la interfaz como superficie de información digital. No se dibujan altavoces ficticios ni se desplaza la geometría de los controles físicos: ese espacio se convierte en paneles de pantalla.

### Distribución superior
- Sobre los dos decks se reserva una franja de información de canciones.
- Cada lado muestra título completo, artista, BPM, tonalidad si está disponible, tiempo transcurrido/restante y estado de reproducción.
- Las formas de onda de ambos decks se muestran en la parte superior, alineadas y con progreso de reproducción sincronizado.
- La información debe poder leerse sin cubrir platos, pads ni controles.

### Pantallas en la antigua zona de altavoces
- Panel izquierdo: menú PROGRAMA, CANCIONES, MANUAL y AJUSTES; contenido contextual según la sección elegida.
- Panel derecho: visualizador de audio en directo, espectro de frecuencias, líneas de graves/medios/agudos y medidores de nivel de Deck A, Deck B y Master.
- El usuario puede cambiar el contenido sin perder el acceso a la biblioteca ni a los controles de mezcla.
- La sección MANUAL abre una guía paso a paso en español para principiantes, con explicación de controles y tutorial de primera mezcla.
- La sección PROGRAMA muestra el estado del motor, dispositivo de audio, latencia/buffer cuando esté disponible y estado MIDI/controladora.
- La sección CANCIONES ofrece acceso a la biblioteca, búsqueda, selección y carga en Deck A o Deck B.
- El espectro y los medidores son datos reales del motor de audio; no usar animaciones decorativas desconectadas de la señal.

### Principio de fidelidad
La silueta y la posición relativa de jogs, pads 2×2, transporte, pitch y mixer deben corresponder a la Party Mix Live. La zona de altavoces se transforma en pantalla, no en una reinterpretación de los controles físicos. El diseño debe mantener esta lógica a 1920×1080, 1600×900 y 1366×768.

## Fidelidad física estricta: desde la pantalla superior hasta la base

La pantalla superior ocupa únicamente la franja equivalente a la zona de altavoces/rejilla trasera de la Party Mix Live. Desde el borde inferior de esa franja hasta la base, la interfaz debe seguir el panel físico real, no una disposición DJ genérica.

Referencia obligatoria: diagrama Top Panel del manual oficial Numark Party Mix Live y guía rápida oficial de Serato. La geometría se reproduce de forma proporcional y simétrica:
- Zona superior central de mezcla: browse encoder y botones LOAD 1 / LOAD 2; main/master y headphone/cue gain en sus posiciones correspondientes.
- Centro: dos tiras de canal simétricas, con LEVEL/GAIN, HIGH EQ, LOW EQ y FILTER; no representar un MID físico porque la Party Mix Live tiene EQ de dos bandas.
- Canales: channel faders verticales en sus ubicaciones físicas; PFL/channel cue y crossfader en la zona inferior central conforme al panel superior oficial.
- Deck izquierdo y derecho: jogs grandes en sus centros físicos, con aro exterior de pitch bend/nudge y superficie capacitiva de scratch.
- En cada deck: pitch/tempo slider vertical, botones SYNC, CUE y PLAY/PAUSE, cuatro performance pads en cuadrícula 2×2, botón PAD MODE y controles auxiliares, todos en el mismo orden y lado que aparecen en el diagrama oficial.
- Mantener la simetría izquierda/derecha y las distancias relativas entre jog, pitch, pads y transporte. No desplazar los controles para acomodar la biblioteca o menús.
- No añadir botones virtuales dentro del área del plato ni superponer etiquetas en los jogs.
- Los controles extra de software (por ejemplo, MID si se conserva como función adicional) deben quedar fuera de la réplica física y claramente identificados como función de pantalla, no como mando de la Numark.

La referencia de aceptación es la imagen superior del manual oficial, no el wireframe anterior si ambos discrepan. El SVG maestro debe actualizarse para corregir cualquier diferencia y mostrar fielmente el panel inferior.

## Iluminación y feedback bidireccional de la Party Mix Live

La interfaz debe mostrar visualmente la misma acción que ocurre en la controladora física. El colorido de la Party Mix Live forma parte de la identidad visual: no reducir los controles a botones grises ni usar un único color para todos los estados.

### Respuesta visual en pantalla
- Cada control MIDI físico relevante tiene un control virtual equivalente. Al recibir su evento MIDI, el control virtual cambia inmediatamente a su estado pulsado/activo y vuelve al estado de reposo al recibir la liberación.
- PLAY, PAUSE, CUE, SYNC, pads, selección de modo, loops y efectos muestran estados diferenciados: reposo, pulsado, activo/enclavado y no disponible.
- Los pads usan una paleta viva inspirada en la controladora: rojo y rojo coral, naranja, violeta, azul y tonos claros de confirmación. El rojo debe tener presencia real en la interfaz, especialmente en estados de grabación/activación o pads asignados, sin convertir todos los estados en rojo.
- La iluminación debe tener contraste y acabado de LED físico: núcleo luminoso, halo contenido y superficie/bisel visible. No mantener todos los botones iluminados permanentemente.
- Los colores deben ser coherentes entre Deck A y Deck B, pero sus estados son independientes. El pad activo de A no ilumina el de B.

### Respuesta hacia la controladora física
- Al pulsar un control virtual, el programa intentará enviar el mensaje MIDI OUT correspondiente para actualizar el LED físico, si el modelo y su protocolo lo admiten.
- El programa debe consultar/disponer de puerto de salida MIDI y usar el mapeo documentado del dispositivo; no asumir que todos los botones tienen LED direccionable.
- No afirmar que un LED físico se ha encendido hasta recibir confirmación cuando el protocolo la proporcione. Si el dispositivo no admite MIDI OUT/LED feedback para un control, el software mantiene su propio estado visual y lo indica en el diagnóstico MIDI.
- No enviar mensajes MIDI de salida a ciegas ni reutilizar números de nota/CC de entrada sin verificar el mapa de salida, para evitar acciones inesperadas.

### Requisitos técnicos y de aceptación
- Separar explícitamente MIDI IN (controladora → software) de MIDI OUT (software → controladora), con conexión, errores y actividad mostrados en PROGRAMA/AJUSTES.
- Un único modelo de estado alimenta la interfaz y el motor; tanto ratón como MIDI actualizan ese mismo estado para evitar discrepancias.
- Al conectar/desconectar la controladora, enumerar puertos de entrada y salida por separado y permitir seleccionar el puerto de salida si existe.
- Probar físicamente cada botón y pad: pulsación, liberación, estado enclavado y cambio de modo. Verificar por separado si la controladora responde a órdenes de LED.
- No simular feedback físico que el hardware no soporte. Los estados de pantalla sí deben reflejar siempre la entrada MIDI recibida.

## Corrección prioritaria: calcomanía física completa (2027-01-01)

Este apartado prevalece sobre cualquier retícula anterior de tres columnas y sobre el wireframe antiguo. La vista principal debe representar una sola carcasa continua, vista desde arriba, basada en las fotografías reales de la Party Mix Live aportadas al repositorio (en particular IMG_20261231_195015.jpg, fotografía encendida).

### Regla de geometría
- No construir la calcomanía como tres tarjetas/paneles independientes ni como dos decks genéricos separados del mixer.
- Dibujar una única superficie exterior continua con la proporción global del controlador físico.
- Usar un sistema de coordenadas normalizado para toda la carcasa (0–100 % de ancho y alto). Todos los controles se posicionan y dimensionan respecto a esa misma superficie; al cambiar el tamaño de ventana se escala el conjunto, sin recolocar controles ni alterar sus proporciones.
- Los dos jogs permanecen en sus centros físicos izquierdo y derecho. No moverlos al centro del software ni a los extremos: cada uno conserva su centro, diámetro y separación relativos a la carcasa real.
- El mezclador permanece en la franja central entre ambos jogs. Sus dos tiras de canal son simétricas y mantienen la disposición real de LEVEL, HIGH, LOW y FILTER; no inventar un mando MID físico.
- El pitch fader se sitúa en el borde interior de cada deck, entre el jog y el mezclador central, tal como aparece en el diagrama Top Panel oficial. Pads 1–4 conservan su cuadrícula 2×2 y su posición real. SYNC, CUE y PLAY/PAUSE mantienen orden, tamaño relativo y posición de la foto.
- Browse/LOAD, master, cue/headphone, faders de canal y crossfader permanecen en el bloque central donde aparecen en la fotografía/manual. No desplazar elementos para llenar huecos.
- Ningún texto, botón o decoración puede invadir el círculo de los jogs.
- La antigua zona de altavoces se reserva como dos huecos blancos vacíos, sin rejilla, conos ni perforaciones. La pantalla de información superior puede ocupar esa franja, pero no cambia la geometría del panel inferior.
- La calcomanía no incluye logotipos Numark ni emblemas copiados. Usar únicamente identidad gráfica ARECSON original.

### Referencia de color encendida
La fotografía IMG_20261231_195015.jpg sirve como referencia de iluminación: SYNC azul, CUE rosa, PLAY verde, pads rosa/rojo y selector PAD MODE rojo. Estos colores representan el aspecto/estado de cada control, no una iluminación permanente decorativa. El estado visual debe cambiar cuando cambie la función real.

### Implementación y aceptación
- Separar la superficie gráfica de los paneles de biblioteca, waveform y herramientas. La calcomanía es una única vista escalable; los paneles de información no deben forzar cambios en la posición física de los controles.
- Sustituir tamaños fijos arbitrarios (por ejemplo, jogs y pads) por dimensiones derivadas de la geometría normalizada y del tamaño disponible, conservando límites mínimos de usabilidad.
- Antes de compilar o enseñar una captura, verificar visualmente la distribución completa contra las fotografías y el diagrama superior del manual. No presentar el wireframe antiguo como resultado.
- No marcar esta fase como terminada hasta que la carcasa, los dos jogs, todos los controles, sus proporciones y la iluminación estén revisados en conjunto.


### Calibración inicial desde la fotografía real (IMG_20261231_195015.jpg)

Se ha comprobado la fotografía encendida del controlador físico, no la captura antigua del programa. La foto está girada 90° y tiene perspectiva; por tanto, estas cifras son anclas de calibración aproximadas para orientar el trazado, no medidas de fabricación ni autorización para fijar cada botón sin contraste con el manual y las otras vistas.

Para trabajar, orientar primero la foto con la franja de altavoces arriba y la base de controles abajo. Normalizar el rectángulo exterior completo de la carcasa a X=0–100 % e Y=0–100 %:

| Referencia física | Ancla aproximada normalizada |
|---|---:|
| Franja superior de altavoces/huecos | Y=0–20 % |
| Centro del jog izquierdo | X≈29 %, Y≈45 % |
| Centro del jog derecho | X≈77 %, Y≈45 % |
| Eje del bloque mezclador | X≈53 % |
| Pitch fader de cada deck | Borde interior, junto al mezclador; vertical al lado del banco de pads |
| Bloques de pads 2×2 | Zona inferior de cada deck, debajo del jog y hacia el exterior |
| Botón PAD MODE | En una columna lateral junto a los cuatro pads; su indicador cambia con el modo |
| Transporte SYNC/CUE/PLAY | Fila horizontal inferior; mismo orden de izquierda a derecha en ambos decks |
| Browse, LOAD y mandos master/cue | En la franja central superior del mezclador |
| Channel faders y crossfader | En la zona central inferior, respetando la orientación real |

La prioridad geométrica es conservar los centros y distancias relativas: los jogs son los dos círculos dominantes y quedan separados por el bloque central; pads, transporte y pitch se ubican según el lado físico de cada deck, no según conveniencia de un layout de tarjetas. La carcasa debe dibujarse como una única superficie y escalarse proporcionalmente. La zona de altavoces se representa únicamente como dos huecos blancos vacíos, conforme a la corrección expresa del usuario.

La foto de pantalla IMG_20261231_191740.jpg NO es una referencia de geometría física: muestra una versión anterior del software y no debe usarse para copiar su distribución de controles. Las referencias físicas son las fotos IMG_20261231_195015.jpg, IMG_20261231_195030.jpg y IMG_20261231_195045.jpg, junto con el diagrama superior del manual.


### Corrección de ubicación del pitch fader (contraste con manual oficial)

Se corrige cualquier mención anterior que situara el pitch en el borde exterior: el diagrama Top Panel del manual oficial muestra cada pitch fader en el borde interior de su deck, entre el jog y el bloque central del mixer. El SVG maestro ya refleja esa ubicación. Referencia: Numark Party Mix Live User Guide v1.3, página 5 (diagrama Top Panel), y descripción del control 13 en la página siguiente.


## Rectificación obligatoria de la calcomanía física — 2027-01-01 (prevalece sobre apartados anteriores)

Esta sección sustituye cualquier indicación anterior que contradiga la reproducción física de la superficie:

- La franja superior de los altavoces NO se convierte en pantallas ni visualizadores. Se representa únicamente como dos huecos blancos vacíos, sin rejilla, cono, perforaciones ni dibujo interior. La identidad ARECSON puede ocupar el espacio central sin alterar los huecos.
- No se añaden controles que no existan en el panel físico. En particular, el mezclador de la Party Mix Live no tiene potenciómetro MID: sus controles de canal son LEVEL, HIGH EQ, LOW EQ y FILTER, además del fader de canal y el indicador de nivel.
- La superficie se dibuja como una única carcasa continua. No usar tarjetas independientes para los decks y el mezclador.
- La disposición horizontal de la superficie, de izquierda a derecha, debe mantener los dos decks en sus mitades físicas y el mezclador en el centro. Los jogs permanecen centrados en sus respectivos decks; nunca se desplazan al centro global.
- Los pitch faders quedan en los bordes interiores de los decks, entre cada jog y el mezclador central.
- Cada banco de pads conserva cuatro botones en cuadrícula 2×2 en el lado exterior de su jog. Los controles de transporte respetan sus posiciones físicas y no se agrupan como una columna de software arbitraria.
- La biblioteca, títulos de pista, BPM, formas de onda y analizadores son información del programa, no elementos impresos de la calcomanía. Deben residir en una zona de software separada y no alterar las proporciones ni la geometría de los controles físicos.
- El SVG maestro es una guía geométrica de trabajo, no prueba de fidelidad final. La aceptación exige comparar la superficie completa con las fotografías reales y el diagrama superior del manual antes de compilar o presentar una versión visual.

## Calibración del mezclador central contra el panel superior oficial — 2027-01-01

La página «Top Panel» del manual oficial de Party Mix Live es la referencia geométrica para el orden de los controles (no para copiar logotipos ni acabados de marca). Corregir cualquier wireframe o widget que contradiga esta disposición:

- BROWSE: dial único, centrado en la parte superior del mezclador.
- LOAD 1 y LOAD 2: dos botones inmediatamente debajo de BROWSE, uno a cada lado.
- MAIN GAIN y CUE GAIN: dos diales físicos independientes en la columna central; no sustituirlos por controles de software adicionales.
- LEVEL, HIGH EQ, LOW EQ y FILTER: cuatro diales por canal, distribuidos en dos columnas laterales simétricas; no apilarlos como una tira vertical genérica si eso altera la geometría del panel.
- PFL/CUE: dos botones físicos, uno por canal, situados en la zona central entre los controles de canal.
- CHANNEL VOLUME: dos faders verticales, uno por canal, en la zona interior junto a la columna central.
- CROSSFADER: un único fader horizontal en la parte inferior central.
- No dibujar VU meters de canal, medidores VU centrales, ni el control CUE MIX como si fueran mandos físicos: no aparecen como controles del panel superior del manual.
- Los controles internos de software que no existen físicamente pueden seguir funcionando fuera de la superficie física, pero no deben deformar ni contaminar la calcomanía.

La calcomanía conserva además las condiciones ya aprobadas: carcasa continua, dos jogs en sus centros físicos, pitch faders en los bordes interiores de cada deck, pads 2×2 en las zonas exteriores inferiores, botones SYNC/CUE/PLAY en el borde inferior, y dos huecos de altavoz blancos vacíos sin rejillas ni ilustraciones. Mantener el diseño de identidad ARECSON sin marcas Numark.

La referencia visual usada para validar el orden es el diagrama «Top Panel» de la página 5 del manual oficial Party Mix Live User Guide v1.3. La geometría final debe cotejarse visualmente con ese diagrama y con las fotos reales del usuario antes de compilar o presentar una versión.


### Ajuste de posición lateral de los jogs — 2027-01-01

Nueva indicación del usuario que prevalece sobre la frase anterior «centrados en sus respectivos decks»: los jogs no deben quedar centrados dentro de cada mitad de la carcasa. El jog izquierdo se alinea hacia el lateral exterior izquierdo de su deck y el jog derecho hacia el lateral exterior derecho de su deck, manteniendo el mezclador despejado en el centro. Esta alineación lateral se realiza sin desplazar los jogs al centro global ni alterar la ubicación física relativa de pads, pitch y transporte. El diámetro queda pendiente de confirmar con el usuario antes de fijar una nueva medida; conservar por ahora el tamaño adaptable y no dar por cerrada la geometría hasta revisar una nueva captura.


### Diámetro de jogs — prioridad de escala — 2027-01-01

El usuario indica que los cuatro pads cuadrados se ven visualmente demasiado grandes en comparación con los platos. Priorizar jogs de mayor diámetro: aumentar su tamaño todo lo que permita el espacio real de cada deck, manteniendo el círculo perfecto y sin invadir pitch, pads, transporte ni mixer. La referencia de tamaño deja de ser el antiguo diámetro pequeño; el nuevo sizeHint inicial es 340×340 px y mínimo 200×200 px, sujeto a validación en captura a resolución real. No fijar un máximo arbitrario si el deck dispone de espacio adicional. Los pads deben conservar sus proporciones físicas y no competir visualmente con los platos.


### Fidelidad de botones y serigrafía según foto física — 2027-01-01

La foto real IMG_20261231_195015.jpg confirma que no se deben representar los controles con una plantilla uniforme:
- Los cuatro performance pads son teclas rectangulares casi cuadradas, con marco luminoso rojo/rosa, centro oscuro y esquinas suavemente redondeadas; llevan números 1, 2, 3 y 4. No son cuatro bloques sólidos idénticos sin detalle.
- PAD MODE es un control separado, estrecho y vertical, con su icono de cuadrícula iluminado y la pequeña leyenda lateral «PAD MODE»; no es una barra horizontal ni otro pad cuadrado.
- SYNC, CUE y PLAY/PAUSE son tres teclas rectangulares horizontales, claramente distintas de los pads, con leyendas e iconos propios y estados luminosos azul, rosa y verde respectivamente.
- Los jogs son discos grandes, negros, con aro exterior plateado ancho, anillo graduado y centro/hub propio; su diámetro relativo a los pads es mucho mayor que el de la captura 707. Mantener el incremento de tamaño y priorizar el diámetro máximo que permita el deck sin invadir controles vecinos.
- Los faders de pitch tienen escala impresa larga y estrecha; no convertirlos en botones ni en controles gruesos.
- Los textos deben copiar literalmente las leyendas visibles y su ubicación/orientación: LEVEL, TREBLE, BASS, FILTER, MAIN, HEADPHONE MIX, BROWSE, LOAD 1/2, PAD MODE, HOT CUE, LOOP, SAMPLER, EFFECT, SYNC, CUE y PLAY/PAUSE, además de las marcas de canal y escala. Respetar textos verticales donde aparecen verticales y no sustituirlos por nombres genéricos inventados.
- Los mandos de EQ y filtro son potenciómetros circulares con marcas/escala alrededor; los botones PFL tienen su propia forma redonda iluminada. No aplicarles el estilo de los pads.

La fotografía del usuario es la referencia visual principal para formas, proporciones, leyendas y colores encendidos. La calcomanía ARECSON puede retirar marcas comerciales Numark, pero no debe alterar la geometría ni la serigrafía funcional de los controles físicos.


### Rectificación tras ampliar las fotografías físicas — prevalece sobre descripciones anteriores

Las fotos IMG_20261231_195030.jpg e IMG_20261231_195045.jpg muestran con más detalle el banco de pads. Rectifican la descripción anterior que llamaba vertical a la tecla PAD MODE:
- Los cuatro pads son rectángulos apaisados, no cuadrados. Mantienen marco luminoso rojo/rosa, superficie central negra y el número pequeño colocado hacia la esquina superior derecha. Deben conservarse las separaciones visibles entre teclas.
- La tecla PAD MODE es también apaisada y pequeña, con el símbolo de cuatro cuadrados iluminados. El texto «PAD MODE» está impreso en una pequeña etiqueta clara junto a la tecla, no dentro de una tecla vertical de dos líneas.
- SYNC, CUE y PLAY/PAUSE son tres teclas rectangulares mayores, alineadas en su propia fila y separadas de los pads por una línea fina. Sus leyendas/iconos son distintos: SYNC azul, CUE rosa y PLAY/PAUSE verde en la foto encendida.
- La escala del pitch es una columna de líneas finas junto al fader, con marcas «−%», «0%» y «+%»; no debe sustituirse por un control genérico sin serigrafía.
- No inventar etiquetas, abreviaturas ni orientaciones. Reproducir el texto que aparece en las fotos, respetando su posición y jerarquía. Esta rectificación prevalece sobre cualquier mención anterior a pads cuadrados o PAD MODE vertical.
