#include <QApplication>
#include <QCoreApplication>
#include <QFont>
#include <QIcon>
#include <QLibraryInfo>
#include <QTranslator>
#include <QMessageBox>
#include <exception>

#include "Common.h"
#include "MainWindow.h"
#include "QtTranslation.h"
#include "Theme.h"
#include "launcher.hpp"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Slac Launcher");
    QApplication::setOrganizationName("Slac");
    QApplication::setWindowIcon(QIcon(":/logo.png"));  // иконка окон и панели задач
    QApplication::setFont(QFont("Segoe UI", 10));
    app.setStyleSheet(appStyleSheet());

    try {
        httpInit();
        // Данные лежат рядом с exe (папка data). Можно переопределить переменной LAUNCHER_HOME.
        const QString env = qEnvironmentVariable("LAUNCHER_HOME");
        fs::path root = env.isEmpty()
                            ? fs::path(QCoreApplication::applicationDirPath().toStdWString()) / "data"
                            : fs::path(env.toStdWString());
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
