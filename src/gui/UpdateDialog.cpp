#include "UpdateDialog.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "Async.h"
#include "Common.h"
#include "launcher.hpp"

namespace {
QString sizeMb(long long b) { return QString::number(b / 1048576.0, 'f', 1) + T(" МБ"); }
}  // namespace

UpdateDialog::UpdateDialog(const ReleaseInfo& release, bool canInstall, QWidget* parent)
    : QDialog(parent), rel_(release),
      done_(std::make_shared<std::atomic<long long>>(0)), cancel_(std::make_shared<std::atomic<bool>>(false)) {
    setWindowTitle(T("Обновление лаунчера"));
    resize(640, 560);
    installed_ = QFileInfo::exists(QCoreApplication::applicationDirPath() + "/unins000.exe");

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 20);
    root->setSpacing(8);
    root->addWidget(makeLabel(QString(T("Доступна новая версия %1")).arg(qs(rel_.version)), "title"));
    QString sub = T("У вас: ") + QString::fromUtf8(kAppVersion);
    if (rel_.publishedAt.size() >= 10) sub += T("   •   выпущена ") + qs(rel_.publishedAt.substr(0, 10));
    root->addWidget(makeLabel(sub, "muted"));
    if (!rel_.name.empty() && rel_.name != rel_.tag) root->addWidget(makeLabel(qs(rel_.name), "h2"));

    auto* notes = new QTextBrowser;
    notes->setOpenExternalLinks(true);
    if (rel_.notes.empty()) notes->setPlainText(T("Описание релиза не указано."));
    else notes->setMarkdown(qs(rel_.notes));
    root->addWidget(notes, 1);

    if (!rel_.pageUrl.empty()) {
        auto* link = makeLabel(QString("<a href=\"%1\" style=\"color:#8b9bff\">%2</a>")
                                   .arg(qs(rel_.pageUrl).toHtmlEscaped(), T("Открыть релиз на GitHub")),
                               "small");
        link->setTextFormat(Qt::RichText);
        link->setOpenExternalLinks(true);
        root->addWidget(link);
    }

    status_ = makeLabel("", "small");
    status_->setWordWrap(true);
    root->addWidget(status_);
    bar_ = new QProgressBar;
    bar_->setRange(0, 1000);
    bar_->setTextVisible(false);
    bar_->hide();
    root->addWidget(bar_);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    laterBtn_ = new QPushButton(T("Позже"));
    downloadBtn_ = new QPushButton(T("Скачать"));
    downloadBtn_->setProperty("variant", "primary");
    downloadBtn_->setMinimumWidth(150);
    buttons->addWidget(laterBtn_);
    buttons->addWidget(downloadBtn_);
    root->addLayout(buttons);

    // что будем качать
    const bool useSetup = !rel_.setupUrl.empty() && (installed_ || rel_.portableUrl.empty());
    const bool usePortable = !useSetup && !rel_.portableUrl.empty();
    if (!useSetup && !usePortable) {
        downloadBtn_->setEnabled(false);
        status_->setText(T("В этом релизе нет файлов для Windows — скачайте вручную со страницы релиза."));
    } else if (!canInstall && useSetup) {
        downloadBtn_->setEnabled(false);
        status_->setText(T("Сначала закройте игру или дождитесь конца загрузки — для установки лаунчер закроется."));
    } else if (useSetup) {
        status_->setText(QString(T("Скачается установщик %1 (%2). После загрузки он запустится, а лаунчер закроется."))
                             .arg(qs(rel_.setupName), sizeMb(rel_.setupSize)));
    } else {
        status_->setText(QString(T("У вас портативная версия: скачается архив %1 (%2). Распакуйте его поверх папки лаунчера."))
                             .arg(qs(rel_.portableName), sizeMb(rel_.portableSize)));
    }

    timer_ = new QTimer(this);
    timer_->setInterval(100);
    connect(timer_, &QTimer::timeout, this, [this] {
        const long long d = done_->load();
        if (total_ > 0) bar_->setValue(static_cast<int>(std::min<long long>(1000, d * 1000 / total_)));
        status_->setText(QString(T("Скачиваю... %1 из %2")).arg(sizeMb(d), sizeMb(total_)));
    });
    connect(laterBtn_, &QPushButton::clicked, this, &UpdateDialog::reject);
    connect(downloadBtn_, &QPushButton::clicked, this, [this] { download(); });
}

void UpdateDialog::download() {
    if (downloading_) return;
    const bool useSetup = !rel_.setupUrl.empty() && (installed_ || rel_.portableUrl.empty());
    const std::string url = useSetup ? rel_.setupUrl : rel_.portableUrl;
    const QString name = qs(useSetup ? rel_.setupName : rel_.portableName);
    total_ = useSetup ? rel_.setupSize : rel_.portableSize;

    // установщик — во временную папку, архив — в «Загрузки», чтобы пользователь его нашёл
    const QString dir = useSetup
                            ? QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/SlacLauncher-update"
                            : QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QDir().mkpath(dir);
    target_ = dir + "/" + name;

    downloading_ = true;
    cancel_->store(false);
    done_->store(0);
    downloadBtn_->setEnabled(false);
    laterBtn_->setText(T("Отмена"));
    bar_->setValue(0);
    bar_->show();
    timer_->start();

    const fs::path dst = target_.toStdWString();
    auto done = done_;
    auto cancel = cancel_;
    runAsync(
        this, [url, dst, done, cancel]() { downloadFile(url, dst, [done](long long n) { *done += n; }, cancel.get()); },
        [this](const QString& err) { finished(err); });
}

void UpdateDialog::finished(const QString& err) {
    downloading_ = false;
    timer_->stop();
    laterBtn_->setText(T("Позже"));
    if (err == QString::fromUtf8(kCancelled)) {
        bar_->hide();
        downloadBtn_->setEnabled(true);
        status_->setText(T("Загрузка отменена"));
        return;
    }
    if (!err.isEmpty()) {
        bar_->hide();
        downloadBtn_->setEnabled(true);
        status_->setText(T("Не удалось скачать: ") + err);
        return;
    }
    bar_->setValue(1000);

    if (target_.endsWith(".exe", Qt::CaseInsensitive)) {
        status_->setText(T("Запускаю установщик..."));
        if (!QProcess::startDetached(target_, {})) {
            status_->setText(T("Не удалось запустить установщик: ") + target_);
            downloadBtn_->setEnabled(true);
            return;
        }
        // установщик заменит файлы лаунчера — освобождаем их
        accept();
        QCoreApplication::quit();
        return;
    }
    // портативная версия: показываем скачанный архив
    status_->setText(T("Скачано: ") + QDir::toNativeSeparators(target_));
    QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(target_)});
    downloadBtn_->setText(T("Готово"));
}

void UpdateDialog::reject() {
    if (downloading_) {
        cancel_->store(true);
        status_->setText(T("Отменяю..."));
        return;
    }
    QDialog::reject();
}
