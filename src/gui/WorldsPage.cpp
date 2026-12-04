#include "WorldsPage.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

#include "Common.h"
#include "GameLog.h"
#include "ImageUtil.h"
#include "InstanceDialog.h"

namespace {
QString gameModeName(int mode, bool hardcore) {
    if (hardcore) return T("Хардкор");
    switch (mode) {
        case 0: return T("Выживание");
        case 1: return T("Творчество");
        case 2: return T("Приключение");
        case 3: return T("Наблюдение");
    }
    return {};
}

// Строка списка: иконка | название (жирным), подпись под ним
QWidget* makeRow(const QPixmap& icon, const QString& title, const QString& subtitle) {
    auto* row = new QWidget;
    row->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(10, 6, 12, 6);
    h->setSpacing(12);
    auto* ic = new QLabel;
    ic->setFixedSize(40, 40);
    ic->setPixmap(icon);
    h->addWidget(ic);
    auto* v = new QVBoxLayout;
    v->setSpacing(1);
    auto* t = new ElidedLabel(title);
    QFont f = t->font();
    f.setBold(true);
    t->setFont(f);
    auto* s = new ElidedLabel(subtitle);
    s->setProperty("role", "small");
    v->addWidget(t);
    v->addWidget(s);
    h->addLayout(v, 1);
    return row;
}

QVBoxLayout* sideColumn(QHBoxLayout* root) {
    auto* side = new QVBoxLayout;
    side->setSpacing(8);
    auto* wrap = new QWidget;
    wrap->setLayout(side);
    wrap->setFixedWidth(210);
    root->addWidget(wrap);
    return side;
}
}  // namespace

// ======================================================================
// Миры
// ======================================================================

WorldsPage::WorldsPage(Launcher& launcher, Instance* inst, QWidget* parent) : QWidget(parent), L(launcher), inst_(inst) {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    auto* side = sideColumn(root);
    addBtn_ = new QPushButton(T("Добавить мир"));
    addBtn_->setProperty("variant", "primary");
    renameBtn_ = new QPushButton(T("Переименовать"));
    copyBtn_ = new QPushButton(T("Копировать"));
    deleteBtn_ = new QPushButton(T("Удалить"));
    deleteBtn_->setProperty("variant", "danger");
    packsBtn_ = new QPushButton(T("Наборы данных"));
    exportBtn_ = new QPushButton(T("Сохранить в zip"));
    auto* folderBtn = new QPushButton(T("Папка с мирами"));
    for (auto* b : {addBtn_, renameBtn_, copyBtn_, deleteBtn_}) {
        b->setMinimumHeight(38);
        side->addWidget(b);
    }
    side->addSpacing(8);
    side->addWidget(makeSeparator());
    side->addSpacing(8);
    for (auto* b : {packsBtn_, exportBtn_, folderBtn}) {
        b->setMinimumHeight(38);
        side->addWidget(b);
    }
    side->addSpacing(8);
    hint_ = makeLabel("", "small");
    hint_->setWordWrap(true);
    side->addWidget(hint_);
    side->addStretch();

    auto* right = new QVBoxLayout;
    right->setSpacing(8);
    count_ = makeLabel(T("Миры"), "h2");
    right->addWidget(count_);
    list_ = new QListWidget;
    list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list_->setContextMenuPolicy(Qt::CustomContextMenu);
    right->addWidget(list_, 1);
    status_ = makeLabel("", "small");
    status_->setWordWrap(true);
    right->addWidget(status_);
    root->addLayout(right, 1);

    connect(addBtn_, &QPushButton::clicked, this, [this] {
        QMenu menu(this);
        QAction* fromZip = menu.addAction(T("Из архива (.zip)..."));
        QAction* fromDir = menu.addAction(T("Из папки..."));
        QAction* chosen = menu.exec(addBtn_->mapToGlobal(QPoint(0, addBtn_->height())));
        if (chosen == fromZip) addWorld(false);
        else if (chosen == fromDir) addWorld(true);
    });
    connect(renameBtn_, &QPushButton::clicked, this, [this] { renameWorldDialog(); });
    connect(copyBtn_, &QPushButton::clicked, this, [this] { copySelected(); });
    connect(deleteBtn_, &QPushButton::clicked, this, [this] { deleteSelected(); });
    connect(packsBtn_, &QPushButton::clicked, this, [this] { openDataPacks(); });
    connect(exportBtn_, &QPushButton::clicked, this, [this] { exportSelected(); });
    connect(folderBtn, &QPushButton::clicked, this, [this] {
        const fs::path dir = worldsDir(*inst_);
        fs::create_directories(dir);
        QDesktopServices::openUrl(QUrl::fromLocalFile(qpath(dir)));
    });
    connect(list_, &QListWidget::currentRowChanged, this, [this] { updateButtons(); });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this] { openDataPacks(); });
    connect(list_, &QListWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (!list_->itemAt(pos)) return;
        list_->setCurrentItem(list_->itemAt(pos));
        QMenu menu(this);
        QAction* packs = menu.addAction(T("Наборы данных"));
        QAction* rename = menu.addAction(T("Переименовать..."));
        QAction* copy = menu.addAction(T("Копировать"));
        QAction* zip = menu.addAction(T("Сохранить в zip..."));
        QAction* folder = menu.addAction(T("Открыть папку"));
        menu.addSeparator();
        QAction* del = menu.addAction(T("Удалить"));
        for (QAction* a : {rename, copy, del, packs}) a->setEnabled(!gameRunning());
        QAction* chosen = menu.exec(list_->viewport()->mapToGlobal(pos));
        if (chosen == packs) openDataPacks();
        else if (chosen == rename) renameWorldDialog();
        else if (chosen == copy) copySelected();
        else if (chosen == zip) exportSelected();
        else if (chosen == del) deleteSelected();
        else if (chosen == folder && current() >= 0)
            QDesktopServices::openUrl(QUrl::fromLocalFile(qpath(worlds_[static_cast<size_t>(current())].dir)));
    });
    // пока идёт игра, миры не трогаем: игра держит их открытыми и перезапишет изменения
    connect(&GameLog::instance(), &GameLog::runningChanged, this, [this](const QString& name, bool) {
        if (name == qs(inst_->name)) updateButtons();
    });
    updateButtons();
}

void WorldsPage::ensureLoaded() {
    if (!loaded_) reload();
}

bool WorldsPage::gameRunning() const { return GameLog::instance().isRunning(qs(inst_->name)); }

int WorldsPage::current() const {
    auto* it = list_->currentItem();
    if (!it) return -1;
    const int i = it->data(Qt::UserRole).toInt();
    return i >= 0 && i < static_cast<int>(worlds_.size()) ? i : -1;
}

void WorldsPage::updateButtons() {
    const bool sel = current() >= 0, run = gameRunning();
    addBtn_->setEnabled(!run);
    renameBtn_->setEnabled(sel && !run);
    copyBtn_->setEnabled(sel && !run);
    deleteBtn_->setEnabled(sel && !run);
    packsBtn_->setEnabled(sel && !run);
    exportBtn_->setEnabled(sel);
    hint_->setText(run ? T("Игра запущена — закройте её, чтобы изменять миры.")
                       : T("Двойной клик по миру — его наборы данных. Удалённый мир попадает в корзину Windows."));
}

void WorldsPage::reload() {
    loaded_ = true;
    const QString keep = current() >= 0 ? qs(worlds_[static_cast<size_t>(current())].folder) : QString();
    worlds_ = listWorlds(*inst_);
    list_->clear();
    int select = 0;
    for (size_t i = 0; i < worlds_.size(); i++) {
        const WorldInfo& w = worlds_[i];
        QPixmap icon;
        if (w.hasIcon) {
            QImage img(qpath(w.dir / "icon.png"));
            if (!img.isNull()) icon = roundedPixmap(img, 40, devicePixelRatioF());
        }
        if (icon.isNull()) icon = avatarPixmap(qs(w.name), QColor("#2f7d4f"), 40);
        QStringList sub;
        if (qs(w.name) != qs(w.folder)) sub << qs(w.folder);
        if (!w.version.empty()) sub << "Minecraft " + qs(w.version);
        const QString mode = gameModeName(w.gameType, w.hardcore);
        if (!mode.isEmpty()) sub << mode;
        if (w.lastPlayed > 0) sub << QDateTime::fromMSecsSinceEpoch(w.lastPlayed).toString("dd.MM.yyyy HH:mm");
        auto* item = new QListWidgetItem(list_);
        item->setSizeHint(QSize(0, 56));
        item->setData(Qt::UserRole, static_cast<int>(i));
        list_->setItemWidget(item, makeRow(icon, qs(w.name), sub.join(QStringLiteral("  •  "))));
        if (qs(w.folder) == keep) select = static_cast<int>(i);
    }
    if (!worlds_.empty()) list_->setCurrentRow(select);
    count_->setText(QString(T("Миры: %1")).arg(worlds_.size()));
    status_->setText(worlds_.empty() ? T("Пока нет миров. Создайте мир в игре или добавьте готовый кнопкой «Добавить мир».") : QString());
    updateButtons();
}

void WorldsPage::addWorld(bool fromFolder) {
    QString src;
    const QString start = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (fromFolder) src = QFileDialog::getExistingDirectory(this, T("Папка мира"), start);
    else src = QFileDialog::getOpenFileName(this, T("Архив с миром"), start, T("Миры (*.zip);;Все файлы (*)"));
    if (src.isEmpty()) return;
    try {
        const std::string folder = importWorld(*inst_, fs::path(src.toStdWString()));
        reload();
        status_->setText(T("Мир добавлен: ") + qs(folder));
    } catch (const std::exception& e) {
        QMessageBox::warning(this, T("Добавить мир"), qs(e.what()));
    }
}

void WorldsPage::renameWorldDialog() {
    const int i = current();
    if (i < 0) return;
    const WorldInfo w = worlds_[static_cast<size_t>(i)];
    bool ok = false;
    const QString name = QInputDialog::getText(this, T("Переименовать мир"), T("Новое название мира:"), QLineEdit::Normal, qs(w.name), &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == qs(w.name)) return;
    try {
        const std::string folder = renameWorld(*inst_, w.folder, ss(name));
        reload();
        status_->setText(T("Мир переименован: ") + name);
        for (int r = 0; r < list_->count(); r++)
            if (worlds_[static_cast<size_t>(list_->item(r)->data(Qt::UserRole).toInt())].folder == folder) list_->setCurrentRow(r);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, T("Переименовать мир"), qs(e.what()));
    }
}

void WorldsPage::copySelected() {
    const int i = current();
    if (i < 0) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        const std::string folder = copyWorld(*inst_, worlds_[static_cast<size_t>(i)].folder);
        QApplication::restoreOverrideCursor();
        reload();
        status_->setText(T("Копия создана: ") + qs(folder));
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, T("Копировать мир"), qs(e.what()));
    }
}

void WorldsPage::deleteSelected() {
    const int i = current();
    if (i < 0) return;
    const WorldInfo w = worlds_[static_cast<size_t>(i)];
    if (QMessageBox::question(this, T("Удалить мир"),
                              QString(T("Удалить мир «%1»?\n\nОн попадёт в корзину Windows — оттуда его можно восстановить.")).arg(qs(w.name)),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    if (!QFile::moveToTrash(qpath(w.dir))) {
        QMessageBox::warning(this, T("Удалить мир"), T("Не удалось переместить мир в корзину. Возможно, он открыт в игре или другой программе."));
        return;
    }
    reload();
    status_->setText(T("Мир перемещён в корзину: ") + qs(w.name));
}

void WorldsPage::exportSelected() {
    const int i = current();
    if (i < 0) return;
    const WorldInfo w = worlds_[static_cast<size_t>(i)];
    const QString start = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + "/" + qs(w.folder) + ".zip";
    QString file = QFileDialog::getSaveFileName(this, T("Сохранить мир"), start, T("Миры (*.zip)"));
    if (file.isEmpty()) return;
    if (!file.endsWith(".zip", Qt::CaseInsensitive)) file += ".zip";
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        exportWorld(*inst_, w.folder, fs::path(file.toStdWString()));
        QApplication::restoreOverrideCursor();
        status_->setText(T("Мир сохранён: ") + QDir::toNativeSeparators(file));
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, T("Сохранить мир"), qs(e.what()));
    }
}

void WorldsPage::openDataPacks() {
    const int i = current();
    if (i < 0 || gameRunning()) return;
    const WorldInfo w = worlds_[static_cast<size_t>(i)];
    openDataPacksWindow(this, L, *inst_, w.dir, qs(w.name));
}

// ======================================================================
// Сервера
// ======================================================================

ServersPage::ServersPage(Launcher& launcher, Instance* inst, QWidget* parent) : QWidget(parent), L(launcher), inst_(inst) {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    auto* side = sideColumn(root);
    addBtn_ = new QPushButton(T("Добавить сервер"));
    addBtn_->setProperty("variant", "primary");
    editBtn_ = new QPushButton(T("Изменить"));
    deleteBtn_ = new QPushButton(T("Удалить"));
    deleteBtn_->setProperty("variant", "danger");
    upBtn_ = new QPushButton(T("Выше"));
    downBtn_ = new QPushButton(T("Ниже"));
    copyBtn_ = new QPushButton(T("Скопировать адрес"));
    for (auto* b : {addBtn_, editBtn_, deleteBtn_}) {
        b->setMinimumHeight(38);
        side->addWidget(b);
    }
    side->addSpacing(8);
    side->addWidget(makeSeparator());
    side->addSpacing(8);
    for (auto* b : {upBtn_, downBtn_, copyBtn_}) {
        b->setMinimumHeight(38);
        side->addWidget(b);
    }
    side->addSpacing(8);
    auto* hint = makeLabel(T("Это тот же список, что в игре: «Сетевая игра». Порядок здесь — порядок в игре."), "small");
    hint->setWordWrap(true);
    side->addWidget(hint);
    side->addStretch();

    auto* right = new QVBoxLayout;
    right->setSpacing(8);
    count_ = makeLabel(T("Сервера"), "h2");
    right->addWidget(count_);
    list_ = new QListWidget;
    list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list_->setContextMenuPolicy(Qt::CustomContextMenu);
    right->addWidget(list_, 1);
    status_ = makeLabel("", "small");
    status_->setWordWrap(true);
    right->addWidget(status_);
    root->addLayout(right, 1);

    connect(addBtn_, &QPushButton::clicked, this, [this] { editServer(-1); });
    connect(editBtn_, &QPushButton::clicked, this, [this] { editServer(current()); });
    connect(deleteBtn_, &QPushButton::clicked, this, [this] { deleteSelected(); });
    connect(upBtn_, &QPushButton::clicked, this, [this] { move(-1); });
    connect(downBtn_, &QPushButton::clicked, this, [this] { move(1); });
    connect(copyBtn_, &QPushButton::clicked, this, [this] {
        if (current() < 0) return;
        QApplication::clipboard()->setText(qs(servers_[static_cast<size_t>(current())].address));
        status_->setText(T("Адрес скопирован"));
    });
    connect(list_, &QListWidget::currentRowChanged, this, [this] { updateButtons(); });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this] { editServer(current()); });
    connect(list_, &QListWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (!list_->itemAt(pos)) return;
        list_->setCurrentItem(list_->itemAt(pos));
        QMenu menu(this);
        QAction* edit = menu.addAction(T("Изменить..."));
        QAction* copy = menu.addAction(T("Скопировать адрес"));
        menu.addSeparator();
        QAction* del = menu.addAction(T("Удалить"));
        edit->setEnabled(!gameRunning());
        del->setEnabled(!gameRunning());
        QAction* chosen = menu.exec(list_->viewport()->mapToGlobal(pos));
        if (chosen == edit) editServer(current());
        else if (chosen == copy) copyBtn_->click();
        else if (chosen == del) deleteSelected();
    });
    connect(&GameLog::instance(), &GameLog::runningChanged, this, [this](const QString& name, bool running) {
        if (name != qs(inst_->name)) return;
        if (!running) reload();  // игра могла поменять список
        else updateButtons();
    });
    updateButtons();
}

void ServersPage::ensureLoaded() {
    if (!loaded_) reload();
}

bool ServersPage::gameRunning() const { return GameLog::instance().isRunning(qs(inst_->name)); }

int ServersPage::current() const {
    const int r = list_->currentRow();
    return r >= 0 && r < static_cast<int>(servers_.size()) ? r : -1;
}

void ServersPage::updateButtons() {
    const int i = current();
    const bool run = gameRunning();
    addBtn_->setEnabled(!run);
    editBtn_->setEnabled(i >= 0 && !run);
    deleteBtn_->setEnabled(i >= 0 && !run);
    upBtn_->setEnabled(i > 0 && !run);
    downBtn_->setEnabled(i >= 0 && i + 1 < static_cast<int>(servers_.size()) && !run);
    copyBtn_->setEnabled(i >= 0);
    if (run) status_->setText(T("Игра запущена — закройте её, чтобы изменять список серверов (игра перезаписывает его)."));
}

void ServersPage::reload() {
    loaded_ = true;
    const int keep = list_->currentRow();
    try {
        servers_ = readServers(*inst_);
        status_->clear();
    } catch (const std::exception& e) {
        servers_.clear();
        status_->setText(T("Не удалось прочитать servers.dat: ") + qs(e.what()));
    }
    list_->clear();
    for (auto& s : servers_) {
        QPixmap icon;
        const std::string b64 = s.raw.getString("icon");
        if (!b64.empty()) {
            QImage img = QImage::fromData(QByteArray::fromBase64(QByteArray::fromStdString(b64)));
            if (!img.isNull()) icon = roundedPixmap(img, 40, devicePixelRatioF());
        }
        if (icon.isNull()) icon = avatarPixmap(qs(s.name), QColor("#3b4478"), 40);
        auto* item = new QListWidgetItem(list_);
        item->setSizeHint(QSize(0, 56));
        list_->setItemWidget(item, makeRow(icon, qs(s.name), qs(s.address)));
    }
    if (!servers_.empty()) list_->setCurrentRow(qBound(0, keep, static_cast<int>(servers_.size()) - 1));
    count_->setText(QString(T("Сервера: %1")).arg(servers_.size()));
    if (servers_.empty() && status_->text().isEmpty()) status_->setText(T("Серверов пока нет — добавьте кнопкой «Добавить сервер»."));
    updateButtons();
}

void ServersPage::save() {
    try {
        writeServers(*inst_, servers_);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, T("Сервера"), T("Не удалось сохранить список серверов: ") + qs(e.what()));
    }
}

void ServersPage::editServer(int index) {
    if (gameRunning()) return;
    const bool isNew = index < 0;
    QDialog dlg(this);
    dlg.setWindowTitle(isNew ? T("Добавить сервер") : T("Изменить сервер"));
    dlg.setMinimumWidth(420);
    auto* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(22, 18, 22, 16);
    v->setSpacing(8);
    v->addWidget(makeLabel(isNew ? T("Добавить сервер") : T("Изменить сервер"), "h2"));
    v->addWidget(makeLabel(T("Название"), "muted"));
    auto* name = new QLineEdit(isNew ? T("Сервер Minecraft") : qs(servers_[static_cast<size_t>(index)].name));
    v->addWidget(name);
    v->addWidget(makeLabel(T("Адрес сервера"), "muted"));
    auto* addr = new QLineEdit(isNew ? QString() : qs(servers_[static_cast<size_t>(index)].address));
    addr->setPlaceholderText(T("например: play.example.org или 192.168.1.5:25565"));
    v->addWidget(addr);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancel = new QPushButton(T("Отмена"));
    auto* ok = new QPushButton(isNew ? T("Добавить") : T("Сохранить"));
    ok->setProperty("variant", "primary");
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    v->addSpacing(6);
    v->addLayout(buttons);
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(ok, &QPushButton::clicked, &dlg, [&] {
        if (addr->text().trimmed().isEmpty()) {
            addr->setFocus();
            return;
        }
        dlg.accept();
    });
    (isNew ? addr : name)->setFocus();
    if (dlg.exec() != QDialog::Accepted) return;

    const std::string n = ss(name->text().trimmed().isEmpty() ? T("Сервер Minecraft") : name->text().trimmed());
    const std::string a = ss(addr->text().trimmed());
    if (isNew) {
        ServerEntry e;
        e.name = n;
        e.address = a;
        servers_.push_back(e);
        index = static_cast<int>(servers_.size()) - 1;
    } else {
        servers_[static_cast<size_t>(index)].name = n;
        servers_[static_cast<size_t>(index)].address = a;
    }
    save();
    reload();
    list_->setCurrentRow(index);
    status_->setText(isNew ? T("Сервер добавлен") : T("Сервер изменён"));
}

void ServersPage::deleteSelected() {
    const int i = current();
    if (i < 0 || gameRunning()) return;
    if (QMessageBox::question(this, T("Удалить сервер"),
                              QString(T("Удалить сервер «%1» из списка?")).arg(qs(servers_[static_cast<size_t>(i)].name)),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    servers_.erase(servers_.begin() + i);
    save();
    reload();
    status_->setText(T("Сервер удалён"));
}

void ServersPage::move(int delta) {
    const int i = current(), j = i + delta;
    if (i < 0 || j < 0 || j >= static_cast<int>(servers_.size()) || gameRunning()) return;
    std::swap(servers_[static_cast<size_t>(i)], servers_[static_cast<size_t>(j)]);
    save();
    reload();
    list_->setCurrentRow(j);
}
