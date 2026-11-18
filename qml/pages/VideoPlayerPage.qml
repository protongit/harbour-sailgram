import QtQuick 2.2
import Sailfish.Silica 1.0
import QtMultimedia 5.6

Page {
    id: videoPlayerPage
    objectName: "VideoPlayerPage"
    allowedOrientations: Orientation.All

    property string videoPath: ""
    property int fileId: 0

    Component.onCompleted: {
        if (fileId > 0 && videoPath === "")
            tg.downloadFile(fileId)
    }

    Connections {
        target: tg
        onFileReady: {
            if (fileId === videoPlayerPage.fileId && videoPlayerPage.videoPath === "")
                videoPlayerPage.videoPath = path
        }
    }

    Video {
        id: video
        anchors.fill: parent
        source: videoPath !== "" ? "file://" + videoPath : ""
        autoPlay: true
        fillMode: VideoOutput.PreserveAspectFit

        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (video.playbackState === MediaPlayer.PlayingState)
                    video.pause()
                else
                    video.play()
            }
        }
    }

    IconButton {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: Theme.paddingLarge
        icon.source: video.playbackState === MediaPlayer.PlayingState ? "image://theme/icon-m-pause" : "image://theme/icon-m-play"
        onClicked: {
            if (video.playbackState === MediaPlayer.PlayingState)
                video.pause()
            else
                video.play()
        }
    }
}