#pragma once
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "launcher.hpp"

enum class ModSource { Modrinth, CurseForge };
enum class ContentType { Mod, ResourcePack, Shader, DataPack };

const char* modSourceName(ModSource s);
const char* contentFolder(ContentType t);
inline fs::path contentDir(const Instance& inst, ContentType t) {
    return (inst.contentRoot.empty() ? inst.gameDir() : inst.contentRoot) / contentFolder(t);
}

struct ModProject {
    ModSource source = ModSource::Modrinth;
    ContentType type = ContentType::Mod;
    std::string id, slug, title, description, author, iconUrl, pageUrl, updated;
    std::vector<std::string> categories;
    long long downloads = 0, follows = 0;

    std::string key() const;
};

struct ModDetails {
    std::string body;
    bool bodyIsHtml = false;
    std::string license;
    std::string versionName;
    std::string fileName;
    std::vector<std::string> requiredDeps;
    std::vector<std::pair<std::string, std::string>> links;
};

struct ModApi {
    std::string curseforgeKey;
};

std::vector<ModProject> searchMods(ModSource src, ContentType type, const Instance& inst,
                                   const std::string& query, const ModApi& api);
ModDetails fetchModDetails(const ModProject& p, const Instance& inst, const ModApi& api);

void installMod(ModSource src, ContentType type, const Instance& inst, const std::string& projectId,
                const ModApi& api, std::set<std::string>& visited,
                const std::function<void(const std::string&)>& log = {},
                const std::string& versionId = {});

struct ModVersion {
    std::string id;
    std::string name;
    std::string type;
    std::string date;
    std::string fileName, url, sha1;
    std::vector<std::string> gameVersions;
};
std::vector<ModVersion> listModVersions(ModSource src, ContentType type, const Instance& inst,
                                        const std::string& projectId, const ModApi& api);
int defaultVersionIndex(const std::vector<ModVersion>& versions);

std::set<std::string> installedModKeys(const Instance& inst, ContentType type = ContentType::Mod);

struct InstalledItem {
    std::string fileName;
    bool enabled = true;
    bool isDir = false;
    long long size = 0;

    bool known = false;
    ModSource source = ModSource::Modrinth;
    std::string projectId, versionId, versionDate, title, version, description, iconUrl, pageUrl;

    std::string newVersion, newFileName, newUrl, newSha1;
    bool hasUpdate() const { return !newFileName.empty(); }

    std::string baseName() const;
    std::string displayTitle() const { return title.empty() ? baseName() : title; }
};

std::vector<InstalledItem> scanInstalled(const Instance& inst, ContentType type);
void identifyInstalled(const Instance& inst, ContentType type, std::vector<InstalledItem>& items,
                       const ModApi& api);
int checkUpdates(const Instance& inst, ContentType type, std::vector<InstalledItem>& items, const ModApi& api);
void applyUpdate(const Instance& inst, ContentType type, InstalledItem& item);
void switchVersion(const Instance& inst, ContentType type, InstalledItem& item, const ModVersion& version);
void setItemEnabled(const Instance& inst, ContentType type, InstalledItem& item, bool enabled);
void removeInstalled(const Instance& inst, ContentType type, const InstalledItem& item);

std::string fetchCachedImage(const fs::path& cacheDir, const std::string& url);

std::string checkCurseForgeKey(const std::string& key);
