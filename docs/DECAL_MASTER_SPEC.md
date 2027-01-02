# ARECSON DJ STUDIO PRO — Especificación maestra de la calcomanía

Fecha: 2027-01-01  
Estado: especificación de trabajo; no declarar la superficie terminada hasta validar capturas y hardware.

## Autoridad y resolución de contradicciones

Este documento consolida las decisiones visuales vigentes. En caso de contradicción, aplicar este orden:

1. Indicaciones explícitas más recientes del usuario.
2. Fotografías físicas aportadas al repositorio, especialmente `IMG_20261231_195015.jpg`, y detalles ampliados `IMG_20261231_195030.jpg` / `IMG_20261231_195045.jpg`.
3. `docs/PARTY_MIX_II_LAYOUT_REFERENCE.md` para la referencia de carcasa sin altavoces.
4. Los wireframes y blueprints antiguos son material histórico; no prevalecen sobre las fotos ni sobre esta especificación.

## Qué hardware representa cada referencia

- La Party Mix Live física del usuario es el equipo que se probará más adelante por USB/MIDI y audio.
- La Party Mix II sin altavoces integrados es la referencia para el contorno limpio de la superficie visual final.
- Las fotos de Party Mix Live se usan para cotejar forma, proporción, posición, serigrafía funcional y color de los controles. No se copian marcas, logotipos ni emblemas Numark.
- No dibujar rejillas, conos, huecos blancos ni altavoces ficticios en la superficie final.

## Carcasa y geometría

- Una sola carcasa continua, vista cenital; no tres tarjetas ni dos decks separados del mixer.
- Proporción inicial del contorno: 325,5 × 199 mm (ancho/alto ≈ 1,636), ajustada finalmente a la fotografía y a las dimensiones visibles.
- Usar un sistema de coordenadas normalizado 0–100 % para ubicar todos los elementos. La carcasa, los controles dibujados y los widgets Qt deben compartir esa misma geometría.
- Mantener simetría izquierda/derecha y el mezclador estrecho en el centro.
- Los jogs se alinean hacia los laterales exteriores de sus decks (no centrados en cada mitad), conservando el tamaño máximo que permita la geometría sin invadir controles vecinos.
- No fijar medidas definitivas de controles a partir de una captura escalada. Medir proporciones en las fotos antes de ajustar.

## Controles físicos que deben representarse

### Cada deck
- Un jog grande, perfectamente circular, negro, con aro exterior plateado ancho, anillo graduado y hub central original ARECSON.
- Pitch fader vertical en el borde interior del deck, con escala fina y marcas −%, 0%, +%.
- Banco de cuatro pads en cuadrícula 2×2, rectangulares apaisados (no cuadrados), superficie central oscura, marco luminoso rojo/rosa, esquinas suavemente redondeadas y número pequeño hacia la esquina superior derecha.
- PAD MODE es una tecla pequeña apaisada con icono de cuatro cuadrados; su leyenda clara va al lado, no dentro de una tecla vertical.
- Fila independiente de tres teclas rectangulares: SYNC, CUE y PLAY/PAUSE, en ese orden. Sus estados visuales distinguen azul, rosa y verde, respectivamente.
- No añadir botones software dentro del círculo del jog ni superponer etiquetas sobre él.

### Mezclador central
- Sección superior BROWSE con LOAD 1 y LOAD 2.
- MAIN y HEADPHONE MIX/HEADPHONE GAIN según leyenda física visible.
- Dos canales simétricos con LEVEL, TREBLE/HIGH, BASS/LOW y FILTER, respetando la serigrafía real.
- Dos faders verticales de canal.
- Dos botones PFL/CUE redondos, uno por canal.
- Un crossfader horizontal en la parte inferior central.
- No dibujar MID, VU meters físicos, CUE MIX ni otros mandos que no existan en el panel. Las funciones adicionales de software deben permanecer fuera de la calcomanía física y claramente identificadas como software.

## Lenguaje visual

- Identidad original ARECSON; ningún logo, nombre, icono ni emblema de Numark.
- Acabado de carcasa grafito/negro, controles con bisel y relieve, metales discretos y LEDs contenidos.
- No usar un brillo permanente decorativo: la iluminación representa el estado real de cada función.
- Los jogs mantienen su forma circular y transparencia fuera de su geometría; nunca rectángulos de fondo.
- Pads apaisados, no cuadrados; PAD MODE apaisado; transporte con su propio tamaño y diseño. No aplicar el mismo estilo a pads, potenciómetros, PFL y transporte.

## Interacción y honestidad funcional

- Los widgets reales Qt se dibujan/colocan encima de la superficie; no usar una fotografía plana como interfaz.
- Ratón y MIDI deben modificar un único estado de función y reflejarlo visualmente.
- Los LEDs de pantalla cambian solo cuando cambia el estado real. MIDI OUT solo se usa con protocolo y puerto verificados; no simular confirmación de LEDs físicos.
- SYNC permanece deshabilitado hasta que la sincronización real esté implementada.
- BPM indica SIN ANÁLISIS mientras no exista un resultado de análisis real.
- No atribuir al motor actividad de audio si no hay señal real.

## Problemas observados en la captura CI #725

La captura Linux de 1920×1080 del commit `6c1fb2546c8f54f04ebc9ea23c687a8ff4efeb49` confirma que la aplicación arranca y que la restauración eliminó el SVG genérico como fondo. Sin embargo, la calcomanía todavía no está aprobada:

- La carcasa aparece excesivamente ancha y baja frente a la proporción física de referencia.
- El espacio vertical entre la franja de información y la superficie física consume demasiada altura.
- Los jogs, pads, pitch y mixer están colocados como widgets funcionales, pero aún no se percibe una única superficie física con proporciones calibradas.
- La columna central y la posición relativa de los controles necesitan cotejo con las fotos, no solo ajustes estéticos.

Estos puntos son tareas pendientes, no defectos que deban ocultarse con un fondo genérico.

## Orden obligatorio de trabajo y aceptación

1. Calibrar y cerrar visualmente la carcasa única y todos los controles físicos.
2. Comparar capturas a 1920×1080, 1600×900 y 1366×768; no debe haber solapamientos, recortes ni pérdida de legibilidad.
3. Obtener validación visual del usuario.
4. Conectar y probar físicamente la Party Mix Live: MIDI IN, controles, jog touch/rotación/liberación, audio y MIDI OUT únicamente si está soportado.
5. Solo después de completar y validar esas fases, continuar con MODS, NEWS u otras ampliaciones.

No marcar esta fase como finalizada por el mero hecho de que CI compile.
