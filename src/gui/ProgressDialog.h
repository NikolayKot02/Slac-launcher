#pragma once
#include <QDialog>
#include <QElapsedTimer>

class QLabel;
class QProgressBar;
class QPushButton;

class ProgressDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProgressDialog(QWidget* parent = nullptr);
    void setProgress(long long done, long long total, const QString& stage);
    void setTitle(const QString& title);

signals:
    void cancelRequested();

public slots:
    void reject() override;

private:
    QLabel* heading_ = nullptr;
    QLabel* stage_ = nullptr;
    QLabel* percent_ = nullptr;
    QLabel* details_ = nullptr;
    QProgressBar* bar_ = nullptr;
    QPushButton* cancel_ = nullptr;
    QElapsedTimer timer_;
    bool cancelling_ = false;
};
