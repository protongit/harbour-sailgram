import QtQuick 2.2
import Sailfish.Silica 1.0
import QtMultimedia 5.6

Page {
    id: videoNotePage
    objectName: "VideoNotePage"
    allowedOrientations: Orientation.Portrait

    property int seconds: 0
    property bool recorded: false

    Camera {
        id: camera
        captureMode: Camera.CaptureVideo
        position: Camera.FrontFace
        videoRecorder {
            outputLocation: "file://" + tg.dataDir() + "/videonote-" + Date.now() + ".mp4"
            // QVGA crops to a square in the viewer and is supported everywhere.
            resolution: "640x480"
            frameRate: 30
        }
        onCameraStateChanged: {
            if (cameraState === Camera.ActiveState)
                camera.searchAndLock()
        }
    }

    Component.onCompleted: camera.start()

    Rectangle {
        anchors.fill: parent
        color: "black"

        VideoOutput {
            anchors.fill: parent
            source: camera
            fillMode: VideoOutput.PreserveAspectCrop
            visible: camera.cameraState === Camera.ActiveState
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: camera.cameraState === Camera.LoadingState
                    || camera.cameraState === Camera.UnloadedState
            size: BusyIndicatorSize.Large
        }

        Label {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.horizontalPageMargin
            horizontalAlignment: Text.AlignHCenter
            visible: camera.cameraState === Camera.UnavailableState
            text: "Cámara no disponible. Comprueba que ninguna otra aplicación la esté usando y que Sailgram tiene permiso de cámara."
            wrapMode: Text.Wrap
            color: "white"
        }

        Label {
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: Theme.paddingLarge
            text: tg.formatDuration(videoNotePage.seconds)
            color: "white"
            font.pixelSize: Theme.fontSizeHuge
            style: Text.Outline
            styleColor: Theme.rgba("black", 0.6)
            visible: camera.videoRecorder.recorderState === CameraRecorder.RecordingState
        }

        Column {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: Theme.paddingLarge * 2
            spacing: Theme.paddingMedium

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: camera.videoRecorder.recorderState === CameraRecorder.RecordingState
                      ? "Detener y enviar" : "Grabar vídeomensaje"
                enabled: camera.cameraState === Camera.ActiveState
                onClicked: {
                    if (camera.videoRecorder.recorderState === CameraRecorder.RecordingState) {
                        camera.videoRecorder.stop()
                    } else {
                        videoNotePage.seconds = 0
                        camera.videoRecorder.record()
                    }
                }
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Máximo 60 segundos · formato circular"
                color: Theme.rgba("white", 0.7)
                font.pixelSize: Theme.fontSizeExtraSmall
            }
        }
    }

    Timer {
        interval: 1000
        running: camera.videoRecorder.recorderState === CameraRecorder.RecordingState
        repeat: true
        onTriggered: {
            videoNotePage.seconds++
            if (videoNotePage.seconds >= 60)
                camera.videoRecorder.stop()
        }
    }

    Connections {
        target: camera.videoRecorder
        onRecorderStateChanged: {
            if (camera.videoRecorder.recorderState === CameraRecorder.StoppedState
                    && camera.videoRecorder.duration > 0 && !videoNotePage.recorded) {
                videoNotePage.recorded = true
                var path = camera.videoRecorder.outputLocation.toString().replace("file://", "")
                tg.sendVideoNote(path, Math.round(camera.videoRecorder.duration / 1000))
                pageStack.pop()
            }
        }
    }

    Component.onDestruction: {
        if (camera.videoRecorder.recorderState === CameraRecorder.RecordingState)
            camera.videoRecorder.stop()
        camera.cameraState = Camera.UnloadedState
    }
}