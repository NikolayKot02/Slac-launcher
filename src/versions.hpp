#pragma once
#include <string>
#include <vector>
#include "util.hpp"

struct McVersion {
    std::string id;
    std::string type;
    std::string releaseTime;
};

struct LoaderVersion {
    std::string version;
    bool stable = true;
};

std::vector<McVersion> fetchMcVersions(const fs::path& cacheFile);

std::vector<LoaderVersion> fetchLoaderVersions(const std::string& loader, const std::string& mcVersion);
