#pragma once
#include <string>
#include <vector>
#include "launcher.hpp"
#include "nbt.hpp"

struct WorldInfo {
    std::string folder;
    std::string name;
    std::string version;
    long long lastPlayed = 0;
    int gameType = -1;
    bool hardcore = false;
    bool hasIcon = false;
    fs::path dir;
};

fs::path worldsDir(const Instance& inst);
std::vector<WorldInfo> listWorlds(const Instance& inst);

std::string renameWorld(const Instance& inst, const std::string& folder, const std::string& newName);
std::string copyWorld(const Instance& inst, const std::string& folder);
std::string importWorld(const Instance& inst, const fs::path& source);
void exportWorld(const Instance& inst, const std::string& folder, const fs::path& zipFile);

struct ServerEntry {
    std::string name;
    std::string address;
    Nbt raw;
};

std::vector<ServerEntry> readServers(const Instance& inst);
void writeServers(const Instance& inst, const std::vector<ServerEntry>& servers);
