# Publicar una release

## Comprobaciones previas

1. `VERSION` y `Version:` de `rpm/harbour-sailgram.spec` deben coincidir.
2. Regenerar iconos si cambió `icon-source.png`: `python3 scripts/make-icon.py`.
3. Compilar TDLib/rlottie con `scripts/build-tdlib.sh` y la app con el SDK
   (`~/SailfishOS/bin/sfdk -c target=SailfishOS-5.1.0.11-aarch64 build`).
4. Ejecutar las pruebas headless en el dispositivo o árbol de pruebas:
   `--qmlcheck`, `--deletetest`, `--contenttest`, `--polltest`, `--unreadtest`,
   `--historytest`, `--voicetest`, `--secrettest`, `--filtertest`, `--readtest`.
5. Crear el RPM y el checksum:

   ```bash
   sha256sum RPMS/harbour-sailgram-<version>-1.aarch64.rpm \
     > /tmp/harbour-sailgram-<version>-SHA256SUMS
   ```

## Release en GitHub

```bash
gh release create v<version> \
  RPMS/harbour-sailgram-<version>-1.aarch64.rpm \
  /tmp/harbour-sailgram-<version>-SHA256SUMS \
  --title "Sailgram <version>" \
  --notes-file docs/releases/<version>.md \
  --latest --target main
```

Comprobar después con `gh release view v<version> --json assets,body,url`.

## Capturas

No se publican capturas con chats, contactos o números personales. Para la
documentación usa una cuenta de demostración con datos ficticios y revisa la
imagen antes de subirla.

## CI

El build real necesita el **Sailfish SDK**, el target `aarch64` y compilar
TDLib/rlottie con el toolchain del SDK. Los runners hospedados por GitHub no
traen ese entorno; un workflow de compilación requiere un **runner propio**
con el SDK instalado (o una imagen de contenedor con el SDK y el target). Hasta
entonces, las releases se generan de forma manual con este checklist. Un
workflow de solo comprobaciones de fuente (VERSION↔spec, iconos, `git diff
--check`) puede añadirse sin SDK, pero no sustituye al build.
