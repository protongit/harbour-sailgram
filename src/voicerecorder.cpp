#include "voicerecorder.h"

#include <QDebug>
#include <QAudioEncoderSettings>

VoiceRecorder::VoiceRecorder(QObject *parent)
    : QObject(parent), m_recorder(new QAudioRecorder(this))
{
    connect(m_recorder, &QAudioRecorder::stateChanged, this, [this](QMediaRecorder::State) {
        emit stateChanged();
        emit durationChanged();
    });
    connect(m_recorder, &QAudioRecorder::durationChanged, this, &VoiceRecorder::durationChanged);

    // OGG/Opus is what Telegram uses for voice notes; fall back to defaults
    // if the platform's GStreamer lacks the muxer/encoder.
    const QStringList containers = m_recorder->supportedContainers();
    if (containers.contains(QStringLiteral("audio/ogg")))
        m_recorder->setContainerFormat(QStringLiteral("audio/ogg"));
    const QStringList codecs = m_recorder->supportedAudioCodecs();
    if (codecs.contains(QStringLiteral("audio/opus"))) {
        QAudioEncoderSettings settings;
        settings.setCodec(QStringLiteral("audio/opus"));
        m_recorder->setAudioSettings(settings);
    }
    if (!m_recorder->audioInputs().isEmpty())
        m_recorder->setAudioInput(m_recorder->audioInputs().first());
}

QUrl VoiceRecorder::outputLocation() const
{
    return m_recorder->outputLocation();
}

void VoiceRecorder::setOutputLocation(const QUrl &url)
{
    if (m_recorder->outputLocation() == url)
        return;
    m_recorder->setOutputLocation(url);
    emit outputLocationChanged();
}

int VoiceRecorder::state() const
{
    switch (m_recorder->state()) {
    case QMediaRecorder::RecordingState: return RecordingState;
    case QMediaRecorder::PausedState: return PausedState;
    default: return StoppedState;
    }
}

qint64 VoiceRecorder::duration() const
{
    return m_recorder->duration();
}

void VoiceRecorder::record()
{
    if (m_recorder->state() != QMediaRecorder::RecordingState)
        m_recorder->record();
}

void VoiceRecorder::stop()
{
    if (m_recorder->state() != QMediaRecorder::StoppedState)
        m_recorder->stop();
}