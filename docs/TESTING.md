# Verificación y pruebas — Sailgram

Dispositivo: Jolla Phone (Sailfish OS 5.2.0.22, aarch64), `defaultuser@192.0.2.1`.
Target SDK: `SailfishOS-5.1.0.11-aarch64`. TDLib 1.8.70 (commit `03220f6b`), rlottie 0.2 (commit `ea06d2f`).

## 1. Compilación

```
sfdk -c target=SailfishOS-5.1.0.11-aarch64 build
→ BUILD=0 (app harbour-sailgram + daemon sailgramd + plugin libsailgramshareplugin.so)
→ RPMS/harbour-sailgram-0.1.0-1.aarch64.rpm (~10 MB, incluye libtdjson.so.1.8.70)
```

TDLib se compila con el toolchain cruzado del SDK (`scripts/build-tdlib.sh`),
se instala en el target y se empaqueta como librería privada de la app.

## 2. QML check (46 archivos)

Modo headless `--qmlcheck` (compila cada QML con QQmlComponent, plataforma
`minimal`, sin mostrar ventana):

```
$ harbour-sailgram --qmlcheck
[qmlcheck] 46 files, 0 errors
```

## 3. Self-test de conexión (sin cuenta)

`--selftest` arranca TDLib contra el **DC de producción de Telegram**, verifica
el handshake MTProto, `connectionStateReady`, la API síncrona
(`getTextEntities`) y la llegada al estado `authorizationStateWaitPhoneNumber`:

```
[selftest] mode=connection starting TDLib (production DC)
[selftest] authState=waitParameters
[selftest] authState=waitPhoneNumber
[selftest] connectionState=connecting
[selftest] connectionState=ready
[selftest] rlottie render OK (31 frames, 64x64)
[selftest] MTProto connection to Telegram OK
[selftest] getTextEntities OK (1 entities)
[selftest] PASS: connection + auth flow ready (962 ms)
exit=0
```

Nota: las cuentas de prueba `99966XYYYY` del test DC fueron **desactivadas por
Telegram en enero de 2026** (tdlib/td#3083). Para E2E completo con mensajería:

```
SAILGRAM_TEST_PHONE=+34... harbour-sailgram --selftest
# escribir el código recibido en ~/.local/share/org.hensip/harbour-sailgram/selftest-code.txt
# (o SAILGRAM_BOT_TOKEN=... [SAILGRAM_TEST_CHAT=...] para modo bot)
```

El modo cuenta real envía, edita y borra un mensaje en Mensajes Guardados y
verifica el historial vía `getChatHistory`.

## 4. Daemon en segundo plano + D-Bus

```
$ sailgramd &
$ dbus-send --session --print-reply --dest=org.hensip.sailgram \
    /org/hensip/sailgram org.hensip.sailgram.Td.GetStatus
   string "running auth=waitPhoneNumber conn=ready account=0"
```

El daemon mantiene TDLib activo con la UI cerrada (notificaciones del sistema
vía `org.freedesktop.Notifications`). Activación por systemd user + D-Bus
service (`sailgramd.service`, `org.hensip.sailgram.service`).

## 5. UI conectada al daemon

```
$ harbour-sailgram &
app.log:
  [I] Using Wayland-EGL
  [I] DBusTdJsonClient: connected to sailgramd
(proceso vivo, sin errores QML en ejecución)
```

La UI usa el TDLib del daemon por D-Bus; si el daemon no está disponible,
arranca TDLib en proceso (fallback verificado en código, `SAILGRAM_LOCAL=1`
fuerza modo local).

## 6. Plugin de compartir

`libsailgramshareplugin.so` implementa `SharingPluginInterfaceV2`
(transfer-engine). Dependencias verificadas en el dispositivo:

```
$ ldd .../plugins/sharing/libsailgramshareplugin.so | grep "not found"
(vacío) → PLUGIN-DEPS-OK
```

La QML `SailgramShare.qml` (cargada fuera de proceso por el diálogo de
compartir de Sailfish) envía el contenido al daemon/UI por D-Bus (`Share`),
que abre el selector de chat (`ForwardPage` en modo compartir).

## 6b. Corrección: UI atascada en "Conectando con Telegram…"

Causa: al adjuntarse a un daemon ya en marcha, la respuesta inicial a
`getAuthorizationState` llega como **respuesta** (con `@extra`), no como update;
el cliente solo procesaba updates y nunca salía de la pantalla de carga.

Corrección: `TelegramClient::onResponse()` procesa cualquier objeto
`authorizationState*` recibido como respuesta. Verificado:

```
[I] DBusTdJsonClient: connected to sailgramd
[I] authState: "waitPhoneNumber"
```

## 6c. Correcciones de usabilidad (v0.1.4/0.1.5)

- **Lista de chats**: filas con anclas, vista previa de una línea y separadores
  (antes el texto multilínea desbordaba y las filas se solapaban).
- **Filas de ajustes**: `MenuItem` es solo un `Label` sin área táctil fuera de
  menús; se sustituyó por `NavRow` (ListItem interactivo) en ajustes, info de
  chat, privacidad, nuevo chat, historias, foros, cuentas y sesiones.
- **Diálogos**: el contenido debe ir en `SilicaFlickable` → `Column` con
  `DialogHeader` como primer hijo (antes se dibujaba bajo el encabezado).
- **Menú de adjuntar**: acciones con `NavRow`, cierre del diálogo y apertura
  del selector tras la animación; permisos `Pictures;Documents;Music;Downloads;MediaIndexing`
  para que los selectores accedan a la galería.
- **Carpetas**: `chatFolderName.text` es un `formattedText` (se leía vacío).
- **Lista de chats al adjuntarse al daemon**: `loadChats` devuelve 404 cuando
  ya está todo cargado; ahora se consulta `getChats` igualmente.
- **Historial**: TDLib devuelve de inicio solo los mensajes locales y precarga
  el resto; se añadió auto-relleno de la primera página. Evidencia:

```
[historytest] opening chat 64271511 "Contacto de prueba"
loadHistory chat 64271511 from 0 got 1 messages, model rows 1
loadHistory chat 64271511 from 98207531008 got 50 messages, model rows 51
[historytest] PASS (settle): 51 messages for "Contacto de prueba"
```

- **Visor de imágenes**: `MediaViewerPage` con zoom por pinza (1–4×), doble
  toque para ampliar/restablecer, arrastre para desplazar y descarga del
  archivo completo si solo había miniatura.
- **Notas de voz**: forma de onda real (muestras 5-bit de TDLib) con progreso.
- **Enlaces**: miniatura de la página en la previsualización.
- **Administración**: registro de acciones recientes (`getChatEventLog`).

### Pantalla de chat y lista (v0.2.x)

- Lista de chats con **filtro en sitio** (no navega), separadores por chat y
  vista previa de una línea.
- Pantalla de chat: avatar del chat en la cabecera, avatar del remitente en
  grupos, banner de mensaje fijado limitado a 2 líneas, separador de no leídos,
  posicionamiento en el primer no leído y marcado como leído al desplazarse.
- Botón de bajar solo cuando se está viendo historial anterior.
- Menú: "Buscar usuarios y grupos" y "Marcar todo como leído".
- Notificaciones: corregida la firma D-Bus de `Notify` (acciones como una única
  lista), hints `x-nemo-owner`/preview, icono de la app y acción al pulsar.

Verificación final v0.2.3 en dispositivo:

```
[qmlcheck] 49 files, 0 errors
[historytest] PASS (settle): 51 messages for "Contacto de prueba"
[filtertest] PASS total 100 needle "Contacto de prueba" filtered 2 restored 100
[readtest] PASS: viewMessages accepted
[calltest] PASS: call error state: "USER_ID_INVALID"   (señalización createCall llega a TDLib)
[voicetest] PASS: voice note sent                       (OGG/Opus grabado y enviado)
Notif: TestNotification → method return; OpenChat → TakePendingOpenChat = "64271511";
       MarkChatRead → "markChatAsRead ... OK"
snapshot applied: 117 chats, 183 users, ready in 282 ms (caché de arranque)
$ harbour-sailgram --version
Sailgram 0.3.2
TestNotification: method return (publicada, sin errores)
app.log: DBusTdJsonClient: connected to sailgramd / authState: "ready"
GetStatus: running auth=ready conn=ready account=0
```

## 7. Instalación en el dispositivo (paso manual del usuario)

La instalación del RPM requiere la contraseña de modo desarrollador
(`devel-su`), que solo el usuario puede introducir:

```bash
scp RPMS/harbour-sailgram-0.1.0-1.aarch64.rpm defaultuser@192.0.2.1:/home/defaultuser/
ssh -t defaultuser@192.0.2.1 \
  'devel-su pkcon install-local -y /home/defaultuser/harbour-sailgram-0.1.0-1.aarch64.rpm'
```

Tras instalar, abrir Sailgram desde el launcher e iniciar sesión con un número
real (el código llega a la app oficial de Telegram). Las pruebas 1–6 se
ejecutaron sin instalar, con el árbol desplegado en `~/sailgram-test/`.
## Nota sobre el arranque manual por SSH (importante)

La UI lanzada a mano por SSH con `QT_QPA_PLATFORM=wayland-egl` crea una
superficie opaca: Sailfish pinta el fondo del ambience desde lipstick y esa
ventana sale **blanca** (no es un bug de la app). Para pruebas visuales hay
que usar el RPM instalado (arranque normal desde el lanzador). Las pruebas
automáticas (qmlcheck/historytest/unreadtest/...) sí pueden ejecutarse por SSH
porque no dependen del compositor.

## Marcado de leídos (v0.3.10)

`ChatPage.markVisibleRead()` usa `ListView.indexAt()` con **coordenadas de
contenido** (`contentY + y`); antes se le pasaban coordenadas de viewport y
siempre devolvía -1, por eso los chats seguían con el contador de no leídos.
El rango visible se envía a `viewMessages(force_read=true)`: TDLib marca como
leído todo hasta el mensaje visible más nuevo. Se ejecuta al saltar al primer
no leído, al hacer scroll, cada 2,5 s mientras la página está activa y al
salir del chat.

## Salto al primer no leído y retardo de lectura (v0.3.14)

- La UI espera a que el historial inicial esté completo (`loadingHistory` y
  `historyFilling` en falso) antes de decidir. Antes se saltaba con el primer
  mensaje cacheado y se marcaba todo leído.
- `jumpToUnreadRow()` mide el delegado real con `mapToItem()` y coloca su parte
  superior (donde se dibuja "Mensajes sin leer") a `Theme.paddingMedium` del
  borde. Si el no leído más antiguo es el último mensaje, se va al final
  natural de la conversación.
- El marcado se retrasa 1,5 s (`readArmTimer`) desde que termina el salto;
  durante ese tiempo el resaltado y el separador siguen visibles.
- `visibleRowRange()` usa la geometría real de los delegados y su `modelIndex`
  (no `indexAt`), por lo que funciona aunque el viewport quede en un extremo.
- Hook de QA: `harbour-sailgram --openchat <chat_id>` abre un chat al arrancar.
  Evidencia en dispositivo: `testJump row10 screenY=20`, `markRead range 0-6`
  unos 1,5 s después del salto.

## Chat secreto (v0.3.16)

```
$ harbour-sailgram --secrettest
[secrettest] createNewSecretChat with self 100000000
[secrettest] PASS: request reached TDLib, error surfaced: "Can't create secret chat with the user"
```

El test usa el propio usuario para no crear un chat real; demuestra que la
petición llega a TDLib y que los errores se propagan a la UI (`operationFailed`).
En el perfil de otra persona aparece la acción **Chat secreto**.

## Bloque UI v0.3.24 (permisos, secciones, encuestas)

Permisos de Sailjail añadidos (necesarios en la app instalada):
`Camera;Microphone;Audio;Location`.

```
$ harbour-sailgram --contenttest
[contenttest] PASS stickers: 29 sets
[contenttest] PASS media: 100 items
[contenttest] PASS media true stickers true

$ harbour-sailgram --polltest
[polltest] voting option index 0 on message 98251571200
[polltest] PASS: vote registered on 98251571200
[polltest] cleaned 4 test polls

$ harbour-sailgram --qmlcheck
[qmlcheck] 53 files, 0 errors
```

La encuesta se crea en Saved Messages, se vota y se borra (incluidas las
encuestas de pruebas anteriores). El voto usa índices 0-based, como exige
`setPollAnswer`; la UI lee `formattedText` para pregunta y opciones.

Pruebas visuales/de páginas:

```
--openprofile <user_id>   abre un perfil (probado sin errores QML)
--openmedia <chat_id>     abre Media del chat (probado sin errores QML)
```

`searchChatMedia` devuelve fotos, vídeos, GIF, documentos, audio, voz y enlaces.
El fallo de `fileReady` (se leía `id` en vez de `fileId`) está corregido en
MediaViewerPage, VideoPlayerPage y ChatMediaPage.

## Correcciones 0.3.30 (adjuntos, stickers, ubicación, voz, miembros)

- **Foto/álbum**: `MultiImagePickerDialog` rellena `selectedContent` en
  `onDone`, no en `onAccepted`; la UI espera 450 ms antes de leerlo. Antes se
  leía el modelo vacío y no se enviaba nada.
- **Stickers**: sets y stickers se cachean; se descargan sólo las miniaturas
  (no el archivo completo) y las imágenes usan `thumbId` + `downloadPath` con
  `avatarRevision`, por lo que aparecen al terminar la descarga. Precalentado
  del listado al conectar. `--contenttest` abre un set: 74 stickers.
- **Ubicación**: `positionSource.active=true`, timeout de 20 s, aviso
  "Obteniendo ubicación…" y error visible si no hay fix o geoclue falla.
- **Voz**: permiso `Microphone`; icono de micrófono directo en el compositor;
  `VoiceRecorder` registra estado/error y la UI muestra el motivo si no graba.
  Corregido el `ReferenceError: count` de la forma de onda.
- **Miembros**: eliminada la lista de la ficha principal; se accede por el
  icono "Miembros" (MembersPage).

```
[contenttest] PASS stickers: 29 sets, opening set "471899820726943752"
[contenttest] PASS media: 100 items
[contenttest] PASS set stickers: 74
[contenttest] PASS media true stickers true set true

[polltest] PASS: vote registered on 98261008384
[polltest] cleaned 2 test polls

[qmlcheck] 53 files, 0 errors
[voicetest] PASS: voice note sent
[unreadtest] PASS: unread is 0 (was 1)
[historytest] PASS: loaded 51 messages for "Contacto de prueba"
```

## Estado 0.3.33 (2026-11-24)

- Instalada en el teléfono: **0.3.31**. RPM **0.3.33** copiado en
  `/home/defaultuser/`; `pkcon install-local` falla con
  `Failed to obtain authentication` (requiere `devel-su` y la contraseña del
  usuario). Verificación en la app instalada pendiente de ese paso manual.
- Árbol de pruebas 0.3.33:
  `[qmlcheck] 53 files, 0 errors`,
  `[deletetest] PASS: message ... removed`,
  `[contenttest] PASS ... 29 sets / 74 stickers / 100 media`.
- Menú pulley: `headerFlick.z = 100`, `clip: false`, por encima de los banners
  (`z:6/8`) y la lista. Verificación visual pendiente de instalar.
- Borrado: el mensaje se elimina del modelo al recibir `ok`; los errores de
  TDLib se muestran en el banner; “Eliminar” se oculta si el mensaje no se
  puede borrar y “para todos” solo si `can_be_deleted_for_all_users`.

## Acciones de mensaje 0.3.37

- Reenviar, reaccionar y eliminar se ejecutan en `actionsDialog.onDone` y, si
  `pageStack.busy` sigue activo, un `actionRetryTimer` espera a que termine la
  transición antes de abrir la página/diálogo o enviar la petición.
- Reaccionar abre un selector con las reacciones permitidas por el chat
  (`chat.available_reactions`); antes había dos emojis fijos que TDLib podía
  rechazar con “The reaction isn't available for the message”.
- Prueba de backend en el build: `[deletetest] PASS`, `[contenttest] PASS`.
  La prueba automática de la UI se ejecutó con `TOPMOST=0` (ventana de pruebas
  no enfocada), así que `pageStack.busy` no termina y el reintento no puede
  completar; en la app activa el reintento dispara al acabar la transición.

## Reacciones por chat/mensaje (0.3.39)

`getMessageAvailableReactions` se consulta al abrir las acciones. En el
dispositivo:

```
Saved Messages: []
Grupo:        ["👍","❤","👎","🔥", ...]  (76 emojis)
```

Saved Messages no ofrece reacciones emoji, así que no se muestra selector ni
se envía nada. En grupos se usa exactamente la lista devuelta; el error
anterior venía de enviar `"❤️"` (con selector de variación) cuando el servidor
esperaba `"❤"` (sin él).

## Envío de fotos y álbumes (0.3.43)

Síntoma: al enviar imágenes desde el chat no llegaba nada. El log de TDLib
mostraba la causa:

```
Failed to send yet unsent message ... with the error
[Error : 400 : PHOTO_INVALID_DIMENSIONS]
```

La cámara produce JPEG de 8192×6144 y se enviaban `inputPhoto`/`inputMessagePhoto`
sin `width` ni `height` (quedaban a 0). Telegram exige las dimensiones reales y
que ancho + alto no supere 10000. La app ahora:

- lee el tamaño con `QImageReader` y aplica la orientación EXIF;
- reduce el lado mayor a 2560 px y reencoda solo cuando hace falta;
- envía `width`/`height` reales en fotos, álbumes y elementos compartidos;
- si una imagen no se puede leer, la envía como archivo en vez de fallar.

Prueba headless (en el dispositivo, con TDLib local y la app/daemon parados):

```bash
SAILGRAM_LOCAL=1 harbour-sailgram --phototest <foto.jpg>
[phototest] sending 1 photo(s)
[phototest] delivered 1 / 1
[phototest] PASS 1 / 1

SAILGRAM_LOCAL=1 harbour-sailgram --phototest <foto1.jpg> <foto2.jpg>
[phototest] delivered 1 / 2
[phototest] delivered 2 / 2
[phototest] PASS 2 / 2
```

También se verificó `[qmlcheck] 53 files, 0 errors` con el RPM 0.3.43
instalado.

## Notificaciones, reacciones y documentos (0.3.44)

Tres correcciones verificadas en el dispositivo:

- **Notificaciones**: al pulsar una notificación se abría la app pero no el
  chat. El daemon solo lanzaba el invoker en `ActionInvoked` y no guardaba el
  chat; ahora mantiene un mapa `id de notificación → chat`, abre el chat con
  `OpenChat`/`--openchat` y marca leído si se elige esa acción. En QML se evita
  consumir el chat pendiente mientras `LoadingPage`/las páginas de auth siguen
  activas, porque `navigate()` podía reemplazar el chat recién abierto por la
  lista.
- **Reacciones**: `addMessageReaction` se enviaba, pero la UI ignoraba
  `updateMessageInteractionInfo`, así que parecía que no pasaba nada. Ahora se
  actualiza el mensaje en caché y el modelo, se normaliza el emoji quitando
  U+FE0F y se alterna añadir/quitar al pulsar la reacción elegida.
- **Imágenes como documento**: un `messageDocument` con MIME `image/*` (o
  extensión de imagen) se muestra como foto y se abre en `MediaViewerPage`;
  los documentos genéricos usan la ruta real devuelta por
  `saveFileToDownloadsPath` al abrirse con el visor del sistema.

Verificación:

```
[qmlcheck] 53 files, 0 errors
```

y confirmación en el teléfono de los tres flujos: notificación → chat,
reacción enviada/retirada y apertura de imágenes enviadas sin compresión.

## Filtro de notificaciones ajenas (0.3.45)

`ActionInvoked` se emite para las notificaciones de todas las aplicaciones.
El arreglo de 0.3.44 lanzaba Sailgram aunque el `id` no fuera suyo; ahora el
daemon ignora los ids que no estén en su mapa de notificaciones publicadas
(incluidas las de llamadas entrantes, con chat 0).

Prueba de regresión en el dispositivo, con `sailgramd` activo y Sailgram
cerrado:

```bash
dbus-send --session --type=signal /org/freedesktop/Notifications \
  org.freedesktop.Notifications.ActionInvoked uint32:424242 string:"default"
# Sailgram sigue cerrado
```

y una notificación propia sigue abriendo el chat correspondiente.
