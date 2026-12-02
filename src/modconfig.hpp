#pragma once
#include <map>
#include <string>
#include <vector>
#include "launcher.hpp"

// Конфиги модов (папка .minecraft/config): поиск файлов и простое редактирование значений.
//
// Разбор построчный и «бережный»: находим строки вида  ключ = значение / ключ: значение /
// "ключ": значение  (json, json5, toml, properties, cfg, ini, yaml) и при сохранении заменяем
// только само значение в строке. Комментарии, отступы и порядок строк остаются как были.
// Массивы и многострочные значения не редактируются (их можно открыть в редакторе).

struct ConfigEntry {
    enum class Type { Bool, Int, Float, String };
    Type type = Type::String;
    std::string section;  // «секция.подсекция» (пусто — верхний уровень)
    std::string key;
    std::string value;    // текущее значение без кавычек
    std::string comment;  // комментарий над строкой (подсказка)
    size_t line = 0;      // номер строки в файле
    size_t valueStart = 0, valueLen = 0;  // где значение в строке (вместе с кавычками)
    char quote = 0;       // '"' или '\'' — если значение было в кавычках
};

struct ConfigFile {
    fs::path path;
    std::vector<std::string> lines;
    std::vector<ConfigEntry> entries;
    std::string eol = "\n";
    bool finalNewline = true;
    std::string header;                                  // комментарий в начале файла (описание)
    std::map<std::string, std::string> sectionComments;  // комментарий над секцией
};

// Файлы конфигов сборки (рекурсивно в .minecraft/config), путь относительно папки config
std::vector<fs::path> listConfigFiles(const Instance& inst);
fs::path configDir(const Instance& inst);

ConfigFile parseConfigFile(const fs::path& path);
// Новое значение записи (в памяти); для строк кавычки сохраняются как были
void setConfigValue(ConfigFile& f, size_t entryIndex, const std::string& value);
void saveConfigFile(ConfigFile& f);
