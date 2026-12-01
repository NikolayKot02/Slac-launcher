#pragma once
#include <QWidget>
#include <vector>
#include "launcher.hpp"

class QLabel;
class QLineEdit;
class QVBoxLayout;

// Раздел «Конфиги модов» в окне сборки: файлы из .minecraft/config, у каждого стрелка сбоку.
// Нажатие на файл раскрывает его настройки: true/false — переключатели, числа — поля со стрелками,
// текст — строки ввода. «Сохранить» записывает изменённые значения обратно в файл.
class ConfigPage : public QWidget {
public:
    ConfigPage(Launcher& launcher, Instance* inst, QWidget* parent = nullptr);
    void ensureLoaded();  // список файлов читается при первом открытии раздела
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
