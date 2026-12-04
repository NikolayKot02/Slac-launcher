#pragma once
#include <QDialog>
#include <QElapsedTimer>

class QLabel;
class QProgressBar;
class QPushButton;

// Отдельное окно с процентами загрузки. Закрывается кодом (hide), а не пользователем:
// Esc и «Отмена» только просят прервать загрузку (сигнал cancelRequested).
class ProgressDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProgressDialog(QWidget* parent = nullptr);
    void setProgress(long long done, long long total, const QString& stage);
    // Заголовок окна и крупная надпись сверху (по умолчанию «Загрузка файлов»)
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
