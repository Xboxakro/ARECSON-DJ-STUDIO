# ARECSON DJ STUDIO — escritorio 0.3.0

Empaquetado de escritorio mediante Electron.

- Windows 10/11 de 64 bits: instalador .exe.
- Linux Mint de 64 bits: paquete .deb y AppImage.

Compilar con Node.js 22 o superior:

```bash
npm install
npm run dist:linux
```

En Windows: `npm install` y `npm run dist:win`.

Los paquetes se generan en dist/. En GitHub Actions se pueden descargar como artefactos al terminar el flujo Build ARECSON DJ STUDIO. Al publicar una etiqueta v0.3.0 se adjuntan automáticamente a una Release.

La conexión MIDI y el mapeo de Numark Party Mix Live deben probarse en el equipo real. VirtualDJ no está integrado todavía.
