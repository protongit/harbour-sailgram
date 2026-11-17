#ifndef LOTTIEIMAGEPROVIDER_H
#define LOTTIEIMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QVariantMap>

/**
 * Renders Telegram animated stickers (TGS = gzipped Lottie JSON) using
 * rlottie, the same renderer family used by Telegram Desktop.
 * URL format: image://lottie/<urlencoded-path>|<frame>|<size>
 */
class LottieImageProvider : public QQuickImageProvider
{
public:
    LottieImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    // Metadata for the QML frame timer: { frames, fps }.
    static QVariantMap info(const QString &path);
};

#endif // LOTTIEIMAGEPROVIDER_H