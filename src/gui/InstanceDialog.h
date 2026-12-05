#pragma once
#include <QDialog>
#include <vector>
#include "launcher.hpp"
#include "versions.hpp"

class QCheckBox;
class QCloseEvent;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QListWidget;
class QSpinBox;
class QStackedWidget;

void openDataPacksWindow(QWidget* parent, Launcher& L, const Instance& inst, const fs::path& worldDir, const QString& worldName);

class InstanceDialog : public QDialog {
    Q_OBJECT
public:
    enum Page { General = 0, Version, Mods, ResourcePacks, Shaders, Worlds, Servers, Configs, Console, PageCount };
    InstanceDialog(Launcher& launcher, const Instance& instance, QWidget* parent = nullptr, int page = 0);
    QString currentName() const;
    fs::path instanceDir() const { return inst_.dir; }
    void showPage(int page);
    int currentPage() const;

signals:
    void changed(const QString& oldName, const QString& newName);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    QWidget* buildGeneral();
    QWidget* buildVersion();
    void loadMcList();
    void fillMcList();
    void loadLoaderList();
    void applyVersion();
    void saveGeneral();
    void updateHeader();

    Launcher& L;
    Instance inst_;

    QLabel* title_ = nullptr;
    QLabel* info_ = nullptr;
    QListWidget* nav_ = nullptr;
    QStackedWidget* pages_ = nullptr;

    QLineEdit* name_ = nullptr;
    QComboBox* group_ = nullptr;
    QSpinBox* memory_ = nullptr;
    QLineEdit* jvm_ = nullptr;
    QLineEdit* java_ = nullptr;
    QCheckBox* openConsole_ = nullptr;
    QLabel* genStatus_ = nullptr;

    std::vector<McVersion> mcAll_;
    bool mcLoaded_ = false;
    bool changingVersion_ = false;
    int lvToken_ = 0;
    QWidget* verForm_ = nullptr;
    QComboBox* mcBox_ = nullptr;
    QCheckBox* snapshots_ = nullptr;
    QComboBox* loaderBox_ = nullptr;
    QLabel* lvLabel_ = nullptr;
    QComboBox* lvBox_ = nullptr;
    QPushButton* verApply_ = nullptr;
    QLabel* verStatus_ = nullptr;
};
