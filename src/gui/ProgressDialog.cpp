#include "ProgressDialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

#include "Common.h"

namespace {
QString formatBytes(double b) {
    if (b >= 1024.0 * 1024.0 * 1024.0) return QString::number(b / (1024.0 * 1024.0 * 1024.0), 'f', 2) + T(" ГБ");
    if (b >= 1024.0 * 1024.0) return QString::number(b / (1024.0 * 1024.0), 'f', 1) + T(" МБ");
    return QString::number(b / 1024.0, 'f', 0) + T(" КБ");
}

QString formatTime(qint64 sec) {
    sec = std::max<qint64>(sec, 0);
    return QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0'));
}
}  // namespace

ProgressDialog::ProgressDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(T("Загрузка"));
    setWindowModality(Qt::ApplicationModal);
    // без кнопки закрытия в заголовке: прервать можно только кнопкой «Отмена»
    setWindowFlags(Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint);
    setFixedWidth(480);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 22);
    root->setSpacing(10);

    heading_ = makeLabel(T("Загрузка файлов"), "h2");
    root->addWidget(heading_);
    stage_ = makeLabel(T("Подготовка..."), "muted");
    root->addWidget(stage_);

    percent_ = makeLabel("0%", "percent");
    percent_->setAlignment(Qt::AlignCenter);
    root->addWidget(percent_);

    bar_ = new QProgressBar;
    bar_->setRange(0, 1000);
    bar_->setValue(0);
    bar_->setTextVisible(false);
    root->addWidget(bar_);

    details_ = makeLabel("", "small");
    details_->setAlignment(Qt::AlignCenter);
    root->addWidget(details_);

    auto* row = new QHBoxLayout;
    row->addStretch();
    cancel_ = new QPushButton(T("Отмена"));
    row->addWidget(cancel_);
    root->addSpacing(6);
    root->addLayout(row);

    connect(cancel_, &QPushButton::clicked, this, [this] { reject(); });
}

void ProgressDialog::reject() {
    if (cancelling_) return;
    cancelling_ = true;
    cancel_->setEnabled(false);
    cancel_->setText(T("Отмена..."));
    stage_->setText(T("Останавливаю загрузку..."));
    emit cancelRequested();
}

void ProgressDialog::setProgress(long long done, long long total, const QString& stage) {
    if (total <= 0) return;
    if (!timer_.isValid()) timer_.start();
    if (!cancelling_) stage_->setText(stage);

    const double frac = std::min(1.0, static_cast<double>(done) / static_cast<double>(total));
    bar_->setValue(static_cast<int>(frac * 1000));
    percent_->setText(QString::number(static_cast<int>(frac * 100)) + "%");

    QString info = formatBytes(static_cast<double>(done)) + " / " + formatBytes(static_cast<double>(total));
    const double secs = timer_.elapsed() / 1000.0;
    if (secs > 1.0 && done > 0) {
        const double speed = static_cast<double>(done) / secs;  // средняя скорость с начала загрузки
        info += QStringLiteral("   •   ") + formatBytes(speed) + T("/с");
        info += T("   •   осталось ~") + formatTime(static_cast<qint64>((total - done) / speed));
    }
    details_->setText(info);
}

void ProgressDialog::setTitle(const QString& title) {
    setWindowTitle(title);
    heading_->setText(title);
}
