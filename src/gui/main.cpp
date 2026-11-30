#include <QApplication>
#include <QCoreApplication>
#include <QFont>
#include <QIcon>
#include <QLibraryInfo>
#include <QTranslator>
#include <QMessageBox>
#include <QStandardPaths>
#include <exception>
#include <fstream>

#include "Common.h"
#include "MainWindow.h"
#include "QtTranslation.h"
#include "Theme.h"
#include "launcher.hpp"

// Можно ли писать в папку (создаёт её при необходимости)
static bool canWrite(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) return false;
    const fs::path probe = dir / ".slac-write-test";
    bool ok = false;
    {
        std::ofstream f(probe);
        ok = f.good();
    }
    fs::remove(probe, ec);
    return ok;
}

// Где хранить сборки, аккаунты и настройки:
//  1) переменная LAUNCHER_HOME, если задана;
//  2) папка data рядом с exe — портативный режим (zip-версия, установка в свою папку);
//  3) если туда писать нельзя (установка в Program Files) — %APPDATA%\Slac\Slac Launcher.
static fs::path dataRoot() {
    const QString env = qEnvironmentVariable("LAUNCHER_HOME");
    if (!env.isEmpty()) return fs::path(env.toStdWString());
    const fs::path portable = fs::path(QCoreApplication::applicationDirPath().toStdWString()) / "data";
    if (canWrite(portable)) return portable;
    return fs::path(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation).toStdWString());
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Slac Launcher");
    QApplication::setOrganizationName("Slac");
    QApplication::setWindowIcon(QIcon(":/logo.png"));  // иконка окон и панели задач
    QApplication::setFont(QFont("Segoe UI", 10));
    app.setStyleSheet(appStyleSheet());

    try {
        httpInit();
        const fs::path root = dataRoot();
        Launcher launcher(root);  // здесь же выбирается язык (config.json или язык системы)

        applyQtTranslation(qs(currentLanguage()));  // стандартные кнопки Qt
        MainWindow window(launcher);
        window.show();
        return app.exec();
    } catch (const std::exception& e) {
        QMessageBox::critical(nullptr, "Slac Launcher", qs(e.what()));
        return 1;
    }
}
