#include "versions.hpp"

#include <algorithm>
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

namespace {
// Все <version> из maven-metadata.xml
std::vector<std::string> mavenVersions(const std::string& url) {
    auto r = httpGet(url);
    if (r.status != 200)
        throw std::runtime_error(tl("Не удалось получить версии загрузчика (HTTP ") + std::to_string(r.status) + ")");
    std::vector<std::string> out;
    size_t p = 0;
    while ((p = r.body.find("<version>", p)) != std::string::npos) {
        p += 9;
        const size_t e = r.body.find("</version>", p);
        if (e == std::string::npos) break;
        out.push_back(r.body.substr(p, e - p));
        p = e;
    }
    return out;
}

// Числа версии по порядку: "47.2.0-beta" -> 47, 2, 0
std::vector<long long> versionNumbers(const std::string& v) {
    std::vector<long long> n;
    long long cur = 0;
    bool any = false;
    for (char c : v) {
        if (c >= '0' && c <= '9') {
            cur = cur * 10 + (c - '0');
            any = true;
        } else if (c == '.') {
            n.push_back(cur);
            cur = 0;
            any = false;
        } else {
            break;
        }
    }
    if (any) n.push_back(cur);
    return n;
}

void sortNewestFirst(std::vector<LoaderVersion>& v) {
    std::stable_sort(v.begin(), v.end(), [](const LoaderVersion& a, const LoaderVersion& b) {
        return versionNumbers(a.version) > versionNumbers(b.version);
    });
}

// NeoForge нумерует версии по Minecraft: 1.21.1 -> 21.1.x, 1.21 -> 21.0.x, 26.1 -> 26.1.0.x, 26.1.2 -> 26.1.2.x
std::string neoforgePrefix(const std::string& mc) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : mc) {
        if (c == '.') {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    parts.push_back(cur);
    if (parts.size() >= 2 && parts[0] == "1") return parts[1] + "." + (parts.size() > 2 ? parts[2] : "0") + ".";
    while (parts.size() < 3) parts.push_back("0");
    return parts[0] + "." + parts[1] + "." + parts[2] + ".";
}
}  // namespace

std::vector<LoaderVersion> fetchLoaderVersions(const std::string& loader, const std::string& mcVersion) {
    if (loader == "forge") {
        // версии вида "1.20.1-47.2.0" (у старых бывает хвост "-1.7.10"); храним часть после "<mc>-"
        std::vector<LoaderVersion> out;
        const std::string prefix = mcVersion + "-";
        for (auto& v : mavenVersions("https://maven.minecraftforge.net/net/minecraftforge/forge/maven-metadata.xml"))
            if (v.rfind(prefix, 0) == 0) out.push_back({v.substr(prefix.size()), true});
        sortNewestFirst(out);
        return out;
    }
    if (loader == "neoforge") {
        std::vector<LoaderVersion> out;
        const std::string prefix = neoforgePrefix(mcVersion);
        for (auto& v : mavenVersions("https://maven.neoforged.net/releases/net/neoforged/neoforge/maven-metadata.xml"))
            if (v.rfind(prefix, 0) == 0)
                out.push_back({v, v.find("beta") == std::string::npos && v.find("alpha") == std::string::npos});
        sortNewestFirst(out);
        return out;
    }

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
