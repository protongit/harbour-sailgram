# Sailgram — Cliente de Telegram para Sailfish OS

Cliente nativo de Telegram para Sailfish OS (QML/Silica + C++), construido sobre
**TDLib**, la biblioteca oficial de Telegram. TDLib implementa el protocolo
MTProto completo, por lo que Sailgram hereda el mismo backend que los clientes
oficiales.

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

## Arquitectura

```
QML (Silica)  <->  TelegramClient (C++, QObject)  <->  TdJsonClient (hilo receive)
                                                          |
                                                    libtdjson.so (TDLib)
                                                          |
                                                    Servidores Telegram (MTProto)
```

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
# 1. Compilar TDLib (una vez)
./scripts/build-tdlib.sh

# 2. Compilar la app
sg docker -c 'cd /home/user/Proyectos/SailfishOS/harbour-sailgram && \
  DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk \
  -c target=SailfishOS-5.1.0.11-aarch64 build'
```

El RPM queda en `RPMS/`.

## Probar sin cuenta real (test DC)

TDLib incluye servidores de prueba. La app tiene un modo self-test headless:

```bash
harbour-sailgram --selftest
```

Crea una cuenta de prueba (teléfono `99966XYYYY`, código `11111`), envía, edita
y borra un mensaje en Mensajes Guardados y verifica el historial. También se
puede activar "Usar servidor de pruebas" en la pantalla de login.

## Instalar en el dispositivo

```bash
scp RPMS/harbour-sailgram-*.aarch64.rpm defaultuser@192.0.2.1:/home/defaultuser/
ssh -t defaultuser@192.0.2.1 'devel-su pkcon install-local -y /home/defaultuser/harbour-sailgram-*.rpm'
```

## Credenciales API

Por defecto usa el `api_id`/`api_hash` públicos del cliente oficial de Telegram
para Android (código fuente abierto). Puedes usar los tuyos propios de
https://my.telegram.org editando `settings.ini` (`api_id`, `api_hash`).

## Licencia

GPL-3.0-or-later (compatible con TDLib, que es Boost Software License 1.0).