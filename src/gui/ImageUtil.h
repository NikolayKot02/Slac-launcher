#pragma once
#include <QCoreApplication>
#include <QHash>
#include <QImage>
#include <QMetaObject>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>
#include <QScrollBar>
#include <QSet>
#include <QTextBrowser>
#include <QTextDocument>
#include <QThreadPool>
#include <QUrl>
#include <functional>

#ifdef SLAC_HAS_WEBP
#include <webp/decode.h>
#endif

#include "Common.h"
#include "mods.hpp"

// PNG/JPEG/GIF/SVG декодирует сам Qt, WebP — libwebp (если лаунчер собран с ним)
inline QImage decodeImage(const std::string& bytes) {
    QImage img;
    if (bytes.empty()) return img;
    if (img.loadFromData(reinterpret_cast<const uchar*>(bytes.data()), static_cast<int>(bytes.size())))
        return img;
#ifdef SLAC_HAS_WEBP
    int w = 0, h = 0;
    uint8_t* px = WebPDecodeRGBA(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), &w, &h);
    if (px) {
        img = QImage(px, w, h, w * 4, QImage::Format_RGBA8888).copy();
        WebPFree(px);
    }
#endif
    return img;
}

inline QPixmap roundedPixmap(const QImage& img, int size, qreal dpr) {
    const int px = static_cast<int>(size * dpr);
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, px, px), px * 0.22, px * 0.22);
    p.setClipPath(clip);
    const QImage scaled = img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    p.drawImage((px - scaled.width()) / 2, (px - scaled.height()) / 2, scaled);
    p.end();
    pm.setDevicePixelRatio(dpr);
    return pm;
}

// Кэш загруженных картинок (url -> картинка). Только для потока интерфейса.
// Пустая картинка = загрузить не удалось (повторно не пробуем).
inline QHash<QString, QImage>& imageCache() {
    static QHash<QString, QImage> cache;
    return cache;
}

inline QThreadPool* imagePool() {
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(8);
        return p;
    }();
    return pool;
}

// Загружает картинку в фоне (с дисковым кэшем) и кладёт в imageCache().
// done(url) вызывается в потоке интерфейса, только если ctx ещё жив.
// maxSize > 0 — уменьшить до этого размера (для иконок).
inline void requestImage(QObject* ctx, const fs::path& cacheDir, const QString& url, int maxSize,
                         std::function<void(const QString&)> done) {
    if (url.isEmpty()) return;
    if (imageCache().contains(url)) {
        if (done) done(url);
        return;
    }
    QPointer<QObject> guard(ctx);
    imagePool()->start([guard, cacheDir, url, maxSize, done = std::move(done)]() {
        QImage img = decodeImage(fetchCachedImage(cacheDir, ss(url)));
        if (!img.isNull() && maxSize > 0 && (img.width() > maxSize || img.height() > maxSize))
            img = img.scaled(maxSize, maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [guard, url, img, done]() {
                imageCache().insert(url, img);
                if (guard && done) done(url);
            },
            Qt::QueuedConnection);
    });
}

// QTextBrowser, который сам подгружает картинки из интернета (описания модов).
// Большие картинки уменьшаются по ширине окна.
class RemoteTextBrowser : public QTextBrowser {
public:
    explicit RemoteTextBrowser(fs::path cacheDir, QWidget* parent = nullptr)
        : QTextBrowser(parent), cacheDir_(std::move(cacheDir)) {}

protected:
    QVariant loadResource(int type, const QUrl& url) override {
        if (type == QTextDocument::ImageResource && (url.scheme() == "http" || url.scheme() == "https")) {
            const QString key = url.toString();
            auto it = imageCache().constFind(key);
            if (it != imageCache().constEnd()) return fit(*it);
            QPointer<RemoteTextBrowser> self(this);
            requestImage(this, cacheDir_, key, 0, [self](const QString& u) {
                if (self) self->arrived(u);
            });
            QImage blank(1, 1, QImage::Format_ARGB32);
            blank.fill(Qt::transparent);
            return blank;
        }
        return QTextBrowser::loadResource(type, url);
    }

private:
    QImage fit(const QImage& img) const {
        if (img.isNull()) {
            QImage blank(1, 1, QImage::Format_ARGB32);
            blank.fill(Qt::transparent);
            return blank;
        }
        const int maxW = qMax(120, viewport()->width() - 24);
        if (img.width() <= maxW) return img;
        return img.scaledToWidth(maxW, Qt::SmoothTransformation);
    }

    void arrived(const QString& url) {
        const QImage img = imageCache().value(url);
        const int scroll = verticalScrollBar()->value();
        document()->addResource(QTextDocument::ImageResource, QUrl(url), fit(img));
        document()->markContentsDirty(0, document()->characterCount());
        verticalScrollBar()->setValue(scroll);
        viewport()->update();
    }

    fs::path cacheDir_;
};
