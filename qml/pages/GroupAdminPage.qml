import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"
import Sailfish.Pickers 1.0

Page {
    id: adminPage
    objectName: "GroupAdminPage"
    allowedOrientations: defaultAllowedOrientations

    property real chatId: 0
    property var stats: ({})
    property var perms: ({})

    Component.onCompleted: {
        var info = tg.chatInfo(chatId)
        perms = info.permissions || {}
        tg.loadChatStatistics(chatId)
    }

    Connections {
        target: tg
        onStatisticsReady: stats = statsData
        onOperationOk: {
            if (op === "permissions" || op === "slowMode" || op === "autoDelete" || op === "background" || op === "discussionGroup")
                statusLabel.text = "Guardado ✓"
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: "Administración" }

            Label {
                id: statusLabel
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: "Permisos de miembros" }
            Repeater {
                model: [
                    { key: "basic", label: "Enviar mensajes" },
                    { key: "photos", label: "Enviar fotos" },
                    { key: "videos", label: "Enviar vídeos" },
                    { key: "audios", label: "Enviar audio" },
                    { key: "documents", label: "Enviar archivos" },
                    { key: "voiceNotes", label: "Notas de voz" },
                    { key: "videoNotes", label: "Vídeomensajes" },
                    { key: "polls", label: "Encuestas" },
                    { key: "other", label: "Stickers y GIFs" },
                    { key: "linkPreviews", label: "Previsualización de enlaces" },
                    { key: "react", label: "Reaccionar" },
                    { key: "invite", label: "Invitar usuarios" },
                    { key: "pin", label: "Fijar mensajes" },
                    { key: "changeInfo", label: "Cambiar info del grupo" }
                ]
                delegate: TextSwitch {
                    text: modelData.label
                    checked: perms[modelData.key] !== undefined ? perms[modelData.key] : true
                    onCheckedChanged: {
                        var p = adminPage.perms
                        p[modelData.key] = checked
                        adminPage.perms = p
                        tg.setChatPermissions(adminPage.chatId, p)
                    }
                }
            }

            SectionHeader { text: "Modo lento" }
            ComboBox {
                id: slowModeBox
                width: parent.width
                label: "Intervalo entre mensajes"
                Component.onCompleted: {
                    var info = tg.chatInfo(adminPage.chatId)
                    var delays = [0, 10, 30, 60, 300, 900, 3600]
                    var cur = info.slowModeDelay || 0
                    var idx = delays.indexOf(cur)
                    currentIndex = idx >= 0 ? idx : 0
                }
                menu: ContextMenu {
                    MenuItem { text: "Desactivado" }
                    MenuItem { text: "10 segundos" }
                    MenuItem { text: "30 segundos" }
                    MenuItem { text: "1 minuto" }
                    MenuItem { text: "5 minutos" }
                    MenuItem { text: "15 minutos" }
                    MenuItem { text: "1 hora" }
                }
                onCurrentIndexChanged: {
                    var delays = [0, 10, 30, 60, 300, 900, 3600]
                    if (currentIndex >= 0)
                        tg.setSlowMode(adminPage.chatId, delays[currentIndex])
                }
            }

            SectionHeader { text: "Autoeliminación de mensajes" }
            ComboBox {
                width: parent.width
                label: "Temporizador"
                menu: ContextMenu {
                    MenuItem { text: "Desactivado" }
                    MenuItem { text: "24 horas" }
                    MenuItem { text: "7 días" }
                    MenuItem { text: "1 mes" }
                }
                onCurrentIndexChanged: {
                    var times = [0, 86400, 604800, 2592000]
                    if (currentIndex >= 0)
                        tg.setChatAutoDelete(adminPage.chatId, times[currentIndex])
                }
            }

            SectionHeader { text: "Fondo del chat (solo para ti)" }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Elegir imagen de fondo"
                onClicked: pageStack.push(bgPickerComponent)
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Quitar fondo"
                onClicked: tg.setChatBackground(adminPage.chatId, "")
            }

            SectionHeader {
                visible: stats.type === "chatStatisticsChannel"
                text: "Grupo de discusión"
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: stats.type === "chatStatisticsChannel"
                text: "Vincula un grupo donde los suscriptores puedan comentar las publicaciones del canal."
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: stats.type === "chatStatisticsChannel"
                text: "Crear y vincular grupo de discusión"
                onClicked: {
                    var info = tg.chatInfo(adminPage.chatId)
                    tg.createChannel(info.title + " (discusión)", "", false)
                    // chatCreated opens the new group; link it manually afterwards
                    linkDiscussion.pending = true
                }
            }
            QtObject {
                id: linkDiscussion
                property bool pending: false
            }
            Connections {
                target: tg
                onChatCreated: {
                    if (linkDiscussion.pending) {
                        linkDiscussion.pending = false
                        tg.setDiscussionGroup(adminPage.chatId, chatId)
                    }
                }
            }

            SectionHeader { text: "Registro" }
            NavRow {
                text: "Acciones recientes"
                chevron: true
                onClicked: pageStack.push(Qt.resolvedUrl("EventLogPage.qml"), { chatId: adminPage.chatId })
            }

            SectionHeader { text: "Estadísticas" }
            DetailItem {
                visible: stats.memberCount !== undefined
                label: "Miembros"
                value: String(Math.round(stats.memberCount || 0))
            }
            DetailItem {
                visible: stats.messageCount !== undefined
                label: "Mensajes"
                value: String(Math.round(stats.messageCount || 0))
            }
            DetailItem {
                visible: stats.viewerCount !== undefined
                label: "Lectores"
                value: String(Math.round(stats.viewerCount || 0))
            }
            DetailItem {
                visible: stats.meanViews !== undefined
                label: "Media de visualizaciones"
                value: String(Math.round(stats.meanViews || 0))
            }
            DetailItem {
                visible: stats.meanShares !== undefined
                label: "Media de compartidos"
                value: String(Math.round(stats.meanShares || 0))
            }
            DetailItem {
                visible: stats.notificationsPct !== undefined
                label: "Notificaciones activas"
                value: Math.round(stats.notificationsPct || 0) + "%"
            }
            Repeater {
                model: stats.topSenders || []
                delegate: DetailItem {
                    label: modelData.name
                    value: modelData.messages + " mensajes"
                }
            }
        }
    }

    Component {
        id: bgPickerComponent
        ImagePickerPage {
            onSelectedContentChanged: {
                var p = selectedContentProperties
                if (p && p.filePath)
                    tg.setChatBackground(adminPage.chatId, p.filePath)
            }
        }
    }
}