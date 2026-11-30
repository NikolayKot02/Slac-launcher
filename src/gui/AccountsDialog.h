#pragma once
#include <QDialog>
#include "launcher.hpp"

class QListWidget;
class QPushButton;

// Индекс «основного» аккаунта (тот, под которым запускается игра). -1, если аккаунтов нет.
int selectedAccountIndex(Launcher& L);
void setSelectedAccount(Launcher& L, int index);

// Окно управления аккаунтами: офлайн, Ely.by, Microsoft
class AccountsDialog : public QDialog {
    Q_OBJECT
public:
    explicit AccountsDialog(Launcher& launcher, QWidget* parent = nullptr);

private:
    void reload();
    void addOffline();
    void addEly();
    void addMicrosoft();
    void removeSelected();
    void makePrimary();
    void addOrReplace(const Account& a);
    int currentRow() const;

    Launcher& L;
    QListWidget* list_ = nullptr;
    QPushButton* primaryBtn_ = nullptr;
    QPushButton* removeBtn_ = nullptr;
};
