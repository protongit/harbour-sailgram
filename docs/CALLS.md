# Llamadas en Sailgram: señalización implementada y evaluación de tgcalls/WebRTC

## Qué está implementado

Sailgram implementa la **señalización de llamadas de TDLib** completa:

- `createCall` (voz y vídeo) con `callProtocol` (P2P + reflector, capas 65–92).
- `acceptCall`, `discardCall`, `updateCall` → estados `pending`, `exchangingKeys`,
  `ready`, `hangingUp`, `discarded`, `error`.
- Emojis de verificación de cifrado de extremo a extremo (`callStateReady.emojis`).
- UI (`CallPage`): llamada entrante/saliente, aceptar/rechazar/colgar, estado,
  nombre y avatar del contacto, y aviso explícito de que el audio/vídeo no está
  disponible en esta compilación.
- Botón de llamada en la cabecera de chats privados y en el perfil (voz/vídeo).
- Notificación de llamada entrante desde el daemon.

## Qué falta y por qué: tgcalls / WebRTC

El audio y el vídeo de Telegram viajan por WebRTC (DTLS-SRTP, Opus, VP8/VP9,
ICE/STUN/TURN). TDLib **no incluye** el transporte de medios: entrega la
configuración (`callStateReady.protocol`, `servers`, `encryption_key`) y espera
que la aplicación use **tgcalls** (la biblioteca de llamadas de Telegram
Desktop), que a su vez envuelve **libwebrtc**.

### Requisitos de tgcalls

- libwebrtc (rama de Telegram) compilado para `aarch64` con **clang**, `gn` y
  `ninja` (depot_tools), con su propio sysroot y configuración (`is_component_build=false`,
  `rtc_use_h264=false`, etc.).
- Checkout de WebRTC de ~20–30 GB y compilación de varias horas en un equipo
  potente; memoria de decenas de GB.
- Abseil, boringssl, opus, libyuv, libsrtp y las cabeceras generadas.

### Por qué no es viable en este entorno

1. **Toolchain**: el SDK de Sailfish compila con GCC 13.4 y glibc de Sailfish;
   WebRTC solo soporta compilación con clang y su sysroot, y su sistema de build
   (`gn`) genera rutas y flags específicos de su toolchain. No hay una ruta
   soportada para el cross-toolchain `aarch64-meego-linux-gnu`.
2. **Sin binarios precompilados**: tgcalls se distribuye con WebRTC precompilado
   solo para plataformas de escritorio (x86_64 de Linux/macOS/Windows). No existe
   un artefacto `aarch64` compatible con Sailfish/glibc.
3. **Tamaño/tiempo**: el checkout+build de WebRTC no cabe en el flujo de este
   entorno (40 GB libres, build de horas) y no es reproducible en el SDK de la app.
4. Aun integrando tgcalls, habría que portar sus dependencias de audio (AEC,
   NS, AGC de WebRTC) al stack de audio de Sailfish (PulseAudio).

### Alternativa nativa (sin WebRTC)

Sería necesario implementar el protocolo de llamadas de Telegram directamente:
ICE/STUN/TURN, DTLS-SRTP, jitter buffer, Opus y VP8/VP9, además del intercambio
de claves de la llamada. Es un proyecto de varios meses y con alta probabilidad
de incompatibilidades; no es abordable en esta tarea.

### Conclusión

La parte que depende de la aplicación (señalización, estados, UI, notificación)
está implementada y es funcional. El medio (audio/vídeo) queda pendiente de
disponer de **libwebrtc/tgcalls para Sailfish aarch64**. Cuando exista, la
integración se limita a pasar los `servers`/`encryption_key` de
`callStateReady` a tgcalls y a conectar el audio al sistema; la UI ya está lista.

## Chats secretos y pagos (contexto)

- **Iniciar chats secretos**: TDLib solo expone `createSecretChat(secret_chat_id)`
  para abrir chats ya creados; no implementa `messages.requestEncryption`, que es
  lo que usan los clientes oficiales para iniciarlos. Sailgram los recibe y usa.
- **Premium/Stars**: las compras requieren un proveedor de pagos (Google
  Play/App Store/Fragment) inexistente en Sailfish. El contenido (facturas,
  regalos, sorteos) se muestra correctamente.
## Intento concreto de integración (evidencia, 2026-11-17)

Se clonó la versión actual de tgcalls (`github.com/TelegramMessenger/tgcalls`)
para evaluar su compilación:

- El proyecto ya **no usa CMake**: su `Dockerfile` construye con **Bazel 8.4.2**
  la diana `//submodules/TgVoipWebrtc/tgcalls/tools/cli:tgcalls_cli`, es decir,
  compila la bifurcación **TgVoipWebrtc** de WebRTC desde el submódulo.
- El `Dockerfile` descarga Bazel para la arquitectura del **host** (`uname -m`)
  y compila de forma nativa; no ofrece configuración de cross-compilación.
- Este equipo es `x86_64`: no puede ejecutar el build aarch64 de forma nativa.
- Tampoco hay emulación arm64 disponible: `docker run --platform linux/arm64
  ubuntu:24.04 uname -m` devuelve
  `{"msg":"exec container process ...: Exec format error"}` (falta binfmt/qemu
  y el SDK no lo proporciona).
- El toolchain GCC `aarch64-meego-linux-gnu` del SDK no es un target soportado
  por la configuración Bazel/WebRTC de tgcalls.

Conclusión: el medio de las llamadas queda bloqueado por la ausencia de un
build de WebRTC para Sailfish aarch64. La integración futura consistiría en
compilar tgcalls en un host aarch64 (o con un toolchain Bazel para Sailfish),
enlazarlo con `libtdjson` y conectar el audio a PulseAudio; la UI y la
señalización ya están listas (ver arriba).
