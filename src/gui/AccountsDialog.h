#pragma once
#include <QDialog>
#include "launcher.hpp"

class QListWidget;
class QPushButton;

int selectedAccountIndex(Launcher& L);
void setSelectedAccount(Launcher& L, int index);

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
