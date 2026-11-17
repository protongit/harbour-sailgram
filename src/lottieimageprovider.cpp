#include "lottieimageprovider.h"

#include <QUrl>
#include <QFile>
#include <QMutex>
#include <QHash>
#include <QSharedPointer>
#include <QDebug>

#include <rlottie.h>
#include <zlib.h>

#include <memory>

static QMutex lottieMutex;
static QHash<QString, QSharedPointer<rlottie::Animation>> lottieCache;

static QByteArray gunzip(const QByteArray &data)
{
    if (data.size() < 2 || (quint8)data[0] != 0x1f || (quint8)data[1] != 0x8b)
        return data; // not gzip: assume plain JSON
    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    if (inflateInit2(&strm, 15 + 16) != Z_OK)
        return QByteArray();
    strm.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    strm.avail_in = data.size();
    QByteArray out;
    char buf[65536];
    int ret;
    do {
        strm.next_out = reinterpret_cast<Bytef*>(buf);
        strm.avail_out = sizeof(buf);
        ret = inflate(&strm, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END && ret != Z_BUF_ERROR) {
            inflateEnd(&strm);
            return QByteArray();
        }
        out.append(buf, sizeof(buf) - strm.avail_out);
    } while (ret != Z_STREAM_END && strm.avail_in > 0);
    inflateEnd(&strm);
    return out;
}

static QSharedPointer<rlottie::Animation> loadAnimation(const QString &path)
{
    QMutexLocker lock(&lottieMutex);
    if (lottieCache.contains(path))
        return lottieCache.value(path);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QSharedPointer<rlottie::Animation>();
    const QByteArray json = gunzip(f.readAll());
    f.close();
    if (json.isEmpty())
        return QSharedPointer<rlottie::Animation>();
    auto anim = rlottie::Animation::loadFromData(std::string(json.constData(), json.size()),
                                                 path.toStdString());
    QSharedPointer<rlottie::Animation> ptr(anim.release());
    if (ptr) {
        if (lottieCache.size() > 64)
            lottieCache.clear();
        lottieCache.insert(path, ptr);
    }
    return ptr;
}

LottieImageProvider::LottieImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QVariantMap LottieImageProvider::info(const QString &path)
{
    QVariantMap map;
    auto anim = loadAnimation(path);
    if (anim) {
        map.insert(QStringLiteral("frames"), int(anim->totalFrame()));
        map.insert(QStringLiteral("fps"), anim->frameRate());
    } else {
        map.insert(QStringLiteral("frames"), 0);
        map.insert(QStringLiteral("fps"), 30.0);
    }
    return map;
}

QImage LottieImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QStringList parts = id.split(QLatin1Char('|'));
    if (parts.size() < 2)
        return QImage();
    const QString path = QUrl::fromPercentEncoding(parts.at(0).toUtf8());
    const int frame = parts.at(1).toInt();
    int px = parts.size() > 2 ? parts.at(2).toInt() : 192;
    if (requestedSize.isValid() && requestedSize.width() > 0)
        px = requestedSize.width();
    if (px <= 0 || px > 1024)
        px = 192;

    auto anim = loadAnimation(path);
    if (!anim)
        return QImage();

    const int total = int(anim->totalFrame());
    const int f = total > 0 ? (frame % total) : 0;

    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    rlottie::Surface surface(reinterpret_cast<uint32_t*>(img.bits()), px, px, img.bytesPerLine());
    anim->renderSync(f, surface, true);

    if (size)
        *size = img.size();
    return img;
}