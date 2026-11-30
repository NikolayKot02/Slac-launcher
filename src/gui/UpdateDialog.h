#pragma once
#include <QDialog>
#include <atomic>
#include <memory>
#include "updater.hpp"

class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;

// Окно «Доступна новая версия»: описание релиза, кнопки «Скачать» и «Позже».
// «Скачать» качает установщик с GitHub, запускает его и закрывает лаунчер.
// Портативная версия (без установщика рядом) качает zip и показывает его в папке.
class UpdateDialog : public QDialog {
    Q_OBJECT
public:
    // canInstall = false, если сейчас нельзя закрывать лаунчер (идёт игра или загрузка)
    UpdateDialog(const ReleaseInfo& release, bool canInstall, QWidget* parent = nullptr);

public slots:
    void reject() override;  // во время загрузки — отменить её

private:
    void download();
    void finished(const QString& err);

    ReleaseInfo rel_;
    bool installed_ = false;  // лаунчер поставлен установщиком (рядом есть unins000.exe)
    bool downloading_ = false;
    QString target_;          // куда качаем
    long long total_ = 0;
    std::shared_ptr<std::atomic<long long>> done_;
    std::shared_ptr<std::atomic<bool>> cancel_;

    QLabel* status_ = nullptr;
    QProgressBar* bar_ = nullptr;
    QPushButton* downloadBtn_ = nullptr;
    QPushButton* laterBtn_ = nullptr;
    QTimer* timer_ = nullptr;
};
