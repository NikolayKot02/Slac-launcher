#pragma once
#include <QDialog>
#include <string>
#include <vector>
#include "launcher.hpp"

class QButtonGroup;
class QCheckBox;
class QTreeWidget;
class QTreeWidgetItem;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

// Экспорт сборки: Modrinth (.mrpack), CurseForge (.zip) или Slac Launcher (.slacpack)
class ExportDialog : public QDialog {
public:
    ExportDialog(Launcher& launcher, const Instance& instance, QWidget* parent = nullptr);

private:
    QString askSavePath();  // окно «Сохранить как»; пусто — отменили
    void run();
    void fillTree(QTreeWidgetItem* parent, const QString& rel, Qt::CheckState state);  // содержимое папки
    void collectExcluded(QTreeWidgetItem* item, std::vector<std::string>& out) const;

    Launcher& L;
    Instance inst_;
    bool busy_ = false;
    QButtonGroup* format_ = nullptr;
    QLineEdit* name_ = nullptr;
    QLineEdit* version_ = nullptr;
    QLineEdit* author_ = nullptr;
    QTreeWidget* tree_ = nullptr;  // что включить в экспорт
    QLabel* status_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QPushButton* exportBtn_ = nullptr;
};
