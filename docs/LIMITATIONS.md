# Limitaciones restantes (con evidencia)

Este documento cierra formalmente los puntos de `docs/FEATURES.md` que no se
pueden completar dentro de Sailfish OS con las bibliotecas disponibles.

## 1. Audio/vídeo de llamadas y videollamadas grupales

**Implementado:** señalización completa con TDLib (`createCall`, `acceptCall`,
`discardCall`, `updateCall`), estados, emojis de cifrado, UI `CallPage`,
notificación de llamada entrante y botones de llamada.

**Bloqueo:** el medio requiere tgcalls + WebRTC. Evaluación detallada e intento
real de compilación en [`CALLS.md`](CALLS.md):

```
tgcalls (master 2026): build con Bazel 8.4.2 de //submodules/TgVoipWebrtc/...
host: x86_64
docker run --platform linux/arm64 ubuntu:24.04 uname -m
  → {"msg":"exec container process ...: Exec format error"}
```

No hay emulación arm64 en el equipo ni un toolchain Bazel/WebRTC para
`aarch64-meego-linux-gnu`; compilar WebRTC de forma nativa exige un host
aarch64 y horas de build. Hasta que exista ese artefacto, no es posible el
audio/vídeo. Las videollamadas grupales usan el mismo WebRTC y corren la misma
suerte.

## 2. Iniciar chats secretos

**Implementado:** `use_secret_chats=true`; Sailgram recibe, muestra y usa los
chats secretos (TDLib descifra y cifra el contenido).

**Bloqueo (API de TDLib):**

```
$ grep -n -B2 '^createSecretChat' td_api.tl
//@description Returns an existing chat corresponding to a known secret chat
createSecretChat secret_chat_id:int32 = Chat;

$ grep -c 'requestEncryption' td_api.tl
0
```

TDLib **solo abre chats secretos existentes**. La iniciación que usan los
clientes oficiales (`messages.requestEncryption`, MTProto) no está expuesta por
TDLib. Es una limitación de la biblioteca oficial, no de Sailgram.

## 3. Compras Premium / Stars / regalos / boosts

**Implementado:** visualización de facturas, pagos, regalos y sorteos; ajustes
de Premium cuando el servidor los envía.

**Bloqueo:** TDLib expone el pago (`getPaymentForm`, `sendPaymentForm`,
`getStarPaymentOptions`, …), pero la compra requiere un **proveedor de pagos**
(Google Play Billing, App Store o Fragment). Sailfish OS no tiene ninguno de
esos proveedores integrados y no existe una pasarela de pago de Jolla para apps
de terceros. Sin credenciales de proveedor no se puede completar el flujo;
además, las condiciones de Telegram exigen que la compra la procese su
proveedor oficial.

## 4. Otras notas de plataforma

- **Lottie/TGS**: soportado con rlottie (`--selftest` lo verifica).
- **Stickers de vídeo**: reproducidos con QtMultimedia.
- **Cuentas de prueba 99966**: desactivadas por Telegram en enero de 2026
  (tdlib/td#3083); se sustituyeron por self-test de conexión, cuenta real y bot.
- **Firma/seguridad**: la caché de arranque (snapshot) vive solo en memoria del
  daemon; no se escribe ningún índice de chats en claro en disco (la base TDLib
  sigue cifrada con la clave del dispositivo).