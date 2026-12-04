#pragma once
#include <QWidget>
#include <vector>
#include "launcher.hpp"
#include "worlds.hpp"

class QLabel;
class QListWidget;
class QPushButton;

// Раздел «Миры» окна сборки: список миров (saves) и кнопки «Добавить», «Переименовать», «Копировать»,
// «Удалить», «Наборы данных», «Сохранить в zip», «Папка».
class WorldsPage : public QWidget {
public:
    WorldsPage(Launcher& launcher, Instance* inst, QWidget* parent = nullptr);
    void ensureLoaded();
    void reload();

private:
    int current() const;  // индекс выбранного мира в worlds_ или -1
    void updateButtons();
    void addWorld(bool fromFolder);
    void renameWorldDialog();
    void copySelected();
    void deleteSelected();
    void exportSelected();
    void openDataPacks();
    bool gameRunning() const;

    Launcher& L;
    Instance* inst_;
    bool loaded_ = false;
    std::vector<WorldInfo> worlds_;
    QListWidget* list_ = nullptr;
    QLabel* count_ = nullptr;
    QLabel* status_ = nullptr;
    QLabel* hint_ = nullptr;
    QPushButton* addBtn_ = nullptr;
    QPushButton* renameBtn_ = nullptr;
    QPushButton* copyBtn_ = nullptr;
    QPushButton* deleteBtn_ = nullptr;
    QPushButton* packsBtn_ = nullptr;
    QPushButton* exportBtn_ = nullptr;
};

// Раздел «Сервера»: список серверов игры (servers.dat) — добавить, изменить, удалить, порядок.
class ServersPage : public QWidget {
public:
    ServersPage(Launcher& launcher, Instance* inst, QWidget* parent = nullptr);
    void ensureLoaded();
    void reload();

private:
    int current() const;
    void updateButtons();
    void editServer(int index);  // -1 — новый
    void deleteSelected();
    void move(int delta);
    void save();
    bool gameRunning() const;

    Launcher& L;
    Instance* inst_;
    bool loaded_ = false;
    std::vector<ServerEntry> servers_;
    QListWidget* list_ = nullptr;
    QLabel* count_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* addBtn_ = nullptr;
    QPushButton* editBtn_ = nullptr;
    QPushButton* deleteBtn_ = nullptr;
    QPushButton* upBtn_ = nullptr;
    QPushButton* downBtn_ = nullptr;
    QPushButton* copyBtn_ = nullptr;
};
