#pragma once
#include <QDialog>
#include "launcher.hpp"

class QLabel;
class QLineEdit;
class QSpinBox;

// Общие настройки: путь к Java, память по умолчанию, Client ID для входа через Microsoft
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(Launcher& launcher, QWidget* parent = nullptr);
    // Язык поменялся (уже применён) — окна нужно пересобрать
    bool languageChanged() const { return languageChanged_; }

private:
    void save();
    Launcher& L;
    QLineEdit* java_ = nullptr;
    QSpinBox* memory_ = nullptr;
    QLineEdit* clientId_ = nullptr;
    QLineEdit* cfKey_ = nullptr;
    QString lang_;  // выбранный язык (ещё не сохранён)
    QLabel* langLabel_ = nullptr;
    void pickLanguage();
    static QString languageName(const QString& code);
    bool languageChanged_ = false;
};
