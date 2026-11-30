#pragma once
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QString>
#include <QTranslator>

// Перевод стандартных кнопок и диалогов Qt (Да/Нет, Отмена, выбор файла).
// Можно вызывать повторно — прежний перевод снимается.
inline void applyQtTranslation(const QString& lang) {
    static QTranslator* tr = nullptr;
    if (tr) {
        QCoreApplication::removeTranslator(tr);
        delete tr;
        tr = nullptr;
    }
    if (lang == "en") return;  // Qt и так на английском
    auto* t = new QTranslator;
    const QString name = "qtbase_" + lang;
    if (t->load(name, QCoreApplication::applicationDirPath() + "/translations") ||
        t->load(name, QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(t);
        tr = t;
    } else {
        delete t;
    }
}
