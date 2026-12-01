#pragma once
#include <QMainWindow>
#include <QList>
#include <QPointer>
#include <vector>
#include "ProgressDialog.h"
#include "launcher.hpp"

class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class InstanceDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Launcher& launcher, QWidget* parent = nullptr);
    void retranslate();  // пересобрать окна на новом языке

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    enum class State { Idle, Preparing, Running };

    void buildUi();
    void reload(const QString& select = QString());
    int currentIndex() const;
    void updateDetails();
    void refreshAccountChip();
    void setState(State s, const QString& text = QString());
    void onStatusMessage(const QString& s);
    void onProgress(long long done, long long total, const QString& stage);

    void openAccounts();
    void openCreate();
    void openSettings();
    void checkUpdates();
    void openInstanceSettings(int page = 0);
    void stopGame();
    void openFolder();
    void deleteInstance();
    void renameInstance();
    void showInstanceMenu(const QPoint& pos);
    void play();

    Launcher& L;
    QPointer<ProgressDialog> progressDlg_;
    std::vector<Instance> instances;
    State state_ = State::Idle;

    QListWidget* list = nullptr;
    QStackedWidget* stack = nullptr;
    QLabel* titleLabel = nullptr;
    QLabel* subLabel = nullptr;
    QLabel* ramChip = nullptr;
    QLabel* groupChip = nullptr;
    QLabel* pathLabel = nullptr;
    QLabel* statusLabel = nullptr;
    QProgressBar* progress = nullptr;
    QPushButton* newBtn = nullptr;
    QPushButton* accountBtn = nullptr;
    QPushButton* settingsBtn = nullptr;
    QPushButton* updateBtn = nullptr;
    bool checkingUpdates_ = false;
    QPushButton* playBtn = nullptr;
    QPushButton* stopBtn = nullptr;
    QPushButton* instSettingsBtn = nullptr;
    QLabel* modsChip = nullptr;
    bool stopRequested_ = false;
    QString runningName_;  // какая сборка сейчас запущена
    QPushButton* consoleBtn = nullptr;
    QList<QPointer<InstanceDialog>> instWindows_;  // открытые окна сборок
    InstanceDialog* findInstanceWindow(const fs::path& dir);
    void openInstanceWindow(const Instance& in, int page);
    QPushButton* folderBtn = nullptr;
    QPushButton* deleteBtn = nullptr;
};
