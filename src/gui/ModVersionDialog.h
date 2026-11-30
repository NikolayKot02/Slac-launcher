#pragma once
#include <QDialog>
#include <vector>
#include "launcher.hpp"
#include "mods.hpp"

class QLabel;
class QListWidget;
class QPushButton;

// «Релиз» / «Бета» / «Альфа»
QString versionTypeLabel(const std::string& type);
// Строка для списка: «1.2.3  •  Релиз  •  2025-01-31»
QString versionText(const ModVersion& v);

// Окно выбора версии установленного мода (ресурспака, шейдера): список версий под сборку,
// установленная отмечена. Саму замену делает вызывающий (switchVersion).
class ModVersionDialog : public QDialog {
    Q_OBJECT
public:
    ModVersionDialog(Launcher& launcher, const Instance& instance, ContentType type, const InstalledItem& item,
                     QWidget* parent = nullptr);
    const ModVersion& selected() const { return selected_; }

private:
    void load();
    void fill();
    void accept() override;

    Launcher& L;
    Instance inst_;
    ContentType type_;
    InstalledItem item_;
    std::vector<ModVersion> versions_;
    ModVersion selected_;

    QLabel* status_ = nullptr;
    QListWidget* list_ = nullptr;
    QPushButton* ok_ = nullptr;
};
