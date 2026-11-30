#include "versions.hpp"

#include <stdexcept>

std::vector<McVersion> fetchMcVersions(const fs::path& cacheFile) {
    std::string body;
    try {
        auto r = httpGet("https://piston-meta.mojang.com/mc/game/version_manifest_v2.json");
        if (r.status == 200) {
            body = r.body;
            writeFile(cacheFile, body);
        }
    } catch (const std::exception&) {
        // нет сети: пробуем кэш
    }
    if (body.empty() && fs::exists(cacheFile)) body = readFile(cacheFile);

    json j = json::parse(body, nullptr, false);
    if (!j.is_object() || !j.contains("versions"))
        throw std::runtime_error(tl("Не удалось получить список версий Minecraft (нет интернета?)"));

    std::vector<McVersion> out;
    for (auto& e : j["versions"]) {
        McVersion v;
        v.id = e.value("id", "");
        v.type = e.value("type", "release");
        v.releaseTime = e.value("releaseTime", "");
        if (!v.id.empty()) out.push_back(std::move(v));
    }
    return out;
}

std::vector<LoaderVersion> fetchLoaderVersions(const std::string& loader, const std::string& mcVersion) {
    std::string base;
    if (loader == "fabric") base = "https://meta.fabricmc.net/v2/versions/loader/";
    else if (loader == "quilt") base = "https://meta.quiltmc.org/v3/versions/loader/";
    else throw std::runtime_error(tl("Загрузчик не поддерживается: ") + loader);

    auto r = httpGet(base + urlEncode(mcVersion));
    json arr = json::parse(r.body, nullptr, false);
    if (r.status != 200 || !arr.is_array())
        throw std::runtime_error(tl("Не удалось получить версии загрузчика (HTTP ") +
                                 std::to_string(r.status) + ")");

    std::vector<LoaderVersion> out;
    for (auto& e : arr) {
        if (!e.contains("loader")) continue;
        LoaderVersion v;
        v.version = e["loader"].value("version", "");
        v.stable = e["loader"].value("stable", true);
        if (loader == "quilt" && v.version.find('-') != std::string::npos) v.stable = false;
        if (!v.version.empty()) out.push_back(std::move(v));
    }
    return out;
}
