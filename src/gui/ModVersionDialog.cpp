#include "ModVersionDialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <memory>

#include "Async.h"
#include "Common.h"

QString versionTypeLabel(const std::string& type) {
    if (type == "beta") return T("Бета");
    if (type == "alpha") return T("Альфа");
    return T("Релиз");
}

QString versionText(const ModVersion& v) {
    QStringList parts;
    parts << qs(v.name) << versionTypeLabel(v.type);
    if (v.date.size() >= 10) parts << qs(v.date.substr(0, 10));
    return parts.join(QStringLiteral("  •  "));
}

ModVersionDialog::ModVersionDialog(Launcher& launcher, const Instance& instance, ContentType type,
                                   const InstalledItem& item, QWidget* parent)
    : QDialog(parent), L(launcher), inst_(instance), type_(type), item_(item) {
    setWindowTitle(T("Изменить версию — ") + qs(item_.displayTitle()));
    resize(620, 560);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 18);
    root->setSpacing(8);
    auto* title = makeLabel(qs(item_.displayTitle()), "h2");
    title->setWordWrap(true);
    root->addWidget(title);
    root->addWidget(makeLabel(T("Установлена: ") + (item_.version.empty() ? qs(item_.baseName()) : qs(item_.version)),
                              "muted"));
    root->addWidget(makeLabel(QString(T("Показаны версии для Minecraft %1 (%2)"))
                                  .arg(qs(inst_.mcVersion), loaderName(inst_.loader)),
                              "small"));
    root->addSpacing(4);

    list_ = new QListWidget;
    list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    root->addWidget(list_, 1);
    status_ = makeLabel("", "small");
    status_->setWordWrap(true);
    root->addWidget(status_);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancel = new QPushButton(T("Отмена"));
    ok_ = new QPushButton(T("Установить эту версию"));
    ok_->setProperty("variant", "primary");
    ok_->setEnabled(false);
    buttons->addWidget(cancel);
    buttons->addWidget(ok_);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok_, &QPushButton::clicked, this, &ModVersionDialog::accept);
    connect(list_, &QListWidget::itemActivated, this, &ModVersionDialog::accept);  // двойной клик или Enter
    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) { ok_->setEnabled(row >= 0); });
    load();
}

void ModVersionDialog::load() {
    status_->setText(T("Загружаю версии..."));
    auto res = std::make_shared<std::vector<ModVersion>>();
    const ModApi api{L.curseforgeKey()};
    const Instance inst = inst_;
    const ContentType type = type_;
    const ModSource src = item_.source;
    const std::string id = item_.projectId;
    runAsync(
        this, [res, api, inst, type, src, id]() { *res = listModVersions(src, type, inst, id, api); },
        [this, res](const QString& err) {
            if (!err.isEmpty()) {
                status_->setText(T("Не удалось загрузить версии: ") + err);
                return;
            }
            versions_ = std::move(*res);
            fill();
        });
}

void ModVersionDialog::fill() {
    list_->clear();
    if (versions_.empty()) {
        status_->setText(QString(T("Нет версий под Minecraft %1 (%2)")).arg(qs(inst_.mcVersion), loaderName(inst_.loader)));
        return;
    }
    int current = -1;
    for (size_t i = 0; i < versions_.size(); i++) {
        const ModVersion& v = versions_[i];
        const bool installed = v.id == item_.versionId || v.fileName == item_.baseName();
        QString text = versionText(v);
        if (installed) {
            text = QStringLiteral("✓ ") + text + T("  (установлена)");
            current = static_cast<int>(i);
        }
        if (v.url.empty()) text += T("  — скачать можно только с сайта");
        auto* it = new QListWidgetItem(text, list_);
        it->setToolTip(qs(v.fileName));
        it->setSizeHint(QSize(0, 36));
        if (installed) {
            QFont f = it->font();
            f.setBold(true);
            it->setFont(f);
        }
    }
    list_->setCurrentRow(current >= 0 ? current : qMax(0, defaultVersionIndex(versions_)));
    status_->setText(QString(T("Версий: %1. Выберите нужную и нажмите «Установить эту версию».")).arg(versions_.size()));
}

void ModVersionDialog::accept() {
    const int row = list_->currentRow();
    if (row < 0 || row >= static_cast<int>(versions_.size())) return;
    selected_ = versions_[static_cast<size_t>(row)];
    QDialog::accept();
}
