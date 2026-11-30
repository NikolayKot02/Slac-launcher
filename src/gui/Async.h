#pragma once
#include <QCoreApplication>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QThread>
#include <exception>
#include <functional>
#include "i18n.hpp"

// Выполняет work() в отдельном потоке, затем вызывает done(ошибка) в потоке интерфейса.
// Пустая строка ошибки = успех. Если ctx к этому моменту уже удалён, done не вызывается.
template <class Work>
inline void runAsync(QObject* ctx, Work work, std::function<void(const QString&)> done) {
    QPointer<QObject> guard(ctx);
    QThread* t = QThread::create([guard, work = std::move(work), done = std::move(done)]() mutable {
        QString err;
        try {
            work();
        } catch (const std::exception& e) {
            err = QString::fromUtf8(e.what());
        } catch (...) {
            err = QString::fromUtf8(tl("Неизвестная ошибка"));
        }
        // Проверка guard выполняется уже в потоке интерфейса, поэтому безопасна
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [guard, done, err]() {
                if (guard) done(err);
            },
            Qt::QueuedConnection);
    });
    QObject::connect(t, &QThread::finished, t, &QObject::deleteLater);
    t->start();
}
