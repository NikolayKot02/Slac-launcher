#pragma once
#include <string>
#include <vector>
#include "launcher.hpp"
#include "nbt.hpp"

// Миры (папка saves) и список серверов (servers.dat) сборки

struct WorldInfo {
    std::string folder;       // имя папки в saves
    std::string name;         // название мира в игре (LevelName из level.dat)
    std::string version;      // версия Minecraft, в которой мир открывали последней
    long long lastPlayed = 0; // мс с 1970
    int gameType = -1;        // 0 выживание, 1 творчество, 2 приключение, 3 наблюдение
    bool hardcore = false;
    bool hasIcon = false;     // есть icon.png
    fs::path dir;
};

fs::path worldsDir(const Instance& inst);
std::vector<WorldInfo> listWorlds(const Instance& inst);  // новые сверху

// Новое название мира: меняет название в игре и имя папки. Возвращает новую папку.
std::string renameWorld(const Instance& inst, const std::string& folder, const std::string& newName);
// Копия мира рядом («<название> (копия)»). Возвращает папку копии.
std::string copyWorld(const Instance& inst, const std::string& folder);
// Добавляет мир из zip-архива или папки (в них должен быть level.dat). Возвращает папку.
std::string importWorld(const Instance& inst, const fs::path& source);
// Сохраняет мир в zip (для резервной копии или чтобы поделиться)
void exportWorld(const Instance& inst, const std::string& folder, const fs::path& zipFile);

struct ServerEntry {
    std::string name;
    std::string address;
    Nbt raw;  // исходная запись (иконка и прочие поля сохраняются как были)
};

std::vector<ServerEntry> readServers(const Instance& inst);
void writeServers(const Instance& inst, const std::vector<ServerEntry>& servers);
