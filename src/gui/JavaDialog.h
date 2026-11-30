#pragma once
#include <QDialog>
#include <vector>
#include "launcher.hpp"

class QLabel;
class QListWidget;
class QPushButton;

// Установка Java из лаунчера: рантаймы Mojang (Java 8, 16, 17, 21, 25...).
// В режиме выбора возвращает путь к javaw выбранной установленной Java.
class JavaDialog : public QDialog {
    Q_OBJECT
public:
    JavaDialog(Launcher& launcher, bool selectMode, QWidget* parent = nullptr, int recommendedMajor = 0);
    QString selectedPath() const { return selected_; }

private:
    void refresh();
    void render();
    void install();
    void remove();
    void updateButtons();
    const JavaRuntime* current() const;

    Launcher& L;
    bool selectMode_;
    int recommended_;
    bool busy_ = false;
    std::vector<JavaRuntime> runtimes_;
    QString selected_;

    QListWidget* list_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* installBtn_ = nullptr;
    QPushButton* removeBtn_ = nullptr;
    QPushButton* folderBtn_ = nullptr;
    QPushButton* useBtn_ = nullptr;
};
