# ARECSON DJ STUDIO

**Software DJ de escritorio nativo para Windows 10/11 y Linux de 64 bits.**

ARECSON DJ STUDIO es un proyecto de software DJ de dos decks, desarrollado en C++20 y Qt 6. Está pensado para mezclar archivos de audio locales y aprender/controlar funciones mediante MIDI, con especial atención a la Numark Party Mix Live.

> **Descargas disponibles:** hay paquetes de prueba para Windows x64 y Linux x86_64 generados automáticamente. Consulta la sección [Descargar e instalar](#descargar-e-instalar).

## Qué puedes hacer

- Cargar una canción local en cada uno de los dos decks.
- Reproducir, pausar y detener cada deck de forma independiente.
- Marcar y recuperar el punto CUE, y buscar dentro de la pista.
- Ajustar el pitch de cada deck (±8 %).
- Controlar volumen de cada canal, volumen master y crossfader.
- Ajustar ecualización de graves, medios y agudos, y filtro por deck.
- Asignar controles MIDI mediante MIDI Learn y conservar las asignaciones.
- Usar cuatro hot cues por deck (ocho en total).
- Seleccionar el dispositivo de salida de audio disponible.
- Usar la preescucha CUE por auriculares cuando el sistema y la interfaz de audio ofrecen una salida multicanal adecuada.

## Descargar e instalar

Abre la página de [GitHub Actions — compilaciones](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/actions/workflows/native-build.yml) y entra en la última ejecución completada correctamente. Baja hasta **Artifacts**:

| Paquete | Para quién | Qué contiene |
|---|---|---|
| `arecson-dj-studio-windows-x64` | Windows 10/11 de 64 bits | ZIP con la aplicación `arecson-dj.exe` y las bibliotecas Qt necesarias. |
| `arecson-dj-studio-linux-x86_64` | Linux de 64 bits, como Linux Mint | Paquete DEB instalable y archivo TAR.GZ con la aplicación. |

### Windows 10/11

1. Descarga `arecson-dj-studio-windows-x64`.
2. Extrae el ZIP en una carpeta.
3. Ejecuta `arecson-dj.exe`.

### Linux Mint / Debian / Ubuntu

1. Descarga `arecson-dj-studio-linux-x86_64`.
2. Extrae el archivo descargado.
3. Instala el archivo `.deb` incluido, por ejemplo con doble clic o con `sudo apt install ./nombre-del-paquete.deb`.

**Aviso sobre los artefactos:** GitHub Actions conserva estos paquetes durante 30 días. Son compilaciones de prueba, no instaladores firmados ni versiones estables. Si el enlace de una ejecución ha caducado, descarga el artefacto de la ejecución correcta más reciente.

## Compatibilidad y estado

- Windows x64 y Linux x86_64: compilación automatizada y pruebas del núcleo DSP superadas en CI.
- Numark Party Mix Live: objetivo de compatibilidad, pero todavía falta validar el mapeo y el comportamiento con la controladora física.
- Scratch auténtico con el jog, feedback LED y sincronización automática por BPM: no deben considerarse funciones terminadas.
- La preescucha independiente depende de que el sistema operativo y la interfaz de audio expongan salidas suficientes; en estéreo convencional no hay CUE independiente.

Una compilación correcta no sustituye las pruebas con hardware real. Este proyecto está en desarrollo y se agradecen informes de errores y contribuciones.

## Código fuente

La versión nativa C++/Qt está en la rama [audio-engine](https://github.com/Xboxakro/ARECSON-DJ-STUDIO/tree/audio-engine). La rama principal conserva una primera maqueta web/Electron histórica; para probar la aplicación nativa, descarga los artefactos de la compilación indicada arriba.

## Licencia

La licencia del proyecto todavía no se ha especificado. Consulta los avisos de cada dependencia antes de redistribuir compilaciones.
