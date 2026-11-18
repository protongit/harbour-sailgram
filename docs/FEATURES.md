# Matriz de funcionalidades — Sailgram vs cliente oficial de Telegram

Referencia: clientes oficiales (Telegram-Android, Telegram-X) y TDLib.
Estados: ✅ implementado · 🔶 parcial · ⬜ pendiente

## Autenticación y cuenta
| Funcionalidad | Estado | Notas |
|---|---|---|
| Login con teléfono + código SMS/app | ✅ | AuthPhonePage/AuthCodePage |
| Verificación en dos pasos (2FA) | ✅ | AuthPasswordPage + TwoFactorPage |
| Registro de cuenta nueva | ✅ | AuthRegisterPage |
| Login por QR (vincular dispositivo) | ✅ | requestQrCodeAuthentication + QR renderizado (qrcodegen) |
| Login por email | ✅ | AuthEmailPage/AuthEmailCodePage |
| Reenvío de código | ✅ | |
| Cerrar sesión | ✅ | |
| Cambio de número de teléfono | ✅ | ChangePhonePage (código en 2 pasos) |
| Eliminar cuenta | ✅ | DeleteAccountPage |
| Multi-cuenta | ✅ | Cuentas con BD TDLib separadas, cambio vía daemon (AccountsPage) |

## Lista de chats
| Funcionalidad | Estado | Notas |
|---|---|---|
| Lista ordenada por actividad | ✅ | TDLib chat positions |
| Chats fijados | ✅ | toggleChatIsPinned |
| Contadores de no leídos | ✅ | + menciones; los pendientes se resaltan (borde y fondo más intensos), sin rótulo |
| Silenciar chats | ✅ | |
| Borradores (preview y guardado) | ✅ | setChatDraftMessage |
| Chats archivados | ✅ | ArchivePage |
| Carpetas de chats | ✅ | Pestañas en ChatListPage + chatListFolder |
| Marcar como leído/no leído | ✅ | Por chat y "marcar todo como leído" global |
| Búsqueda/filtro en lista de chats | ✅ | Filtro en sitio de los chats cargados + búsqueda global en el menú |
| Fotos/avatares y estado en línea | ✅ | |
| Verificación (badge) | ✅ | |

## Mensajería
| Funcionalidad | Estado | Notas |
|---|---|---|
| Enviar/recibir texto | ✅ | |
| Formato: negrita, cursiva, subrayado, tachado, código, pre, citas, spoiler, enlaces, menciones, hashtags | ✅ | formatEntities → StyledText |
| Responder mensajes | ✅ | |
| Editar mensajes | ✅ | |
| Eliminar (para mí / para todos) | ✅ | |
| Reenviar | ✅ | ForwardPage |
| Fijar mensajes | ✅ | |
| Reacciones | ✅ | Enviar y mostrar; pulsar para alternar |
| Mensajes programados | ✅ | Programar + ver/enviar ahora/eliminar (ScheduledMessagesPage) |
| Envío silencioso | ✅ | mantener pulsado enviar |
| Previsualización de enlaces | ✅ | Título, descripción y miniatura |
| Copiar texto | ✅ | |
| Estado de envío (✓/✓✓/🕓/⚠) | ✅ | |
| Indicador "escribiendo…" | ✅ | |
| Mensajes de servicio | ✅ | |
| Separadores de fecha | ✅ | |
| Traducir mensajes | ✅ | translateMessageText + diálogo |
| Mensajes de pago/estrellas | 🔶 | Visualización de facturas/pagos ✅; el flujo de compra requiere proveedor de pagos (no disponible en Sailfish) |

| Menú del chat (pulley) | ✅ | Sin iconos de buscar/temas en la cabecera: menú desplegable con buscar, llamada/vídeo, temas, info, silenciar y **eliminar chat / salir del grupo o canal** |
| Avatar de cabecera | ✅ | Avatar mayor (hasta 72 px) en grupos, canales y contactos |
| Avatares de temas (foro) | ✅/🔶 | Círculo de color con el emoji/inicial del nombre; los iconos custom emoji de Telegram no se descargan por precisión int64 (ver docs/LIMITATIONS.md) |
| Secciones de contenido | ✅ | Contactos: Media/Archivos/Enlaces/Audio/Voz. Grupos/canales: Miembros/Media/Archivos/Audio/Enlaces/Voz/GIF (ChatMediaPage) |

## Multimedia
| Funcionalidad | Estado | Notas |
|---|---|---|
| Fotos (enviar/recibir/ver) | ✅ | Selector unificado "Fotos (una o varias)": una foto → foto, varias → álbum; MediaViewerPage |
| Vídeos (enviar/recibir/reproducir) | ✅ | VideoPlayerPage |
| GIFs/animaciones | ✅ | como vídeo |
| Audio/música | ✅ | reproducción QtMultimedia |
| Notas de voz (grabar/enviar/reproducir) | ✅ | Grabación OGG/Opus (contenedor "ogg"), permiso `Microphone`, envío verificado + forma de onda |
| Videomensajes (redondos) | ✅ | Cámara arrancada explícitamente, permisos `Camera`+`Microphone`, vista previa y grabación |
| Documentos/archivos | ✅ | envío, descarga, guardar en Downloads |
| Stickers | ✅ | Estáticos WebP, vídeo WebM y animados TGS (rlottie); selector por **sets instalados**, recientes y envío |
| Ubicación (enviar/ver) | ✅ | PositionSource + permiso `Location`; estática y en vivo (15 min/1 h/8 h); mapa externo |
| Compartir contacto | ✅ | |
| Encuestas (crear/votar/cerrar) | ✅ | Pregunta/opciones `formattedText`, votación por índice con opción clicable, resultados en vivo |
| Descargas con progreso | ✅ | |
| Álbumes (varias fotos) | ✅ | sendMessageAlbum + MultiImagePickerDialog |

## Chats secretos y llamadas
| Funcionalidad | Estado | Notas |
|---|---|---|
| Chats secretos (E2E) | ✅ | `use_secret_chats=true`; recepción/uso y **inicio desde el perfil** (`createNewSecretChat`, botón "Chat secreto") |
| Llamadas de voz/vídeo | 🔶 | Señalización + UI + estados + emojis ✅; audio/vídeo pendiente de tgcalls/WebRTC (ver docs/CALLS.md) |
| Videollamadas grupales | ⬜ | Requieren tgcalls/WebRTC, igual que las llamadas 1:1 (docs/CALLS.md) |

## Grupos y canales
| Funcionalidad | Estado | Notas |
|---|---|---|
| Crear grupo | ✅ | |
| Crear canal | ✅ | |
| Info de grupo/canal (descripción, miembros) | ✅ | ChatInfoPage + secciones **Miembros/Media/Archivos/Audio/Enlaces/Voz/GIF** |
| Lista de miembros | ✅ | ChatInfoPage y MembersPage (avatares, estado, abrir perfil) |
| Administradores | ✅ | Ver, promover y degradar desde lista de miembros |
| Expulsar/banear miembros | ✅ | Menú contextual de miembros |
| Añadir miembros | ✅ | AddMembersPage |
| Enlaces de invitación | ✅ | crear + copiar |
| Unirse por enlace | ✅ | JoinLinkPage |
| Abandonar grupo/canal | ✅ | |
| Vaciar historial | ✅ | |
| Permisos de grupo | ✅ | GroupAdminPage: 14 permisos conmutables |
| Modo lento | ✅ | GroupAdminPage (0s–1h) |
| Canal de discusión vinculado | ✅ | Crear y vincular grupo de discusión |
| Estadísticas | ✅ | Miembros, mensajes, lectores, medias, top senders |
| Registro de acciones (admin) | ✅ | getChatEventLog con descripciones en español |

## Contactos
| Funcionalidad | Estado | Notas |
|---|---|---|
| Lista de contactos | ✅ | |
| Añadir contacto | ✅ | importContacts + addContact |
| Eliminar contacto | ✅ | |
| Buscar contactos | ✅ | |
| Sincronizar agenda del teléfono | ✅ | QtContacts + importContacts/addContact |
| Bloquear/desbloquear usuarios | ✅ | |

## Búsqueda
| Funcionalidad | Estado | Notas |
|---|---|---|
| Chats y contactos | ✅ | |
| Usuarios/canales públicos (@usuario, t.me) | ✅ | searchPublicChat |
| Mensajes globales | ✅ | searchMessages |
| Mensajes dentro de un chat | ✅ | Búsqueda en ChatPage + salto al mensaje |
| Filtros (fotos, vídeos, enlaces…) | ✅ | ComboBox de filtros en búsqueda de chat |

## Perfil y ajustes
| Funcionalidad | Estado | Notas |
|---|---|---|
| Ver/editar nombre, bio, username | ✅ | |
| Foto de perfil | ✅ | |
| Ver perfil de otros | ✅ | |
| Notificaciones por ámbito y por chat | ✅ | |
| Sesiones/dispositivos activos | ✅ | terminar sesiones |
| 2FA (cambiar contraseña) | ✅ | |
| Datos y almacenamiento | ✅ | estadísticas + optimizar |
| Privacidad (reglas granulares) | ✅ | Editor de 8 ajustes (todos/contactos/nadie) |
| Idioma | ✅ | ComboBox de idiomas (language_pack_id) |
| Tema claro/oscuro | ✅ | ambience Sailfish automático |
| Fondo de chat personalizado | ✅ | Imagen propia por chat (only_for_self) |
| Ajustes de API (api_id/hash) | ✅ | ApiSettingsPage |

## Sistema
| Funcionalidad | Estado | Notas |
|---|---|---|
| Notificaciones del sistema | ✅ | Notificaciones expandibles: avatar del remitente y acciones **Abrir / Responder / Marcar leído** (acciones remotas D-Bus); botón de prueba |
| Arranque rápido (caché) | ✅ | Snapshot del daemon: 112 chats + 90 usuarios en una llamada (260 ms medidos) |
| Notificaciones en segundo plano | ✅ | sailgramd (systemd user + D-Bus), TDLib siempre activo |
| Cover con no leídos | ✅ | |
| Compartir desde otras apps | ✅ | Plugin sharing v2 + D-Bus + selector de chat |
| Sandbox sailjail | ✅ | Internet |

## Bots y extras
| Funcionalidad | Estado | Notas |
|---|---|---|
| Comandos de bot (pulsar para enviar) | ✅ | |
| Teclados de bot (reply markup) | ✅ | reply keyboard + inline keyboards (URL, callback, copiar, usuario) |
| Bots inline | ✅ | @bot consulta → panel de resultados → envío |
| Deep links (t.me) | ✅ | Invitaciones, chats públicos y enlaces a mensajes (getMessageLinkInfo) |
| Historias (stories) | ✅ | Tray, visor, publicar (foto), borrar |
| Premium/regalos/boosts | 🔶 | Mensajes de regalo/sorteo mostrados ✅; compras/boosts requieren pagos Stars (no disponible en Sailfish) |
| Mensajes guardados | ✅ | |
| Saltar al mensaje citado | ✅ | Pulsar la respuesta lleva al mensaje de origen |
| Foros (temas de supergrupos) | ✅ | Lista de temas, crear/renombrar/borrar/fijar, chat por tema |
| Mensaje fijado (banner) | ✅ | getChatPinnedMessage + salto al mensaje, máximo 2 líneas |
| Versión en ajustes | ✅ | Sailgram y TDLib leídas en tiempo de ejecución (VERSION ↔ spec) |
| Copiar enlace de mensaje | ✅ | getMessageLink |
| Autoeliminación de mensajes | ✅ | Temporizador por chat (24h/7d/1mes) |
## Limitaciones conocidas (justificadas)

Detalle técnico con evidencia: [`LIMITATIONS.md`](LIMITATIONS.md) y
[`CALLS.md`](CALLS.md).

| Funcionalidad | Motivo |
|---|---|
| Audio/vídeo de llamadas y videollamadas grupales | Requieren **tgcalls/libwebrtc**, que solo compila con clang+gn y no tiene binarios para aarch64 Sailfish. La señalización, estados, emojis y UI **sí están implementados**. Análisis completo en `docs/CALLS.md`. |
| Compras Premium/Stars/regalos | Requieren proveedores de pago (Google Play/App Store/Fragment) no disponibles en Sailfish. Se muestra el contenido relacionado. |
| Cuentas de prueba 99966 (test DC) | **Telegram las desactivó en enero de 2026** (tdlib/td#3083). El self-test usa modo conexión, cuenta real o bot token. |
