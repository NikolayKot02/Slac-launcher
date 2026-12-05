#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "launcher.hpp"
#include "mods.hpp"

enum class PackFormat { Modrinth, CurseForge, Slac };

const char* packExtension(PackFormat f);

struct PackExportOptions {
    PackFormat format = PackFormat::Modrinth;
    fs::path outFile;
    std::string name;
    std::string version = "1.0.0";
    std::string author;
    bool includeWorlds = false;
    std::vector<std::string> exclude;
};

struct PackExportResult {
    int linked = 0;
    int bundled = 0;
};

using PackLog = std::function<void(const std::string&)>;
using PackProgress = std::function<void(long long done, long long total, const std::string& stage)>;

PackExportResult exportPack(const Instance& inst, const PackExportOptions& opt, const ModApi& api, const PackLog& log = {});

bool isAlwaysExcludedFromExport(const std::string& rel);

struct PackInfo {
    PackFormat format = PackFormat::Modrinth;
    std::string name, version, mcVersion, loader = "vanilla", loaderVersion;
};

PackInfo readPackInfo(const fs::path& file);

struct PackImportResult {
    Instance instance;
    std::vector<std::string> skipped;
};

PackImportResult importPack(Launcher& L, const fs::path& file, const std::string& name, const ModApi& api,
                            const PackLog& log = {}, const std::atomic<bool>* cancel = nullptr,
                            const PackProgress& progress = {});
