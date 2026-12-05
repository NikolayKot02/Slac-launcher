#pragma once
#include <QDialog>
#include <atomic>
#include <memory>
#include "updater.hpp"

class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;

class UpdateDialog : public QDialog {
    Q_OBJECT
public:
    UpdateDialog(const ReleaseInfo& release, bool canInstall, QWidget* parent = nullptr);

public slots:
    void reject() override;

private:
    void download();
    void finished(const QString& err);

    ReleaseInfo rel_;
    bool installed_ = false;
    bool downloading_ = false;
    QString target_;
    long long total_ = 0;
    std::shared_ptr<std::atomic<long long>> done_;
    std::shared_ptr<std::atomic<bool>> cancel_;

    QLabel* status_ = nullptr;
    QProgressBar* bar_ = nullptr;
    QPushButton* downloadBtn_ = nullptr;
    QPushButton* laterBtn_ = nullptr;
    QTimer* timer_ = nullptr;
};
