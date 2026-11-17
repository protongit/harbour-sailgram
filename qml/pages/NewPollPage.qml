import QtQuick 2.2
import Sailfish.Silica 1.0

Dialog {
    objectName: "NewPollPage"
    allowedOrientations: defaultAllowedOrientations

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: pollColumn.height + Theme.paddingLarge

        Column {
            id: pollColumn
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: "Nueva encuesta"
                acceptText: "Enviar"
                cancelText: "Cancelar"
            }

            TextField {
                id: questionField
                width: parent.width
                label: "Pregunta"
                placeholderText: "Haz una pregunta"
            }
            TextField {
                id: option1
                width: parent.width
                label: "Opción 1"
                placeholderText: "Opción 1"
            }
            TextField {
                id: option2
                width: parent.width
                label: "Opción 2"
                placeholderText: "Opción 2"
            }
            TextField {
                id: option3
                width: parent.width
                label: "Opción 3 (opcional)"
                placeholderText: "Opción 3"
            }
            TextField {
                id: option4
                width: parent.width
                label: "Opción 4 (opcional)"
                placeholderText: "Opción 4"
            }
            TextSwitch {
                id: anonymousSwitch
                text: "Voto anónimo"
                checked: true
            }
            TextSwitch {
                id: multipleSwitch
                text: "Permitir varias respuestas"
            }
            TextSwitch {
                id: quizSwitch
                text: "Modo concurso (respuesta correcta)"
            }
            ComboBox {
                id: correctBox
                width: parent.width
                visible: quizSwitch.checked
                label: "Respuesta correcta"
                menu: ContextMenu {
                    MenuItem { text: "Opción 1" }
                    MenuItem { text: "Opción 2" }
                    MenuItem { text: "Opción 3" }
                    MenuItem { text: "Opción 4" }
                }
            }
        }
    }

    canAccept: questionField.text.length > 0 && option1.text.length > 0 && option2.text.length > 0

    onAccepted: {
        var options = [option1.text, option2.text]
        if (option3.text.length > 0) options.push(option3.text)
        if (option4.text.length > 0) options.push(option4.text)
        tg.sendPoll(questionField.text, options, anonymousSwitch.checked,
                    quizSwitch.checked ? false : multipleSwitch.checked,
                    quizSwitch.checked, correctBox.currentIndex)
    }
}