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

Estado comprobado del checkout local de tgcalls (2026-11-18):

```
$ du -sh tgcalls && ls tgcalls
18M   tgcalls
(sin submodules/, sin build-input/, sin CMakeLists.txt de build)
$ uname -m; nproc; free -g; df -h /home
x86_64
8
31 GB RAM (21 disponibles)
39 GB libres
$ which bazel; sudo -n true
(no bazel)
sudo: a password is required
```

El target de Bazel es `//submodules/TgVoipWebrtc/tgcalls/tools/cli:tgcalls_cli`:
el submodule con WebRTC no está descargado y el build necesita un entorno
aarch64 (no hay binfmt/qemu ni permisos para instalarlo) o un host aarch64.
Además, TDLib no incluye el medio: solo entrega `callStateReady.protocol`,
`servers` y `encryption_key` (ver `td/telegram/CallActor.cpp`), y no hay ningún
`td_voip`/VoIP en el árbol (`find td -iname '*voip*'` no devuelve nada). Las
videollamadas grupales usan el mismo WebRTC.

## 2. Chats secretos (resuelto en v0.3.16)

**Implementado:** `use_secret_chats=true`; Sailgram recibe, muestra y usa los
chats secretos y **también puede iniciarlos** desde el perfil del usuario con
`createNewSecretChat`:

```
$ grep -n 'createNewSecretChat' td_api.tl
createNewSecretChat user_id:int53 = Chat;

$ harbour-sailgram --secrettest
[secrettest] createNewSecretChat with self 100000000
[secrettest] PASS: request reached TDLib, error surfaced: "Can't create secret chat with the user"
```

El error es el esperado al usar el propio usuario; con otro usuario TDLib crea
el chat y Sailgram lo abre (`chatCreated`). La versión anterior de este
documento era incorrecta: asumía que TDLib solo tenía `createSecretChat` para
chats existentes. La API oficial actual sí expone la creación.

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
## 5. Iconos personalizados de los temas (implementado en 0.3.37)

**Implementado:** además del color, cada tema muestra su icono custom emoji.
`loadForumTopics` guarda `custom_emoji_id`; `loadTopicIcon` pide el sticker a
`getCustomEmojiStickers`, descarga su miniatura y emite `topicIconReady`; la
lista la muestra y cae al emoji/inicial del nombre mientras llega.

La nota anterior sobre pérdida de precisión era incorrecta: el JSON de TDLib
serializa `int64` como **string** (`td/tl/tl_json.h`, `JsonInt64`), no como
número, por lo que Qt conserva el id exacto.
