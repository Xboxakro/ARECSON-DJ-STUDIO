# ARECSON DJ STUDIO PRO — Android

Aplicación Android nativa en Kotlin/Android Studio, aislada de Windows y Linux.

## Requisitos
- Android Studio compatible con Android Gradle Plugin 8.7.3.
- JDK 17 y Android SDK Platform 35.
- Teléfono/tablet con USB Host/OTG para probar la Numark Party Mix Live.

## Primera fase implementada
- Estructura Gradle Android Studio.
- Actividad nativa y primera interfaz táctil de dos decks.
- Selector de archivos de audio mediante Storage Access Framework.
- Enumeración de dispositivos USB y MIDI.
- Apertura de puertos MIDI USB de entrada al software y monitor hexadecimal de eventos.
- Filtro USB MIDI genérico; no se fija VID/PID Numark sin verificar la revisión física.

## Pendiente antes de considerar funcional la app
- Motor PCM de dos decks y mezcla master de baja latencia.
- Transporte, pitch, EQ, filtro, loops, efectos y crossfader conectados al motor.
- Perfil MIDI validado físicamente con la Party Mix Live; no asumir que el mapa comunitario MK2 coincide.
- Grabación WAV del bus master en Music/ArecsonDJ.
- Enrutamiento master/cue y prueba de salida multicanal USB.
- Pruebas en teléfono real y desconexión/reconexión OTG.

PLAY/CUE indican expresamente que el motor todavía no está integrado: no simulan reproducción.
