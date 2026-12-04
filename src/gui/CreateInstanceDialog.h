#pragma once
#include <QDialog>
#include <atomic>
#include <memory>
#include <vector>
#include "launcher.hpp"
#include "versions.hpp"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QStackedWidget;
class QTreeWidget;

// Окно создания сборки: имя, группа, версия Minecraft, загрузчик модов
class CreateInstanceDialog : public QDialog {
    Q_OBJECT
public:
    explicit CreateInstanceDialog(Launcher& launcher, QWidget* parent = nullptr);
    QString createdName() const { return created_; }
    // Сразу вкладка «Импорт» с этим файлом
    void startImport(const QString& file);

public slots:
    void reject() override;  // во время загрузки отменяет её, а не закрывает окно

private:
    void loadMcVersions();
    void fillVersions();
    void onVersionChanged();
    void onLoaderChanged();
    void loadLoaderVersions();
    void fillLoaderVersions();
    void submit();
    void setBusy(bool busy, const QString& text = QString());

    QString selectedMc() const;
    QString selectedLoader() const;         // "", "fabric", "quilt"
    QString selectedLoaderVersion() const;

    Launcher& L;
    std::vector<McVersion> all_;
    std::vector<LoaderVersion> loaderVersions_;
    QString latestRelease_;
    QString created_;
    bool nameEdited_ = false;
    bool installing_ = false;
    int loaderToken_ = 0;

    QWidget* content_ = nullptr;
    // раздел «Импорт»
    QWidget* buildImportPage();
    void readImportFile();
    void setMode(int id);  // 0 — новая сборка, 1 — импорт
    QButtonGroup* tabGroup_ = nullptr;
    void submitImport();
    class QStackedWidget* modeStack_ = nullptr;
    QLineEdit* importPath_ = nullptr;
    QLineEdit* importName_ = nullptr;
    QLabel* importInfo_ = nullptr;
    bool importNameEdited_ = false;
    std::shared_ptr<std::atomic<bool>> importCancel_ = std::make_shared<std::atomic<bool>>(false);
    QLineEdit* nameEdit_ = nullptr;
    QComboBox* groupBox_ = nullptr;
    QTreeWidget* verTree_ = nullptr;
    QLineEdit* verSearch_ = nullptr;
    QCheckBox *fRelease_ = nullptr, *fSnapshot_ = nullptr, *fBeta_ = nullptr, *fAlpha_ = nullptr;
    QButtonGroup* loaderGroup_ = nullptr;
    QStackedWidget* loaderStack_ = nullptr;
    QLabel* loaderMsg_ = nullptr;
    QTreeWidget* loaderTree_ = nullptr;
    QLineEdit* loaderSearch_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QPushButton* okBtn_ = nullptr;
};
