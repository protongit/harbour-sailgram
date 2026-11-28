# Componentes de terceros

Sailgram es GPL-3.0-or-later y usa los siguientes componentes:

| Componente | Uso | Licencia / origen |
|---|---|---|
| **TDLib** | Protocolo MTProto, sesiones, chats, archivos | Boost Software License 1.0 — https://github.com/tdlib/td |
| **rlottie** | Stickers animados TGS | Ver el `LICENSE` del checkout de https://github.com/Samsung/rlottie |
| **QtContacts QML** (`qml-module/QtContacts`) | Módulo QML vendorizado para contactos | Qt 5 / Sailfish OS, LGPLv3/GPLv2; incluye `plugins.qmltypes` y `qmldir` |
| **Qt 5 / QtQuick / Sailfish Silica** | UI y plataforma | LGPLv3/GPLv2 — Sailfish OS / Qt |
| **tgcalls / WebRTC** | No incluido; las llamadas con audio/vídeo están bloqueadas (ver `docs/CALLS.md`) | — |

TDLib y rlottie no se vendorizan: `scripts/build-tdlib.sh` los clona y compila
para el target de Sailfish. El módulo QtContacts se incluye como binario porque
no todas las versiones de Sailfish OS lo traen instalado.

Sailgram no está afiliado a Telegram FZ-LLC. Telegram y el logotipo del avión
de papel son marcas de sus propietarios; el icono de la app es una
representación genérica para identificarla.
