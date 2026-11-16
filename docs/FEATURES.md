# Matriz de funcionalidades — Sailgram vs cliente oficial de Telegram

Referencia: clientes oficiales (Telegram-Android, Telegram-X) y TDLib.
Estados: ✅ implementado · 🔶 parcial · ⬜ pendiente

## Autenticación y cuenta
| Funcionalidad | Estado | Notas |
|---|---|---|
| Login con teléfono + código SMS/app | ✅ | AuthPhonePage/AuthCodePage |
| Verificación en dos pasos (2FA) | ✅ | AuthPasswordPage + TwoFactorPage |
| Registro de cuenta nueva | ✅ | AuthRegisterPage |
| Login por QR (vincular dispositivo) | 🔶 | Enlace tg://login visible y copiable; falta renderizar el QR como imagen |
| Login por email | ⬜ | Estados TDLib manejados, falta UI |
| Reenvío de código | ✅ | |
| Cerrar sesión | ✅ | |
| Cambio de número de teléfono | 🔶 | Backend (sendPhoneNumberCode/checkPhoneNumberCode); falta UI de código |
| Eliminar cuenta | ⬜ | |
| Multi-cuenta | ⬜ | |

## Lista de chats
| Funcionalidad | Estado | Notas |
|---|---|---|
| Lista ordenada por actividad | ✅ | TDLib chat positions |
| Chats fijados | ✅ | toggleChatIsPinned |
| Contadores de no leídos | ✅ | + menciones |
| Silenciar chats | ✅ | |
| Borradores (preview y guardado) | ✅ | setChatDraftMessage |
| Chats archivados | ✅ | ArchivePage |
| Carpetas de chats | 🔶 | Backend setChatFolderFilter; falta UI de pestañas |
| Marcar como leído/no leído | 🔶 | Leer ✅; marcar no leído ⬜ |
| Búsqueda en lista de chats | ✅ | SearchPage |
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
| Reacciones | 🔶 | Enviar ✅; falta mostrar reacciones existentes en burbuja |
| Mensajes programados | ⬜ | TDLib scheduling_state soportado |
| Envío silencioso | ⬜ | |
| Previsualización de enlaces | ✅ | web_page |
| Copiar texto | ✅ | |
| Estado de envío (✓/✓✓/🕓/⚠) | ✅ | |
| Indicador "escribiendo…" | ✅ | |
| Mensajes de servicio | ✅ | |
| Separadores de fecha | ✅ | |
| Traducir mensajes | ⬜ | TDLib translateMessageText |
| Mensajes de pago/estrellas | ⬜ | |

## Multimedia
| Funcionalidad | Estado | Notas |
|---|---|---|
| Fotos (enviar/recibir/ver) | ✅ | Pickers + MediaViewerPage |
| Vídeos (enviar/recibir/reproducir) | ✅ | VideoPlayerPage |
| GIFs/animaciones | ✅ | como vídeo |
| Audio/música | ✅ | reproducción QtMultimedia |
| Notas de voz (grabar/enviar/reproducir) | ✅ | AudioRecorder |
| Videomensajes (redondos) | 🔶 | recepción/reproducción ✅; grabación ⬜ |
| Documentos/archivos | ✅ | envío, descarga, guardar en Downloads |
| Stickers | 🔶 | estáticos ✅; animados (TGS/WebM) se muestran como thumbnail |
| Ubicación (enviar/ver) | ✅ | PositionSource; abrir en mapa externo |
| Compartir contacto | ✅ | |
| Encuestas (crear/votar/cerrar) | ✅ | quiz 🔶 (backend) |
| Descargas con progreso | ✅ | |
| Álbumes (varias fotos) | ⬜ | media_album_id disponible |

## Chats secretos y llamadas
| Funcionalidad | Estado | Notas |
|---|---|---|
| Chats secretos (E2E) | 🔶 | use_secret_chats=true; recepción ✅; crear ⬜ |
| Llamadas de voz/vídeo | ⬜ | requiere tgcalls; mensajes de llamada mostrados ✅ |
| Videollamadas grupales | ⬜ | |

## Grupos y canales
| Funcionalidad | Estado | Notas |
|---|---|---|
| Crear grupo | ✅ | |
| Crear canal | ✅ | |
| Info de grupo/canal (descripción, miembros) | ✅ | ChatInfoPage |
| Lista de miembros | ✅ | |
| Administradores | 🔶 | ver ✅; promover/degradar UI ⬜ |
| Expulsar/banear miembros | 🔶 | backend ✅; UI ⬜ |
| Añadir miembros | 🔶 | backend ✅; UI ⬜ |
| Enlaces de invitación | ✅ | crear + copiar |
| Unirse por enlace | ✅ | JoinLinkPage |
| Abandonar grupo/canal | ✅ | |
| Vaciar historial | ✅ | |
| Permisos de grupo | ⬜ | setChatPermissions backend |
| Modo lento | ⬜ | |
| Canal de discusión vinculado | ⬜ | |
| Estadísticas | ⬜ | |

## Contactos
| Funcionalidad | Estado | Notas |
|---|---|---|
| Lista de contactos | ✅ | |
| Añadir contacto | ✅ | importContacts + addContact |
| Eliminar contacto | ✅ | |
| Buscar contactos | ✅ | |
| Sincronizar agenda del teléfono | ⬜ | QtContacts disponible en Sailfish |
| Bloquear/desbloquear usuarios | ✅ | |

## Búsqueda
| Funcionalidad | Estado | Notas |
|---|---|---|
| Chats y contactos | ✅ | |
| Usuarios/canales públicos (@usuario, t.me) | ✅ | searchPublicChat |
| Mensajes globales | ✅ | searchMessages |
| Mensajes dentro de un chat | 🔶 | backend ✅; UI ⬜ |
| Filtros (fotos, vídeos, enlaces…) | ⬜ | TDLib filters |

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
| Privacidad (reglas granulares) | 🔶 | página informativa; editor de reglas ⬜ |
| Idioma | 🔶 | backend setLanguage; UI ⬜ |
| Tema claro/oscuro | ✅ | ambience Sailfish automático |
| Fondo de chat personalizado | ⬜ | |
| Ajustes de API (api_id/hash) | 🔶 | settings.ini; UI ⬜ |

## Sistema
| Funcionalidad | Estado | Notas |
|---|---|---|
| Notificaciones del sistema | ✅ | Nemo Notifications (app en ejecución) |
| Notificaciones en segundo plano | ⬜ | daemon systemd user + D-Bus |
| Cover con no leídos | ✅ | |
| Compartir desde otras apps | ⬜ | Sailfish.TransferEngine |
| Sandbox sailjail | ✅ | Internet |

## Bots y extras
| Funcionalidad | Estado | Notas |
|---|---|---|
| Comandos de bot (pulsar para enviar) | ✅ | |
| Teclados de bot (reply markup) | ⬜ | |
| Bots inline | ⬜ | |
| Deep links (t.me) | 🔶 | unirse por enlace ✅; start params ⬜ |
| Historias (stories) | ⬜ | |
| Premium/regalos/boosts | ⬜ | |
| Mensajes guardados | ✅ | |