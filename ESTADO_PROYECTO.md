# ESTADO DEL PROYECTO — ARECSON DJ STUDIO PRO

**Rama activa:** `recovery-layout-2027-01-01`  
**Última actualización:** 2027-01-01  
**Último cambio de interfaz:** `fca250811b75fc429abb462b0c1f945dea14dc56`

## Paso actual: controles esenciales de la superficie inferior

Se han hecho visibles controles que ya existían en la interfaz Qt pero estaban ocultos por estilos transparentes o etiquetas ocultas. Se han conservado sus conexiones y lógica existentes.

### Deck A y Deck B
- Fila horizontal de cuatro pads numerados (1–4), ahora visibles e iluminados; acento cian para A y ámbar para B.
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

## Verificación pendiente
- [ ] GitHub Actions: compilación Windows.
- [ ] GitHub Actions: compilación Linux.
- [ ] Pruebas DSP.
- [ ] Revisar captura de interfaz a 1920×1080; comprobar pads, leyendas, transporte y crossfader sin recortes.
- [ ] Prueba física MIDI con Numark Party Mix Live.

## Siguientes tareas conocidas
1. Verificar y corregir la comunicación MIDI real de los botones de la Numark.
2. Continuar con los requisitos funcionales pendientes de ARECSON DJ STUDIO PRO, sin dar por terminada una función que no haya sido probada.
