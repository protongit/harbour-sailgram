#include "voicerecorder.h"

#include <QDebug>
#include <QAudioEncoderSettings>

VoiceRecorder::VoiceRecorder(QObject *parent)
    : QObject(parent), m_recorder(new QAudioRecorder(this))
{
    connect(m_recorder, &QAudioRecorder::stateChanged, this, [this](QMediaRecorder::State state) {
        qInfo() << "VoiceRecorder state" << state << "duration" << m_recorder->duration()
                << "error" << m_recorder->errorString();
        emit stateChanged();
        emit durationChanged();
        emit errorStringChanged();
    });
    connect(m_recorder, &QAudioRecorder::durationChanged, this, &VoiceRecorder::durationChanged);

    // OGG/Opus is what Telegram expects for voice notes.
    const QStringList containers = m_recorder->supportedContainers();
    const QStringList codecs = m_recorder->supportedAudioCodecs();
    qInfo() << "VoiceRecorder containers:" << containers;
    qInfo() << "VoiceRecorder codecs:" << codecs;
    qInfo() << "VoiceRecorder inputs:" << m_recorder->audioInputs();
    // Set the codec first: setEncodingSettings() resets the container format,
    // so the container must be applied afterwards.
    if (codecs.contains(QStringLiteral("audio/opus"))) {
        QAudioEncoderSettings settings;
        settings.setCodec(QStringLiteral("audio/opus"));
        settings.setQuality(QMultimedia::HighQuality);
        m_recorder->setEncodingSettings(settings);
    }
    // Qt reports short container names ("ogg", "matroska", ...).
    if (containers.contains(QStringLiteral("ogg")))
        m_recorder->setContainerFormat(QStringLiteral("ogg"));
    if (!m_recorder->audioInputs().isEmpty())
        m_recorder->setAudioInput(m_recorder->audioInputs().first());
    qInfo() << "VoiceRecorder using container" << m_recorder->containerFormat()
            << "codec" << m_recorder->audioSettings().codec();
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

QString VoiceRecorder::errorString() const
{
    return m_recorder->errorString();
}

void VoiceRecorder::record()
{
    qInfo() << "VoiceRecorder record requested:" << m_recorder->outputLocation()
            << "state" << m_recorder->state() << "status" << m_recorder->status()
            << "error" << m_recorder->errorString();
    if (m_recorder->state() != QMediaRecorder::RecordingState)
        m_recorder->record();
    qInfo() << "VoiceRecorder after record: state" << m_recorder->state()
            << "error" << m_recorder->errorString();
}

QStringList VoiceRecorder::supportedContainers() const
{
    return m_recorder->supportedContainers();
}

QStringList VoiceRecorder::supportedAudioCodecs() const
{
    return m_recorder->supportedAudioCodecs();
}

QString VoiceRecorder::containerFormat() const
{
    return m_recorder->containerFormat();
}

QString VoiceRecorder::audioCodec() const
{
    return m_recorder->audioSettings().codec();
}

QStringList VoiceRecorder::audioInputs() const
{
    return m_recorder->audioInputs();
}

void VoiceRecorder::stop()
{
    qInfo() << "VoiceRecorder stop requested: state" << m_recorder->state()
            << "duration" << m_recorder->duration() << "error" << m_recorder->errorString();
    if (m_recorder->state() != QMediaRecorder::StoppedState)
        m_recorder->stop();
}