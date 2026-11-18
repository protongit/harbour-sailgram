#ifndef VOICERECORDER_H
#define VOICERECORDER_H

#include <QObject>
#include <QUrl>
#include <QAudioRecorder>

/**
 * QML-friendly audio recorder (Sailfish's QtMultimedia QML module does not
 * expose AudioRecorder, so we wrap the C++ QAudioRecorder).
 */
class VoiceRecorder : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QUrl outputLocation READ outputLocation WRITE setOutputLocation NOTIFY outputLocationChanged)
    Q_PROPERTY(int state READ state NOTIFY stateChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)

public:
    enum State { StoppedState = 0, RecordingState = 1, PausedState = 2 };
    Q_ENUM(State)

    explicit VoiceRecorder(QObject *parent = nullptr);

    QUrl outputLocation() const;
    void setOutputLocation(const QUrl &url);
    int state() const;
    qint64 duration() const;
    QString errorString() const;

    Q_INVOKABLE void record();
    Q_INVOKABLE void stop();

    Q_INVOKABLE QStringList supportedContainers() const;
    Q_INVOKABLE QStringList supportedAudioCodecs() const;
    Q_INVOKABLE QString containerFormat() const;
    Q_INVOKABLE QString audioCodec() const;
    QStringList audioInputs() const;

signals:
    void outputLocationChanged();
    void stateChanged();
    void durationChanged();
    void errorStringChanged();

private:
    QAudioRecorder *m_recorder;
};

#endif // VOICERECORDER_H