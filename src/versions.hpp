#pragma once
#include <string>
#include <vector>
#include "util.hpp"

struct McVersion {
    std::string id;
    std::string type;         // release | snapshot | old_beta | old_alpha
    std::string releaseTime;  // ISO 8601
};

struct LoaderVersion {
    std::string version;
    bool stable = true;
};

// Список версий Minecraft от Mojang. Если интернета нет, берётся кэш из cacheFile.
std::vector<McVersion> fetchMcVersions(const fs::path& cacheFile);

// Версии загрузчика ("fabric" или "quilt") для конкретной версии Minecraft. Новые первыми.
std::vector<LoaderVersion> fetchLoaderVersions(const std::string& loader, const std::string& mcVersion);
