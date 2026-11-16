#include "qrimageprovider.h"
#include "qrcodegen.hpp"

#include <QUrl>
#include <QPainter>

using qrcodegen::QrCode;

QrImageProvider::QrImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage QrImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString text = QUrl::fromPercentEncoding(id.toUtf8());
    const int px = requestedSize.isValid() && requestedSize.width() > 0 ? requestedSize.width() : 512;

    QImage img(px, px, QImage::Format_RGB32);
    img.fill(Qt::white);

    try {
        const QrCode qr = QrCode::encodeText(text.toUtf8().constData(), QrCode::Ecc::MEDIUM);
        const int qrSize = qr.getSize();
        const int border = 2;
        const double scale = double(px) / double(qrSize + 2 * border);
        QPainter p(&img);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        for (int y = 0; y < qrSize; ++y) {
            for (int x = 0; x < qrSize; ++x) {
                if (qr.getModule(x, y)) {
                    p.drawRect(QRectF((x + border) * scale, (y + border) * scale,
                                      scale + 0.5, scale + 0.5));
                }
            }
        }
        p.end();
    } catch (...) {
        // leave white image on error
    }

    if (size)
        *size = img.size();
    return img;
}