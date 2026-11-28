<p align="center">
  <img src="icons/128x128/harbour-sailgram.png" width="128" alt="Sailgram">
</p>

# Sailgram — Cliente de Telegram para Sailfish OS

[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)
[Repositorio](https://github.com/protongit/harbour-sailgram)


Cliente nativo de Telegram para Sailfish OS (QML/Silica + C++), construido sobre
**TDLib**, la biblioteca oficial de Telegram. TDLib implementa el protocolo
MTProto completo, por lo que Sailgram hereda el mismo backend que los clientes
oficiales.

## Descargas

Los RPM para Sailfish OS 5.x aarch64 están en
[Releases](https://github.com/protongit/harbour-sailgram/releases).

## Funcionalidades

Ver [docs/FEATURES.md](docs/FEATURES.md) para la matriz completa de
funcionalidades frente al cliente oficial de Telegram.

Resumen:
- Autenticación: número de teléfono + código, 2FA, registro, QR (enlace), test DC
- Lista de chats: orden, fijados, no leídos, silenciados, borradores, archivados
- Chats privados, grupos, supergrupos, canales, chats secretos (backend TDLib)
- Mensajes: texto con formato (negrita, cursiva, subrayado, tachado, código,
  citas, spoilers, enlaces, menciones), respuestas, edición, borrado, reenvío,
  fijado, reacciones
- Multimedia: fotos, vídeos, GIFs, audio, notas de voz (grabación), documentos,
  stickers, ubicaciones, contactos, encuestas
- Descarga/subida de archivos con progreso, caché local, optimización de almacenamiento
- Contactos: lista, añadir, eliminar, compartir
- Búsqueda: chats, contactos, usuarios públicos (@usuario), mensajes globales y por chat
- Perfiles: ver/editar nombre, bio, username, foto; ver perfil de otros usuarios
- Grupos/canales: crear, miembros, administradores, enlaces de invitación,
  silenciar, vaciar historial, abandonar
- Ajustes: notificaciones por ámbito, sesiones/dispositivos, 2FA, almacenamiento
- Notificaciones del sistema (Nemo Notifications), cover con contador de no leídos
- Temas Sailfish (claro/oscuro automáticos según ambience)
- **Compartir desde otras apps** (plugin de transfer-engine: texto, imágenes,
  vídeos, audio, archivos → selector de chat)
- **Multi-cuenta** con cambio en caliente vía daemon
- Historias (ver, publicar, borrar), mensajes programados, traducir mensajes,
  bots inline, encuestas quiz, administración avanzada de grupos, estadísticas

## Arquitectura

```
QML (Silica)  <->  TelegramClient (C++, QObject)  <->  TdJsonClient (transporte)
                                                          |
                                          +---------------+---------------+
                                          | (local)                       | (D-Bus, por defecto)
                                    libtdjson.so                    sailgramd (systemd --user)
                                          |                               |
                                          +----------+--------------------+
                                                     |
                                             Servidores Telegram (MTProto)
```

- `sailgramd`: daemon en segundo plano que posee la instancia TDLib. Publica
  notificaciones del sistema aunque la UI esté cerrada. Servicio D-Bus
  `org.hensip.sailgram` (activación por systemd user + D-Bus service).
- La UI se conecta al daemon por D-Bus (`DBusTdJsonClient`); si no está
  disponible, usa TDLib en proceso (`SAILGRAM_LOCAL=1` fuerza modo local).
- `src/tdjsonclient.*`: wrapper de la interfaz C JSON de TDLib; hilo dedicado
  para `td_json_client_receive`.
- `src/telegramclient.*`: controlador principal; máquina de estados de auth,
  cachés de chats/usuarios/mensajes/archivos, modelos y operaciones.
- `src/chatlistmodel.*`, `src/messagelistmodel.*`, `src/userlistmodel.*`:
  modelos QAbstractListModel para las vistas Silica.
- `qml/`: páginas y componentes Silica.

## Compilar

Requisitos: Sailfish SDK con target `SailfishOS-5.1.0.11-aarch64`, TDLib
compilado para el target (ver `scripts/build-tdlib.sh`).

```bash
# 0. Configurar el target del SDK en el proyecto (una vez)
~/SailfishOS/bin/sfdk config target=SailfishOS-5.1.0.11-aarch64

# 1. Compilar TDLib y rlottie (una vez; requiere el SDK instalado)
./scripts/build-tdlib.sh

# 2. Compilar la app (desde la raíz del proyecto)
sg docker -c 'DOCKER_HOST=unix:///var/run/docker.sock \
  ~/SailfishOS/bin/sfdk -c target=SailfishOS-5.1.0.11-aarch64 build'
```

`scripts/build-tdlib.sh` usa por defecto `$HOME/Proyectos/SailfishOS` para
TDLib/rlottie y el proyecto actual como proyecto de sfdk; se pueden cambiar con
`WORKSPACE=...`, `APP=...`, `SFDK_PROJECT=...` y `SFOS_ENGINE=...`. El RPM
queda en `RPMS/`.

## Probar sin cuenta real (self-test headless)

**Nota:** Telegram desactivó las cuentas de prueba `99966XYYYY` en enero de 2026
(tdlib/td#3083), por lo que ya no es posible hacer login con números falsos.
El self-test tiene tres modos:

```bash
# 1) Test de conexión (sin cuenta): verifica TDLib, handshake MTProto,
#    conexión con el DC de producción y llegada al paso de teléfono.
harbour-sailgram --selftest

# 2) E2E completo con cuenta real: pide el código y lo lee de
#    ~/.local/share/org.hensip/harbour-sailgram/selftest-code.txt
#    (escribe ahí el código que recibas en tu app de Telegram).
SAILGRAM_TEST_PHONE=+10000000000 harbour-sailgram --selftest
#    Opcional: SAILGRAM_TEST_PASSWORD=<contraseña 2FA>

# 3) Login de bot (token de @BotFather); con SAILGRAM_TEST_CHAT=<id>
#    además envía/edita/borra un mensaje en ese chat.
SAILGRAM_BOT_TOKEN=<token> SAILGRAM_TEST_CHAT=-1001234567890 harbour-sailgram --selftest
```

El modo cuenta real envía, edita y borra un mensaje en Mensajes Guardados y
verifica el historial. También se puede activar "Usar servidor de pruebas" en
la pantalla de login (solo útil si tu cuenta ya existe en el test DC, creada
desde una app oficial).

## Instalar en el dispositivo

```bash
scp RPMS/harbour-sailgram-*.aarch64.rpm defaultuser@<ip-del-dispositivo>:/home/defaultuser/
ssh -t defaultuser@<ip-del-dispositivo> \
  'devel-su pkcon install-local -y /home/defaultuser/harbour-sailgram-*.rpm'
```

## Credenciales API

Por defecto se usa el `api_id`/`api_hash` públicos de **Telegram Desktop**
(`api_id` 2040) como fallback para que la app arranque sin configuración. Ese
`api_id` es compartido y Telegram puede limitarlo; para uso real/publicación
usa tus propias credenciales de https://my.telegram.org en **Ajustes →
Credenciales API**. El repositorio no contiene tokens de bot ni credenciales
privadas.

## Licencia y terceros

GPL-3.0-or-later. TDLib, rlottie, el módulo QtContacts y Qt/Sailfish se usan
bajo sus propias licencias; ver [THIRD_PARTY.md](THIRD_PARTY.md). Sailgram no
está afiliado a Telegram FZ-LLC; Telegram es una marca de su propietario.