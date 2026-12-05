#pragma once
#include <QWidget>
#include <vector>
#include "launcher.hpp"

class QLabel;
class QLineEdit;
class QVBoxLayout;

class ConfigPage : public QWidget {
public:
    ConfigPage(Launcher& launcher, Instance* inst, QWidget* parent = nullptr);
    void ensureLoaded();
    void reload();

private:
    void applyFilter();

    Launcher& L;
    Instance* inst_;
    bool loaded_ = false;
    QLabel* count_ = nullptr;
    QLabel* empty_ = nullptr;
    QLineEdit* filter_ = nullptr;
    QWidget* listHost_ = nullptr;
    QVBoxLayout* listLayout_ = nullptr;
    std::vector<QWidget*> cards_;
};
