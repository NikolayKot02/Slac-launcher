#include "mods.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <mutex>
#include <stdexcept>

namespace {
const char* MR_API = "https://api.modrinth.com/v2";
const char* CF_API = "https://api.curseforge.com/v1";
constexpr int CF_GAME_MINECRAFT = 432;
const std::string kDisabled = ".disabled";

fs::path u8path(const std::string& s) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}
std::string u8name(const fs::path& p) {
    const std::u8string s = p.filename().u8string();
    return std::string(reinterpret_cast<const char*>(s.data()), s.size());
}

std::string str(const json& j, const char* k) {
    if (!j.is_object()) return {};
    auto it = j.find(k);
    if (it == j.end() || it->is_null()) return {};
    if (it->is_string()) return it->get<std::string>();
    return it->dump();
}

bool endsWith(const std::string& s, const std::string& suf) {
    return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

// Имя файла из API: отрезаем любые пути, чтобы файл не записался за пределы папки
std::string safeFileName(const std::string& name) {
    std::string n = name;
    auto slash = n.find_last_of("/\\");
    if (slash != std::string::npos) n = n.substr(slash + 1);
    if (n.empty() || n == "." || n == "..") throw std::runtime_error(tl("Некорректное имя файла: ") + name);
    return n;
}

void requireModded(const Instance& inst, ContentType type) {
    if (type == ContentType::Mod && inst.loader == "vanilla")
        throw std::runtime_error(tl("Для модов нужна сборка с загрузчиком модов (Fabric, Quilt, Forge или NeoForge)"));
}

const char* typeWord(ContentType t) {
    switch (t) {
        case ContentType::Mod: return tl("мода");
        case ContentType::ResourcePack: return tl("ресурспака");
        case ContentType::Shader: return tl("шейдера");
        case ContentType::DataPack: return tl("набора данных");
    }
    return "";
}

std::string encodeSpaces(const std::string& url) {
    std::string out;
    for (char c : url) {
        if (c == ' ') out += "%20";
        else out += c;
    }
    return out;
}

// ---------- индекс (папка/.slac-mods.json: ключ проекта -> имя файла) ----------
std::mutex g_indexMutex;
fs::path indexPath(const Instance& inst, ContentType t) { return contentDir(inst, t) / ".slac-mods.json"; }

json readIndex(const Instance& inst, ContentType t) {
    std::lock_guard lock(g_indexMutex);
    json idx = readJson(indexPath(inst, t), json::object());
    return idx.is_object() ? idx : json::object();
}

void rememberInstalled(const Instance& inst, ContentType t, const std::string& key, const std::string& file) {
    std::lock_guard lock(g_indexMutex);
    json idx = readJson(indexPath(inst, t), json::object());
    if (!idx.is_object()) idx = json::object();
    if (idx.value(key, "") == file) return;
    idx[key] = file;
    writeJson(indexPath(inst, t), idx);
}

// Скачивает файл в папку и проверяет SHA1. Возвращает false, если файл уже был.
bool downloadInto(const fs::path& dir, const std::string& url, const std::string& fileName,
                  const std::string& sha1, const std::function<void(const std::string&)>& log) {
    fs::path dst = dir / u8path(fileName);
    if (fs::exists(dst) || fs::exists(fs::path(dst).concat(kDisabled))) {
        if (log) log(tl("Уже есть: ") + fileName);
        return false;
    }
    if (log) log(tl("Скачиваю ") + fileName);
    downloadFile(url, dst);
    if (!sha1.empty() && sha1File(dst) != sha1) {
        fs::remove(dst);
        throw std::runtime_error(tl("Контрольная сумма не совпала: ") + fileName);
    }
    return true;
}

// ================= Modrinth =================
const char* mrProjectType(ContentType t) {
    switch (t) {
        case ContentType::Mod: return "mod";
        case ContentType::ResourcePack: return "resourcepack";
        case ContentType::Shader: return "shader";
        case ContentType::DataPack: return "datapack";
    }
    return "mod";
}

std::vector<std::string> mrLoaders(const Instance& inst) {
    if (inst.loader == "quilt") return {"quilt", "fabric"};  // Quilt запускает и Fabric-моды
    return {inst.loader};
}

std::string mrPage(ContentType t, const std::string& slugOrId) {
    return std::string("https://modrinth.com/") + mrProjectType(t) + "/" + slugOrId;
}

void mrFillCategories(ModProject& p, const json& cats) {
    static const std::set<std::string> loaderTags = {"fabric", "quilt", "forge", "neoforge", "liteloader",
                                                     "modloader", "rift", "minecraft", "iris", "optifine",
                                                     "canvas", "vanilla"};
    if (!cats.is_array()) return;
    for (auto& c : cats)
        if (c.is_string() && !loaderTags.count(c.get<std::string>())) p.categories.push_back(c.get<std::string>());
}

ModProject mrFromHit(const json& h, ContentType type) {
    ModProject p;
    p.source = ModSource::Modrinth;
    p.type = type;
    p.id = str(h, "project_id");
    p.slug = str(h, "slug");
    p.title = h.value("title", p.slug);
    p.description = str(h, "description");
    p.author = str(h, "author");
    p.iconUrl = str(h, "icon_url");
    p.updated = str(h, "date_modified").substr(0, 10);
    p.downloads = h.value("downloads", 0LL);
    p.follows = h.value("follows", 0LL);
    p.pageUrl = mrPage(type, p.slug.empty() ? p.id : p.slug);
    mrFillCategories(p, h.contains("display_categories") ? h["display_categories"] : h.value("categories", json::array()));
    return p;
}

std::vector<ModProject> mrSearch(ContentType type, const Instance& inst, const std::string& query) {
    json facets = json::array({json::array({std::string("project_type:") + mrProjectType(type)}),
                               json::array({"versions:" + inst.mcVersion})});
    if (type == ContentType::Mod) {
        json loaderFacet = json::array();
        for (auto& l : mrLoaders(inst)) loaderFacet.push_back("categories:" + l);
        facets.push_back(loaderFacet);
    }
    auto r = httpGet(std::string(MR_API) + "/search?limit=40&query=" + urlEncode(query) +
                     "&facets=" + urlEncode(facets.dump()));
    if (r.status != 200) throw std::runtime_error("Modrinth: HTTP " + std::to_string(r.status));
    json j = json::parse(r.body);
    std::vector<ModProject> out;
    for (const auto& h : j["hits"]) out.push_back(mrFromHit(h, type));
    return out;
}

// Самая свежая версия проекта под сборку (null, если нет). Релизы предпочтительнее бет.
json mrBestVersion(const Instance& inst, ContentType type, const std::string& project) {
    std::string url = std::string(MR_API) + "/project/" + urlEncode(project) +
                      "/version?game_versions=" + urlEncode(json::array({inst.mcVersion}).dump());
    if (type == ContentType::Mod) url += "&loaders=" + urlEncode(json(mrLoaders(inst)).dump());
    else if (type == ContentType::DataPack) url += "&loaders=" + urlEncode(json::array({"datapack"}).dump());
    auto r = httpGet(url);
    if (r.status == 404) throw std::runtime_error(tl("Проект '") + project + tl("' не найден на Modrinth"));
    if (r.status != 200) throw std::runtime_error("Modrinth: HTTP " + std::to_string(r.status));
    json versions = json::parse(r.body);
    if (!versions.is_array() || versions.empty()) return nullptr;
    for (auto& v : versions)
        if (v.value("version_type", "") == "release") return v;
    return versions[0];
}

// Конкретная версия по id
json mrVersion(const std::string& versionId) {
    auto r = httpGet(std::string(MR_API) + "/version/" + urlEncode(versionId));
    if (r.status != 200) throw std::runtime_error("Modrinth: HTTP " + std::to_string(r.status));
    return json::parse(r.body);
}

json mrPrimaryFile(const json& ver) {
    json file = ver["files"][0];
    for (auto& f : ver["files"])
        if (f.value("primary", false)) file = f;
    return file;
}

std::vector<std::string> mrRequiredDeps(const json& ver) {
    std::vector<std::string> ids;
    for (auto& dep : ver.value("dependencies", json::array())) {
        if (dep.value("dependency_type", "") != "required") continue;
        std::string pid = str(dep, "project_id");
        if (!pid.empty()) ids.push_back(pid);
    }
    return ids;
}

json mrProjects(const std::vector<std::string>& ids) {
    if (ids.empty()) return json::array();
    auto r = httpGet(std::string(MR_API) + "/projects?ids=" + urlEncode(json(ids).dump()));
    if (r.status != 200) return json::array();
    return json::parse(r.body);
}

ModDetails mrDetails(const ModProject& p, const Instance& inst) {
    ModDetails d;
    auto r = httpGet(std::string(MR_API) + "/project/" + urlEncode(p.id));
    if (r.status != 200) throw std::runtime_error("Modrinth: HTTP " + std::to_string(r.status));
    json j = json::parse(r.body);
    d.body = str(j, "body");
    if (j.contains("license") && j["license"].is_object()) {
        d.license = str(j["license"], "name");
        if (d.license.empty()) d.license = str(j["license"], "id");
    }
    const std::pair<const char*, const char*> links[] = {
        {"source_url", tl("Исходный код")}, {"issues_url", tl("Баг-трекер")},
        {"wiki_url", tl("Вики")}, {"discord_url", "Discord"}};
    for (auto& [k, label] : links) {
        std::string u = str(j, k);
        if (!u.empty()) d.links.emplace_back(label, u);
    }

    json ver = mrBestVersion(inst, p.type, p.id);
    if (!ver.is_null()) {
        d.versionName = str(ver, "version_number");
        d.fileName = str(mrPrimaryFile(ver), "filename");
        if (p.type == ContentType::Mod)
            for (auto& pr : mrProjects(mrRequiredDeps(ver))) d.requiredDeps.push_back(str(pr, "title"));
    }
    return d;
}

void mrInstall(ContentType type, const Instance& inst, const std::string& project, std::set<std::string>& visited,
               const std::function<void(const std::string&)>& log, const std::string& versionId = {}) {
    json ver = versionId.empty() ? mrBestVersion(inst, type, project) : mrVersion(versionId);
    if (ver.is_null())
        throw std::runtime_error(std::string(tl("Для ")) + typeWord(type) + " '" + project +
                                 tl("' нет версии под Minecraft ") + inst.mcVersion +
                                 (type == ContentType::Mod ? " (" + inst.loader + ")" : ""));
    std::string pid = str(ver, "project_id");
    if (!visited.insert("modrinth:" + pid).second) return;

    json file = mrPrimaryFile(ver);
    std::string fileName = safeFileName(str(file, "filename"));
    std::string sha1 = file.contains("hashes") ? str(file["hashes"], "sha1") : "";
    downloadInto(contentDir(inst, type), str(file, "url"), fileName, sha1, log);
    rememberInstalled(inst, type, "modrinth:" + pid, fileName);

    if (type != ContentType::Mod) return;  // зависимости ресурспаков/шейдеров — обычно моды, не трогаем
    for (auto& dep : mrRequiredDeps(ver)) {
        if (visited.count("modrinth:" + dep)) continue;
        mrInstall(type, inst, dep, visited, log);
    }
}

// ================= CurseForge =================
int cfClass(ContentType t) {
    switch (t) {
        case ContentType::Mod: return 6;
        case ContentType::ResourcePack: return 12;
        case ContentType::Shader: return 6552;
        case ContentType::DataPack: return 6945;
    }
    return 6;
}

std::vector<std::string> cfHeaders(const ModApi& api) {
    if (api.curseforgeKey.empty())
        throw std::runtime_error(
            tl("Для CurseForge нужен API-ключ. Получите его на console.curseforge.com и укажите в Настройках."));
    return {"x-api-key: " + api.curseforgeKey, "Accept: application/json"};
}

json cfCheck(const HttpResponse& r) {
    if (r.status == 401 || r.status == 403)
        throw std::runtime_error(tl("CurseForge отклонил API-ключ (HTTP ") + std::to_string(r.status) +
                                 tl("). Проверьте ключ в Настройках."));
    if (r.status == 404) throw std::runtime_error(tl("CurseForge: не найдено"));
    if (r.status != 200) throw std::runtime_error("CurseForge: HTTP " + std::to_string(r.status));
    return json::parse(r.body);
}

json cfGet(const std::string& path, const ModApi& api) {
    return cfCheck(httpGet(std::string(CF_API) + path, cfHeaders(api)));
}

json cfModsByIds(const std::vector<std::string>& ids, const ModApi& api) {
    if (ids.empty()) return json::array();
    json arr = json::array();
    for (auto& s : ids) {
        try {
            arr.push_back(std::stoll(s));
        } catch (...) {
        }
    }
    return cfCheck(httpPostJson(std::string(CF_API) + "/mods", {{"modIds", arr}}, cfHeaders(api)))
        .value("data", json::array());
}

// Типы загрузчиков CurseForge: 4 = Fabric, 5 = Quilt
std::vector<int> cfLoaders(const Instance& inst) {
    // modLoaderType CurseForge: 1 — Forge, 4 — Fabric, 5 — Quilt, 6 — NeoForge
    if (inst.loader == "quilt") return {5, 4};
    if (inst.loader == "forge") return {1};
    if (inst.loader == "neoforge") return {6};
    return {4};
}

ModProject cfFromMod(const json& m, ContentType type) {
    ModProject p;
    p.source = ModSource::CurseForge;
    p.type = type;
    p.id = str(m, "id");
    p.slug = str(m, "slug");
    p.title = m.value("name", p.slug);
    p.description = str(m, "summary");
    if (m.contains("authors") && m["authors"].is_array() && !m["authors"].empty())
        p.author = str(m["authors"][0], "name");
    if (m.contains("logo") && m["logo"].is_object()) {
        p.iconUrl = str(m["logo"], "thumbnailUrl");
        if (p.iconUrl.empty()) p.iconUrl = str(m["logo"], "url");
    }
    p.updated = str(m, "dateModified").substr(0, 10);
    p.downloads = m.value("downloadCount", 0LL);
    p.follows = m.value("thumbsUpCount", 0LL);
    if (m.contains("links") && m["links"].is_object()) p.pageUrl = str(m["links"], "websiteUrl");
    if (p.pageUrl.empty()) p.pageUrl = "https://www.curseforge.com/minecraft/search?search=" + urlEncode(p.title);
    for (auto& c : m.value("categories", json::array())) {
        std::string n = str(c, "name");
        if (!n.empty()) p.categories.push_back(n);
    }
    return p;
}

std::vector<ModProject> cfSearch(ContentType type, const Instance& inst, const std::string& query,
                                 const ModApi& api) {
    std::string path = "/mods/search?gameId=" + std::to_string(CF_GAME_MINECRAFT) +
                       "&classId=" + std::to_string(cfClass(type)) +
                       "&gameVersion=" + urlEncode(inst.mcVersion) +
                       "&sortField=2&sortOrder=desc&pageSize=40";
    // Для Quilt ищем Fabric-моды: их больше, и Quilt их запускает
    if (type == ContentType::Mod) path += "&modLoaderType=" + std::to_string(cfLoaders(inst).back());
    if (!query.empty()) path += "&searchFilter=" + urlEncode(query);
    json j = cfGet(path, api);
    std::vector<ModProject> out;
    for (auto& m : j.value("data", json::array())) out.push_back(cfFromMod(m, type));
    return out;
}

// Файлы мода под сборку, самые свежие первыми
json cfFiles(const Instance& inst, ContentType type, const std::string& modId, const ModApi& api) {
    std::vector<int> loaders = type == ContentType::Mod ? cfLoaders(inst) : std::vector<int>{0};
    for (int loader : loaders) {
        std::string path = "/mods/" + urlEncode(modId) + "/files?gameVersion=" + urlEncode(inst.mcVersion) +
                           "&pageSize=50";
        if (loader) path += "&modLoaderType=" + std::to_string(loader);
        json files = cfGet(path, api).value("data", json::array());
        if (files.empty()) continue;
        std::sort(files.begin(), files.end(),
                  [](const json& a, const json& b) { return str(a, "fileDate") > str(b, "fileDate"); });
        return files;
    }
    return json::array();
}

json cfBestFile(const json& files) {
    if (!files.is_array() || files.empty()) return nullptr;
    for (auto& f : files)
        if (f.value("releaseType", 1) == 1) return f;  // 1 = release
    return files[0];
}

std::vector<std::string> cfRequiredDeps(const json& file) {
    std::vector<std::string> ids;
    for (auto& d : file.value("dependencies", json::array()))
        if (d.value("relationType", 0) == 3) ids.push_back(str(d, "modId"));  // 3 = обязательная
    return ids;
}

std::string cfSha1(const json& file) {
    for (auto& h : file.value("hashes", json::array()))
        if (h.value("algo", 0) == 1) return str(h, "value");  // 1 = SHA1
    return {};
}

ModDetails cfDetails(const ModProject& p, const Instance& inst, const ModApi& api) {
    ModDetails d;
    d.bodyIsHtml = true;
    d.body = str(cfGet("/mods/" + urlEncode(p.id) + "/description", api), "data");

    json mod = cfGet("/mods/" + urlEncode(p.id), api).value("data", json::object());
    if (mod.contains("links") && mod["links"].is_object()) {
        const std::pair<const char*, const char*> links[] = {
            {"sourceUrl", tl("Исходный код")}, {"issuesUrl", tl("Баг-трекер")}, {"wikiUrl", tl("Вики")}};
        for (auto& [k, label] : links) {
            std::string u = str(mod["links"], k);
            if (!u.empty()) d.links.emplace_back(label, u);
        }
    }

    json file = cfBestFile(cfFiles(inst, p.type, p.id, api));
    if (!file.is_null()) {
        d.versionName = str(file, "displayName");
        d.fileName = str(file, "fileName");
        if (file["downloadUrl"].is_null())
            d.versionName += tl("  (автор запретил скачивание из сторонних лаунчеров)");
        if (p.type == ContentType::Mod)
            for (auto& m : cfModsByIds(cfRequiredDeps(file), api)) d.requiredDeps.push_back(str(m, "name"));
    }
    return d;
}

void cfInstall(ContentType type, const Instance& inst, const std::string& modId, const ModApi& api,
               std::set<std::string>& visited, const std::function<void(const std::string&)>& log,
               const std::string& fileId = {}) {
    if (!visited.insert("curseforge:" + modId).second) return;
    json file = fileId.empty() ? cfBestFile(cfFiles(inst, type, modId, api))
                               : cfGet("/mods/" + urlEncode(modId) + "/files/" + urlEncode(fileId), api).value("data", json());
    if (file.is_null())
        throw std::runtime_error(std::string(tl("Для ")) + typeWord(type) + " CurseForge #" + modId +
                                 tl(" нет файла под Minecraft ") + inst.mcVersion);
    std::string fileName = safeFileName(str(file, "fileName"));
    if (file["downloadUrl"].is_null())
        throw std::runtime_error(tl("Автор ") + fileName +
                                 tl(" запретил скачивание из сторонних лаунчеров. Скачайте вручную с сайта CurseForge."));

    downloadInto(contentDir(inst, type), encodeSpaces(str(file, "downloadUrl")), fileName, cfSha1(file), log);
    rememberInstalled(inst, type, "curseforge:" + modId, fileName);

    if (type != ContentType::Mod) return;
    for (auto& dep : cfRequiredDeps(file)) cfInstall(type, inst, dep, api, visited, log);
}
}  // namespace

// ================= общий интерфейс =================

const char* modSourceName(ModSource s) { return s == ModSource::CurseForge ? "CurseForge" : "Modrinth"; }

const char* contentFolder(ContentType t) {
    switch (t) {
        case ContentType::Mod: return "mods";
        case ContentType::ResourcePack: return "resourcepacks";
        case ContentType::Shader: return "shaderpacks";
        case ContentType::DataPack: return "datapacks";
    }
    return "mods";
}

std::string ModProject::key() const {
    return std::string(source == ModSource::CurseForge ? "curseforge:" : "modrinth:") + id;
}

std::vector<ModProject> searchMods(ModSource src, ContentType type, const Instance& inst,
                                   const std::string& query, const ModApi& api) {
    requireModded(inst, type);
    return src == ModSource::CurseForge ? cfSearch(type, inst, query, api) : mrSearch(type, inst, query);
}

ModDetails fetchModDetails(const ModProject& p, const Instance& inst, const ModApi& api) {
    return p.source == ModSource::CurseForge ? cfDetails(p, inst, api) : mrDetails(p, inst);
}

void installMod(ModSource src, ContentType type, const Instance& inst, const std::string& projectId,
                const ModApi& api, std::set<std::string>& visited,
                const std::function<void(const std::string&)>& log, const std::string& versionId) {
    requireModded(inst, type);
    fs::create_directories(contentDir(inst, type));
    if (src == ModSource::CurseForge) cfInstall(type, inst, projectId, api, visited, log, versionId);
    else mrInstall(type, inst, projectId, visited, log, versionId);
}

std::set<std::string> installedModKeys(const Instance& inst, ContentType type) {
    std::set<std::string> keys;
    const json idx = readIndex(inst, type);
    const fs::path dir = contentDir(inst, type);
    for (auto& [k, v] : idx.items()) {
        if (!v.is_string()) continue;
        fs::path f = dir / u8path(v.get<std::string>());
        std::error_code ec;
        if (fs::exists(f, ec) || fs::exists(fs::path(f).concat(kDisabled), ec)) keys.insert(k);
    }
    return keys;
}

// ---------- установленное ----------

std::string InstalledItem::baseName() const {
    return endsWith(fileName, kDisabled) ? fileName.substr(0, fileName.size() - kDisabled.size()) : fileName;
}

std::vector<InstalledItem> scanInstalled(const Instance& inst, ContentType type) {
    std::vector<InstalledItem> items;
    const fs::path dir = contentDir(inst, type);
    std::error_code ec;
    if (!fs::exists(dir, ec)) return items;
    const std::string ext = type == ContentType::Mod ? ".jar" : ".zip";
    for (auto& e : fs::directory_iterator(dir, ec)) {
        InstalledItem it;
        it.fileName = u8name(e.path());
        if (it.fileName.empty() || it.fileName[0] == '.') continue;
        it.isDir = e.is_directory(ec);
        if (it.isDir) {
            if (type == ContentType::Mod) continue;  // папки в mods — не моды
        } else {
            std::string lower = it.fileName;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            it.enabled = !endsWith(lower, kDisabled);
            if (!it.enabled) lower = lower.substr(0, lower.size() - kDisabled.size());
            if (!endsWith(lower, ext)) continue;
            it.size = static_cast<long long>(e.file_size(ec));
        }
        items.push_back(std::move(it));
    }
    std::sort(items.begin(), items.end(), [](const InstalledItem& a, const InstalledItem& b) {
        std::string x = a.baseName(), y = b.baseName();
        auto low = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        };
        return low(x) < low(y);
    });
    return items;
}

void identifyInstalled(const Instance& inst, ContentType type, std::vector<InstalledItem>& items, const ModApi& api) {
    const fs::path dir = contentDir(inst, type);

    // 1) Modrinth: поиск версии по SHA1 файла
    std::vector<std::string> hashes(items.size());
    parallelFor(items.size(), 4, [&](size_t i) {
        if (items[i].isDir) return;
        try {
            hashes[i] = sha1File(dir / u8path(items[i].fileName));
        } catch (...) {
        }
    });
    json hashList = json::array();
    for (auto& h : hashes)
        if (!h.empty()) hashList.push_back(h);
    try {
        if (!hashList.empty()) {
            auto r = httpPostJson(std::string(MR_API) + "/version_files", {{"hashes", hashList}, {"algorithm", "sha1"}});
            if (r.status == 200) {
                json byHash = json::parse(r.body);
                std::vector<std::string> pids;
                for (size_t i = 0; i < items.size(); i++) {
                    if (hashes[i].empty() || !byHash.contains(hashes[i])) continue;
                    const json& v = byHash[hashes[i]];
                    auto& it = items[i];
                    it.known = true;
                    it.source = ModSource::Modrinth;
                    it.projectId = str(v, "project_id");
                    it.versionId = str(v, "id");
                    it.versionDate = str(v, "date_published");
                    it.version = str(v, "version_number");
                    pids.push_back(it.projectId);
                }
                std::map<std::string, json> projects;
                for (auto& pr : mrProjects(pids)) projects[str(pr, "id")] = pr;
                for (auto& it : items) {
                    if (!it.known || it.source != ModSource::Modrinth) continue;
                    auto pit = projects.find(it.projectId);
                    if (pit != projects.end()) {
                        it.title = str(pit->second, "title");
                        it.description = str(pit->second, "description");
                        it.iconUrl = str(pit->second, "icon_url");
                        std::string slug = str(pit->second, "slug");
                        it.pageUrl = mrPage(type, slug.empty() ? it.projectId : slug);
                    }
                    rememberInstalled(inst, type, "modrinth:" + it.projectId, it.baseName());
                }
            }
        }
    } catch (...) {
    }

    // 2) CurseForge: файлы, которые лаунчер ставил сам (есть в индексе)
    if (api.curseforgeKey.empty()) return;
    try {
        std::map<std::string, std::string> fileToCf;
        for (auto& [k, v] : readIndex(inst, type).items())
            if (k.rfind("curseforge:", 0) == 0 && v.is_string()) fileToCf[v.get<std::string>()] = k.substr(11);
        std::vector<std::string> ids;
        for (auto& it : items) {
            if (it.known) continue;
            auto f = fileToCf.find(it.baseName());
            if (f == fileToCf.end()) continue;
            it.projectId = f->second;
            ids.push_back(f->second);
        }
        if (ids.empty()) return;
        std::map<std::string, json> mods;
        for (auto& m : cfModsByIds(ids, api)) mods[str(m, "id")] = m;
        for (auto& it : items) {
            if (it.known || it.projectId.empty()) continue;
            auto m = mods.find(it.projectId);
            if (m == mods.end()) continue;
            ModProject p = cfFromMod(m->second, type);
            it.known = true;
            it.source = ModSource::CurseForge;
            it.title = p.title;
            it.description = p.description;
            it.iconUrl = p.iconUrl;
            it.pageUrl = p.pageUrl;
        }
    } catch (...) {
    }
}

int checkUpdates(const Instance& inst, ContentType type, std::vector<InstalledItem>& items, const ModApi& api) {
    parallelFor(items.size(), 6, [&](size_t i) {
        auto& it = items[i];
        it.newVersion.clear();
        it.newFileName.clear();
        it.newUrl.clear();
        it.newSha1.clear();
        if (!it.known || it.projectId.empty()) return;
        try {
            if (it.source == ModSource::Modrinth) {
                json v = mrBestVersion(inst, type, it.projectId);
                if (v.is_null() || str(v, "id") == it.versionId) return;
                if (!it.versionDate.empty() && str(v, "date_published") <= it.versionDate) return;  // не откатываемся
                json f = mrPrimaryFile(v);
                it.newVersion = str(v, "version_number");
                it.newUrl = str(f, "url");
                it.newSha1 = f.contains("hashes") ? str(f["hashes"], "sha1") : "";
                it.newFileName = safeFileName(str(f, "filename"));
            } else {
                json files = cfFiles(inst, type, it.projectId, api);
                json best = cfBestFile(files);
                if (best.is_null() || best["downloadUrl"].is_null()) return;
                const std::string bestName = str(best, "fileName");
                if (bestName == it.baseName()) return;
                for (auto& f : files)  // текущий файл новее «лучшего» — не откатываемся
                    if (str(f, "fileName") == it.baseName() && str(f, "fileDate") >= str(best, "fileDate")) return;
                it.newVersion = str(best, "displayName");
                it.newUrl = encodeSpaces(str(best, "downloadUrl"));
                it.newSha1 = cfSha1(best);
                it.newFileName = safeFileName(bestName);
            }
        } catch (...) {
            it.newFileName.clear();
        }
    });
    int n = 0;
    for (auto& it : items)
        if (it.hasUpdate()) n++;
    return n;
}

void applyUpdate(const Instance& inst, ContentType type, InstalledItem& item) {
    if (!item.hasUpdate()) return;
    const fs::path dir = contentDir(inst, type);
    const fs::path oldPath = dir / u8path(item.fileName);
    const bool same = item.newFileName == item.baseName();
    if (same) fs::remove(oldPath);
    downloadInto(dir, item.newUrl, item.newFileName, item.newSha1, {});
    std::string finalName = item.newFileName;
    if (!item.enabled) {
        fs::rename(dir / u8path(item.newFileName), dir / u8path(item.newFileName + kDisabled));
        finalName += kDisabled;
    }
    std::error_code ec;
    if (!same) fs::remove(oldPath, ec);
    rememberInstalled(inst, type, std::string(item.source == ModSource::CurseForge ? "curseforge:" : "modrinth:") + item.projectId,
                      item.newFileName);
    item.fileName = finalName;
    item.version = item.newVersion;
    item.newFileName.clear();
}

void setItemEnabled(const Instance& inst, ContentType type, InstalledItem& item, bool enabled) {
    if (item.isDir || item.enabled == enabled) return;
    const fs::path dir = contentDir(inst, type);
    const std::string target = enabled ? item.baseName() : item.baseName() + kDisabled;
    fs::rename(dir / u8path(item.fileName), dir / u8path(target));
    item.fileName = target;
    item.enabled = enabled;
}

void removeInstalled(const Instance& inst, ContentType type, const InstalledItem& item) {
    const fs::path p = contentDir(inst, type) / u8path(item.fileName);
    if (item.isDir) fs::remove_all(p);
    else fs::remove(p);
}

std::string fetchCachedImage(const fs::path& cacheDir, const std::string& url) {
    if (url.empty()) return {};
    char name[32];
    std::snprintf(name, sizeof name, "%016llx", static_cast<unsigned long long>(std::hash<std::string>{}(url)));
    const fs::path cached = cacheDir / name;
    std::error_code ec;
    if (fs::exists(cached, ec)) {
        try {
            return readFile(cached);
        } catch (...) {
        }
    }
    try {
        auto r = httpGet(encodeSpaces(url));
        if (r.status != 200 || r.body.empty()) return {};
        fs::create_directories(cacheDir, ec);
        try {
            writeFile(cached, r.body);
        } catch (...) {
        }
        return r.body;
    } catch (...) {
        return {};
    }
}

// ================= версии проекта =================

std::vector<ModVersion> listModVersions(ModSource src, ContentType type, const Instance& inst,
                                        const std::string& projectId, const ModApi& api) {
    std::vector<ModVersion> out;
    if (src == ModSource::CurseForge) {
        static const char* kTypes[] = {"", "release", "beta", "alpha"};
        for (auto& f : cfFiles(inst, type, projectId, api)) {
            ModVersion v;
            v.id = str(f, "id");
            v.name = str(f, "displayName");
            const int rt = f.value("releaseType", 1);
            v.type = (rt >= 1 && rt <= 3) ? kTypes[rt] : "release";
            v.date = str(f, "fileDate");
            v.fileName = safeFileName(str(f, "fileName"));
            if (!f["downloadUrl"].is_null()) v.url = encodeSpaces(str(f, "downloadUrl"));
            v.sha1 = cfSha1(f);
            for (auto& g : f.value("gameVersions", json::array()))
                if (g.is_string()) v.gameVersions.push_back(g.get<std::string>());
            out.push_back(std::move(v));
        }
        return out;
    }

    std::string url = std::string(MR_API) + "/project/" + urlEncode(projectId) +
                      "/version?game_versions=" + urlEncode(json::array({inst.mcVersion}).dump());
    if (type == ContentType::Mod) url += "&loaders=" + urlEncode(json(mrLoaders(inst)).dump());
    else if (type == ContentType::DataPack) url += "&loaders=" + urlEncode(json::array({"datapack"}).dump());
    auto r = httpGet(url);
    if (r.status != 200) throw std::runtime_error("Modrinth: HTTP " + std::to_string(r.status));
    json versions = json::parse(r.body, nullptr, false);
    if (!versions.is_array()) return out;
    for (auto& ver : versions) {
        if (!ver.contains("files") || ver["files"].empty()) continue;
        ModVersion v;
        v.id = str(ver, "id");
        v.name = str(ver, "version_number");
        v.type = str(ver, "version_type");
        v.date = str(ver, "date_published");
        json file = mrPrimaryFile(ver);
        v.fileName = safeFileName(str(file, "filename"));
        v.url = str(file, "url");
        v.sha1 = file.contains("hashes") ? str(file["hashes"], "sha1") : "";
        for (auto& g : ver.value("game_versions", json::array()))
            if (g.is_string()) v.gameVersions.push_back(g.get<std::string>());
        out.push_back(std::move(v));
    }
    std::sort(out.begin(), out.end(), [](const ModVersion& a, const ModVersion& b) { return a.date > b.date; });
    return out;
}

int defaultVersionIndex(const std::vector<ModVersion>& versions) {
    for (size_t i = 0; i < versions.size(); i++)
        if (versions[i].type == "release") return static_cast<int>(i);
    return versions.empty() ? -1 : 0;
}

void switchVersion(const Instance& inst, ContentType type, InstalledItem& item, const ModVersion& version) {
    if (version.url.empty())
        throw std::runtime_error(tl("Автор ") + version.fileName +
                                 tl(" запретил скачивание из сторонних лаунчеров. Скачайте вручную с сайта CurseForge."));
    item.newFileName = version.fileName;
    item.newUrl = version.url;
    item.newSha1 = version.sha1;
    item.newVersion = version.name;
    applyUpdate(inst, type, item);
    item.versionId = version.id;
}

std::string checkCurseForgeKey(const std::string& key) {
    if (key.empty()) return tl("Ключ не указан");
    try {
        const auto r = httpGet("https://api.curseforge.com/v1/games/432", {"x-api-key: " + key, "Accept: application/json"});
        if (r.status == 200) return {};
        if (r.status == 401 || r.status == 403) return tl("CurseForge отклонил ключ (HTTP ") + std::to_string(r.status) + ")";
        return "CurseForge: HTTP " + std::to_string(r.status);
    } catch (const std::exception& e) {
        return e.what();
    }
}
