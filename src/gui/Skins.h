#pragma once
#include <QImage>
#include <QPainterPath>
#include <QPointer>
#include <functional>
#include <set>

#include "Async.h"
#include "Common.h"
#include "launcher.hpp"

inline fs::path skinCachePath(const Launcher& L, const Account& a) {
    return L.root / "skins" / (a.typeName() + "_" + a.uuid + ".png");
}

inline QPixmap facePixmap(const QImage& skin, int size) {
    if (skin.width() < 64 || skin.height() < 16) return QPixmap();
    QImage face(8, 8, QImage::Format_ARGB32);
    face.fill(Qt::transparent);
    {
        QPainter fp(&face);
        fp.drawImage(0, 0, skin.copy(8, 8, 8, 8));
        fp.drawImage(0, 0, skin.copy(40, 8, 8, 8));
    }
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, size, size), size * 0.22, size * 0.22);
    p.setClipPath(clip);
    p.drawImage(QRect(0, 0, size, size), face);
    return pm;
}

inline QPixmap accountAvatar(const Launcher& L, const Account& a, int size) {
    const QImage img(qpath(skinCachePath(L, a)));
    if (!img.isNull()) {
        QPixmap pm = facePixmap(img, size);
        if (!pm.isNull()) return pm;
    }
    return avatarPixmap(qs(a.username), accountColor(a.type), size);
}

inline void ensureSkins(Launcher& L, QObject* ctx, std::function<void()> onChanged) {
    static std::set<std::string> tried;
    std::vector<Account> todo;
    for (const Account& a : L.accounts.accounts) {
        if (a.type == AccType::Offline) continue;
        if (fs::exists(skinCachePath(L, a))) continue;
        if (!tried.insert(a.typeName() + a.uuid).second) continue;
        todo.push_back(a);
    }
    if (todo.empty()) return;
    const fs::path root = L.root;
    auto changed = std::make_shared<bool>(false);
    runAsync(
        ctx,
        [todo, root, changed]() {
            for (const Account& a : todo) {
                const std::string png = fetchSkinPng(a);
                if (png.empty()) continue;
                try {
                    writeFile(root / "skins" / (a.typeName() + "_" + a.uuid + ".png"), png);
                    *changed = true;
                }
                catch (...) {
                }
            }
        },
        [changed, onChanged](const QString&) {
            if (*changed && onChanged) onChanged();
        });
}