#include "ExportDialog.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cstring>
#include <memory>

#include "Async.h"
#include "Common.h"
#include "modpack.hpp"

namespace {
PackFormat formatOf(int id) { return id == 1 ? PackFormat::CurseForge : id == 2 ? PackFormat::Slac : PackFormat::Modrinth; }
QString cleanFileName(QString s) {
    static const QString bad = QStringLiteral("\\/:*?\"<>|");
    for (auto& c : s)
        if (bad.contains(c)) c = '_';
    return s.trimmed().isEmpty() ? QStringLiteral("pack") : s.trimmed();
}
}  // namespace

ExportDialog::ExportDialog(Launcher& launcher, const Instance& instance, QWidget* parent)
    : QDialog(parent), L(launcher), inst_(instance) {
    setWindowTitle(T("Экспорт сборки"));
    setMinimumWidth(600);
    resize(660, 760);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 20);
    root->setSpacing(8);
    root->addWidget(makeLabel(T("Экспорт сборки"), "title"));
    root->addWidget(makeLabel(qs(inst_.name) + QStringLiteral("  •  Minecraft ") + qs(inst_.mcVersion) + QStringLiteral("  •  ") +
                                  loaderName(inst_.loader),
                              "muted"));
    root->addSpacing(6);

    // формат
    root->addWidget(makeLabel(T("Формат"), "muted"));
    format_ = new QButtonGroup(this);
    struct F { const char* title; const char* hint; };
    const F formats[] = {
        {"Modrinth (.mrpack)", "Моды с Modrinth записываются ссылками, остальное кладётся в архив. Открывается в Modrinth App, Prism и других лаунчерах."},
        {"CurseForge (.zip)", "Моды с CurseForge записываются ссылками, остальное кладётся в архив. Открывается в CurseForge App, Prism и других лаунчерах."},
        {"Slac Launcher (.slacpack)", "Вся сборка целиком, со всеми файлами и настройками — для переноса между лаунчерами Slac."},
    };
    for (int i = 0; i < 3; i++) {
        auto* rb = new QRadioButton(QString::fromUtf8(formats[i].title));
        format_->addButton(rb, i);
        root->addWidget(rb);
        auto* h = makeLabel(T(formats[i].hint), "small");
        h->setWordWrap(true);
        h->setContentsMargins(24, 0, 0, 4);
        root->addWidget(h);
    }
    format_->button(0)->setChecked(true);
    root->addSpacing(4);

    // данные сборки
    auto* grid = new QHBoxLayout;
    auto field = [&](const QString& label, QLineEdit*& edit, const QString& value, int stretch) {
        auto* v = new QVBoxLayout;
        v->setSpacing(4);
        v->addWidget(makeLabel(label, "muted"));
        edit = new QLineEdit(value);
        v->addWidget(edit);
        grid->addLayout(v, stretch);
    };
    field(T("Название"), name_, qs(inst_.name), 3);
    field(T("Версия сборки"), version_, QStringLiteral("1.0.0"), 1);
    field(T("Автор"), author_, QString(), 2);
    root->addLayout(grid);
    root->addSpacing(4);

    // что включить: дерево папок и файлов сборки с галочками
    root->addWidget(makeLabel(T("Что включить в экспорт"), "muted"));
    auto* treeHint = makeLabel(T("Снимите галочки с папок и файлов, которые не нужно экспортировать. Папку можно раскрыть стрелкой. "
                                 "Логи, скриншоты и отчёты о вылетах не экспортируются никогда."),
                               "small");
    treeHint->setWordWrap(true);
    root->addWidget(treeHint);
    tree_ = new QTreeWidget;
    tree_->setHeaderHidden(true);
    tree_->setMinimumHeight(220);
    tree_->setUniformRowHeights(true);
    root->addWidget(tree_, 1);
    fillTree(nullptr, QString(), Qt::Checked);
    connect(tree_, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* it) {
        // папки раскрываются лениво: при первом раскрытии вместо заглушки — содержимое
        if (it->childCount() == 1 && it->child(0)->data(0, Qt::UserRole).toString().isEmpty()) {
            delete it->takeChild(0);
            const Qt::CheckState st = it->checkState(0) == Qt::Unchecked ? Qt::Unchecked : Qt::Checked;
            fillTree(it, it->data(0, Qt::UserRole).toString(), st);
        }
    });

    status_ = makeLabel("", "small");
    status_->setWordWrap(true);
    root->addWidget(status_);
    progress_ = new QProgressBar;
    progress_->setRange(0, 0);
    progress_->setTextVisible(false);
    progress_->hide();
    root->addWidget(progress_);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancel = new QPushButton(T("Закрыть"));
    exportBtn_ = new QPushButton(T("Экспортировать"));
    exportBtn_->setProperty("variant", "primary");
    exportBtn_->setMinimumWidth(160);
    buttons->addWidget(cancel);
    buttons->addWidget(exportBtn_);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(exportBtn_, &QPushButton::clicked, this, [this] { run(); });
}

// Окно «Сохранить как»: открывается в последней папке экспорта (сначала — Рабочий стол),
// имя файла — название сборки с расширением формата. Пусто — пользователь передумал.
QString ExportDialog::askSavePath() {
    const PackFormat f = formatOf(format_->checkedId());
    const QString ext = QString::fromLatin1(packExtension(f));
    const QString filter = f == PackFormat::Modrinth   ? QStringLiteral("Modrinth (*.mrpack)")
                           : f == PackFormat::CurseForge ? QStringLiteral("CurseForge (*.zip)")
                                                         : QStringLiteral("Slac Launcher (*.slacpack)");
    QSettings settings;
    QString dir = settings.value("export/lastDir").toString();
    if (dir.isEmpty() || !QFileInfo(dir).isDir()) dir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QString p = QFileDialog::getSaveFileName(this, T("Куда сохранить"), dir + "/" + cleanFileName(name_->text()) + ext, filter);
    if (p.isEmpty()) return {};
    if (!p.endsWith(ext, Qt::CaseInsensitive)) p += ext;
    settings.setValue("export/lastDir", QFileInfo(p).absolutePath());
    return QDir::toNativeSeparators(p);
}

void ExportDialog::run() {
    if (busy_) return;
    const QString path = askSavePath();  // Windows сам спросит, заменить ли существующий файл
    if (path.isEmpty()) return;
    PackExportOptions opt;
    opt.format = formatOf(format_->checkedId());
    opt.outFile = fs::path(path.toStdWString());
    opt.name = ss(name_->text().trimmed());
    opt.version = ss(version_->text().trimmed());
    opt.author = ss(author_->text().trimmed());
    // миры решает дерево (папка saves по умолчанию снята), поэтому здесь saves не отбрасываем
    opt.includeWorlds = true;
    for (int i = 0; i < tree_->topLevelItemCount(); i++) collectExcluded(tree_->topLevelItem(i), opt.exclude);
    busy_ = true;
    exportBtn_->setEnabled(false);
    progress_->show();
    status_->setText(T("Экспортирую..."));
    QPointer<ExportDialog> self(this);
    auto post = [self](const std::string& msg) {
        const QString q = qs(msg);
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, q] {
                if (self) self->status_->setText(q);
            },
            Qt::QueuedConnection);
    };
    auto res = std::make_shared<PackExportResult>();
    const Instance inst = inst_;
    const ModApi api{L.curseforgeKey()};
    runAsync(
        this, [inst, opt, api, res, post]() { *res = exportPack(inst, opt, api, post); },
        [this, res, opt](const QString& err) {
            busy_ = false;
            exportBtn_->setEnabled(true);
            progress_->hide();
            if (!err.isEmpty()) {
                status_->setText(T("Ошибка: ") + err);
                return;
            }
            const QString file = QString::fromStdWString(opt.outFile.wstring());
            QString text = opt.format == PackFormat::Slac
                               ? QString(T("Готово: в архиве %1 файлов.")).arg(res->bundled)
                               : QString(T("Готово: %1 файлов ссылками, %2 — в архиве.")).arg(res->linked).arg(res->bundled);
            status_->setText(text);
            QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(file)});
        });
}

// Добавляет в дерево содержимое папки rel (пусто — корень .minecraft). Папкам ставится заглушка,
// чтобы у них была стрелка, а настоящее содержимое подгружается при раскрытии.
void ExportDialog::fillTree(QTreeWidgetItem* parent, const QString& rel, Qt::CheckState state) {
    const fs::path dir = inst_.gameDir() / fs::path(rel.toStdWString());
    std::error_code ec;
    if (!fs::exists(dir, ec)) return;
    std::vector<std::pair<QString, bool>> entries;  // имя, папка
    for (auto& e : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec))
        entries.push_back({QString::fromStdWString(e.path().filename().wstring()), e.is_directory(ec)});
    std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) return a.second;  // сначала папки
        return a.first.compare(b.first, Qt::CaseInsensitive) < 0;
    });
    const QIcon dirIcon = style()->standardIcon(QStyle::SP_DirIcon);
    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);
    for (auto& [name, isDir] : entries) {
        const QString path = rel.isEmpty() ? name : rel + "/" + name;
        if (isAlwaysExcludedFromExport(ss(path))) continue;
        auto* it = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree_);
        it->setText(0, name);
        it->setIcon(0, isDir ? dirIcon : fileIcon);
        it->setData(0, Qt::UserRole, path);
        Qt::ItemFlags fl = it->flags() | Qt::ItemIsUserCheckable;
        if (isDir) fl |= Qt::ItemIsAutoTristate;
        it->setFlags(fl);
        // миры по умолчанию не экспортируются
        it->setCheckState(0, (rel.isEmpty() && name == "saves") ? Qt::Unchecked : state);
        if (isDir) {
            fs::directory_iterator inside(dir / fs::path(name.toStdWString()), ec);
            if (!ec && inside != fs::directory_iterator()) new QTreeWidgetItem(it);  // заглушка для стрелки
        }
    }
}

// Снятые галочки -> пути исключений. Частично отмеченная папка — смотрим внутрь.
void ExportDialog::collectExcluded(QTreeWidgetItem* item, std::vector<std::string>& out) const {
    const QString path = item->data(0, Qt::UserRole).toString();
    if (path.isEmpty()) return;  // заглушка
    const Qt::CheckState st = item->checkState(0);
    if (st == Qt::Unchecked) {
        out.push_back(ss(path));
        return;
    }
    if (st == Qt::PartiallyChecked)
        for (int i = 0; i < item->childCount(); i++) collectExcluded(item->child(i), out);
}
