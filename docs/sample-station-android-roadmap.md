# ARECSON — Sample Station y hoja de ruta Android

Estado: especificación funcional; **no implica que estas funciones estén implementadas**.

## 1. ARECSON SAMPLE STATION (Windows y Linux)

La Sample Station será un módulo del mismo proceso de ARECSON DJ STUDIO, no una aplicación externa. Su objetivo es lanzar fragmentos musicales y loops encima de Deck A y Deck B sin detener ni reiniciar la mezcla.

### Ventana y presentación
- Abrir desde el menú principal y mantenerla disponible durante la mezcla.
- Presentación integrada (panel acoplable) o flotante.
- La ventana flotante será redimensionable y tendrá minimizar, maximizar/restaurar y cerrar/ocultar.
- Minimizar u ocultar la ventana **no** detendrá samples ni loops activos.
- Guardar geometría, posición y modo de presentación mediante QSettings.
- Cerrar la ventana equivale a ocultarla; detener el audio requerirá una acción explícita.

### Celdas y biblioteca
- Banco inicial de 16 pads, ampliable mediante bancos.
- Cada celda muestra nombre, color, estado (listo/reproduciendo) y duración.
- Importar archivos de audio compatibles con el motor; mostrar errores de formato o lectura sin bloquear la aplicación.
- Preescucha, asignación a pad, renombrar, borrar y cambiar de banco.
- Persistir rutas y metadatos de los bancos; avisar si un archivo fuente ha sido movido o eliminado.

### Preparación y reproducción
- Recortar puntos de inicio y final antes de asignar el sample.
- Reproducir one-shot o en loop; elegir longitud musical cuando exista BPM fiable.
- Grabar un fragmento desde la salida de mezcla o desde un deck, con selección explícita de fuente.
- Sincronización opcional al BPM maestro: cuantización de lanzamiento, ajuste de tempo sin cambiar el tono cuando sea viable y opción de reproducción libre.
- Controles independientes de volumen, mute y stop por pad; stop-all separado.
- Evitar clicks en inicio/parada mediante rampas cortas de ganancia y evitar asignaciones de memoria en el callback de audio.
- La mezcla de samples debe sumarse dentro del motor de audio antes del master limiter/salida; no crear un segundo dispositivo de audio que compita con los decks.

### Control
- Pads de ratón y pantalla, teclado configurable y MIDI Learn.
- Los pads físicos disponibles de la Party Mix Live podrán asignarse a disparos y bancos; no asumir que hay 16 pads físicos.
- El usuario podrá elegir si un pad dispara, detiene, mantiene mientras se pulsa o alterna el loop.
- MIDI OUT/LED solo se mostrará como disponible si el dispositivo y su protocolo lo soportan realmente.

### Validación obligatoria
- Dos decks reproduciendo mientras se disparan varios samples simultáneos.
- Minimizar, restaurar, redimensionar y ocultar la ventana sin cortar el audio.
- Cambiar de banco, detener un pad y stop-all sin afectar a los decks.
- Comprobar sincronía, ausencia de clicks, clipping, underruns y estabilidad prolongada.
- Probar mapeo MIDI real con Numark Party Mix Live.

## 2. Android — aplicación táctil independiente

La versión Android no necesita simular platos físicos ni replicar la superficie de la Party Mix Live. Tendrá una interfaz táctil simplificada.

### Funciones previstas
- Dos reproductores/decks táctiles, controles de transporte, CUE, loops, EQ, efectos y crossfader.
- Biblioteca para importar y organizar música local.
- Sample Station integrada con pads táctiles, bancos, recorte y disparo de samples.
- Grabación de la sesión completa (dos decks + samples + efectos + mezcla master).
- Guardar la grabación como MP3, con selector de calidad (por ejemplo 192 o 320 kbit/s), nombre y carpeta de destino.
- Indicador de tiempo y nivel de grabación, aviso de espacio insuficiente y recuperación limpia si se detiene la grabación.
- La grabación debe ejecutarse desde el bus master interno, no capturando el micrófono ni el audio del sistema.
- Permitir grabar mientras se cambia de pantalla o se bloquea la pantalla, sujeto a las restricciones de servicio en primer plano de Android.

### Arquitectura y calidad
- Mantener separados el motor de audio, la interfaz y la capa específica de cada plataforma.
- No prometer compatibilidad Android hasta probar latencia, permisos, codificación MP3, almacenamiento y ejecución en segundo plano en dispositivos reales.
- La versión Android será posterior a estabilizar y validar el motor de escritorio; no debe retrasar la corrección del MIDI y scratching de la Party Mix Live.

## 3. Orden de trabajo

1. Corregir y verificar la comunicación MIDI física ↔ software y el scratching.
2. Estabilizar reproducción, mezcla, loops y salida de audio en Windows/Linux.
3. Implementar Sample Station sobre el motor existente, sin interrumpir los decks.
4. Añadir grabación master y exportación MP3 a la futura versión Android.
5. Validar cada función con pruebas automatizadas y pruebas reales antes de darla por terminada.
