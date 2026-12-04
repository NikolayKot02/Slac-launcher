#include "modpack.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>

#include "zipfile.hpp"

namespace {

const char* MR_API = "https://api.modrinth.com/v2";
const char* CF_API = "https://api.curseforge.com/v1";

std::string u8(const fs::path& p) {
    const auto s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}
fs::path fromU8(const std::string& s) { return fs::u8path(s); }

void say(const PackLog& log, const std::string& s) {
    if (log) log(s);
}

std::string hexOf(const unsigned char* h, unsigned int n) {
    static const char* d = "0123456789abcdef";
    std::string out;
    for (unsigned i = 0; i < n; i++) {
        out += d[h[i] >> 4];
        out += d[h[i] & 15];
    }
    return out;
}

std::string sha512File(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha512(), nullptr);
    char buf[65536];
    while (in) {
        in.read(buf, sizeof buf);
        if (in.gcount() > 0) EVP_DigestUpdate(ctx, buf, static_cast<size_t>(in.gcount()));
    }
    unsigned char h[EVP_MAX_MD_SIZE];
    unsigned int n = 0;
    EVP_DigestFinal_ex(ctx, h, &n);
    EVP_MD_CTX_free(ctx);
    return hexOf(h, n);
}

// Отпечаток файла CurseForge: MurmurHash2 (seed 1) по содержимому без пробелов, табов и переводов строк
uint32_t cfFingerprint(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string b;
    b.reserve(data.size());
    for (unsigned char c : data)
        if (c != 9 && c != 10 && c != 13 && c != 32) b += static_cast<char>(c);
    const uint32_t m = 0x5bd1e995;
    const int r = 24;
    const auto len = static_cast<uint32_t>(b.size());
    uint32_t h = 1 ^ len;
    const auto* d = reinterpret_cast<const unsigned char*>(b.data());
    size_t i = 0;
    for (; i + 4 <= b.size(); i += 4) {
        uint32_t k = d[i] | (d[i + 1] << 8) | (d[i + 2] << 16) | (static_cast<uint32_t>(d[i + 3]) << 24);
        k *= m;
        k ^= k >> r;
        k *= m;
        h *= m;
        h ^= k;
    }
    switch (b.size() - i) {
        case 3: h ^= static_cast<uint32_t>(d[i + 2]) << 16; [[fallthrough]];
        case 2: h ^= static_cast<uint32_t>(d[i + 1]) << 8; [[fallthrough]];
        case 1:
            h ^= d[i];
            h *= m;
    }
    h ^= h >> 13;
    h *= m;
    h ^= h >> 15;
    return h;
}

std::vector<std::string> cfHeaders(const ModApi& api) {
    if (api.curseforgeKey.empty()) throw std::runtime_error(tl("CurseForge: не указан API-ключ"));
    return {"x-api-key: " + api.curseforgeKey, "Accept: application/json"};
}

json cfPost(const std::string& path, const json& body, const ModApi& api) {
    auto r = httpPostJson(std::string(CF_API) + path, body, cfHeaders(api));
    if (r.status != 200) throw std::runtime_error("CurseForge: HTTP " + std::to_string(r.status));
    return json::parse(r.body, nullptr, false);
}

// Папки и файлы сборки, которые не нужны в экспорте
bool skipForExport(const std::string& rel, bool includeWorlds) {
    const std::string top = rel.substr(0, rel.find('/'));
    static const std::set<std::string> dirs = {"logs", "crash-reports", "screenshots", "natives", ".cache", "debug",
                                               "downloads", ".fabric", ".quilt", "cache"};
    if (dirs.count(top)) return true;
    if (top == "saves" && !includeWorlds) return true;
    const std::string file = rel.substr(rel.rfind('/') + 1);
    static const std::set<std::string> files = {".slac-mods.json", "usercache.json", "usernamecache.json", "launcher_log.txt",
                                                ".DS_Store", "Thumbs.db"};
    return files.count(file) > 0;
}

// Моды, ресурспаки, шейдеры, которые можно записать ссылкой
bool linkable(const std::string& rel) {
    for (const char* d : {"mods/", "resourcepacks/", "shaderpacks/"})
        if (rel.rfind(d, 0) == 0 && rel.find('/', std::string(d).size()) == std::string::npos) return true;
    return false;
}

const char* mrLoaderKey(const std::string& loader) {
    if (loader == "fabric") return "fabric-loader";
    if (loader == "quilt") return "quilt-loader";
    if (loader == "forge") return "forge";
    if (loader == "neoforge") return "neoforge";
    return nullptr;
}

void removeQuietly(const fs::path& p) {
    std::error_code ec;
    fs::remove_all(p, ec);
}

// Прогресс импорта в байтах (скачивание + распаковка), не чаще ~12 раз в секунду
struct Tracker {
    PackProgress cb;
    long long done = 0, total = 0;
    std::string stage;
    std::chrono::steady_clock::time_point last{};
    void emit(bool force = false) {
        if (!cb || total <= 0) return;
        const auto now = std::chrono::steady_clock::now();
        if (!force && now - last < std::chrono::milliseconds(80)) return;
        last = now;
        cb(std::min(done, total), total, stage);
    }
    void setStage(const std::string& s) {
        stage = s;
        emit(true);
    }
    void add(long long n) {
        done += n;
        emit();
    }
};

long long treeSize(ZipReader& zip, const std::string& prefix) {
    long long s = 0;
    for (const auto& e : zip.entries())
        if (!e.isDir && e.name.rfind(prefix, 0) == 0) s += static_cast<long long>(e.size);
    return s;
}

// Распаковывает все файлы из папки prefix архива в dir
int extractTree(ZipReader& zip, const std::string& prefix, const fs::path& dir, const PackLog& log, Tracker& tr,
                const std::atomic<bool>* cancel) {
    int n = 0;
    for (const auto& e : zip.entries()) {
        if (e.isDir || e.name.rfind(prefix, 0) != 0) continue;
        if (cancel && *cancel) throw std::runtime_error(kCancelled);
        const std::string rel = safeZipPath(e.name.substr(prefix.size()));
        if (rel.empty()) continue;
        zip.extract(e.name, dir / fromU8(rel));
        tr.add(static_cast<long long>(e.size));
        if (++n % 50 == 0) say(log, tl("Распаковано файлов: ") + std::to_string(n));
    }
    return n;
}

void downloadChecked(const std::string& url, const fs::path& dst, const std::string& sha1, const std::atomic<bool>* cancel,
                     Tracker& tr, long long expectedSize) {
    if (fs::exists(dst) && !sha1.empty() && sha1File(dst) == sha1) {
        tr.add(expectedSize);
        return;
    }
    long long got = 0;
    try {
        downloadFile(url, dst, [&](long long n) { got += n; tr.add(n); }, cancel);
    } catch (...) {
        tr.add(expectedSize - got);  // чтобы полоса не застревала на пропущенном файле
        throw;
    }
    if (expectedSize > got) tr.add(expectedSize - got);
    if (!sha1.empty() && sha1File(dst) != sha1) {
        std::error_code ec;
        fs::remove(dst, ec);
        throw std::runtime_error("SHA1 mismatch: " + dst.filename().string());
    }
}
}  // namespace

const char* packExtension(PackFormat f) {
    switch (f) {
        case PackFormat::Modrinth: return ".mrpack";
        case PackFormat::CurseForge: return ".zip";
        case PackFormat::Slac: return ".slacpack";
    }
    return ".zip";
}

// ======================================================================
// Экспорт
// ======================================================================

static PackExportResult exportPackImpl(const Instance& inst, const PackExportOptions& opt, const ModApi& api, const PackLog& log);

PackExportResult exportPack(const Instance& inst, const PackExportOptions& opt, const ModApi& api, const PackLog& log) {
    if (opt.format == PackFormat::CurseForge && api.curseforgeKey.empty())
        throw std::runtime_error(tl("CurseForge: не указан API-ключ"));
    try {
        return exportPackImpl(inst, opt, api, log);
    } catch (...) {
        std::error_code ec;
        fs::remove(opt.outFile, ec);  // недоделанный архив не оставляем
        throw;
    }
}

static PackExportResult exportPackImpl(const Instance& inst, const PackExportOptions& opt, const ModApi& api, const PackLog& log) {
    PackExportResult res;
    const fs::path gd = inst.gameDir();
    const std::string name = opt.name.empty() ? inst.name : opt.name;

    // все файлы сборки
    say(log, tl("Собираю файлы сборки..."));
    std::vector<std::string> files;
    std::error_code ec;
    if (fs::exists(gd))
        for (auto it = fs::recursive_directory_iterator(gd, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            const std::string rel = u8(fs::relative(it->path(), gd, ec));
            if (rel.empty() || skipForExport(rel, opt.includeWorlds)) continue;
            bool excluded = false;
            for (auto& ex : opt.exclude)
                if (rel == ex || rel.rfind(ex + "/", 0) == 0) excluded = true;
            if (!excluded) files.push_back(rel);
        }
    std::sort(files.begin(), files.end());

    // ---------- свой формат: всё целиком ----------
    if (opt.format == PackFormat::Slac) {
        ZipWriter zip(opt.outFile);
        json meta = {{"format", 1},
                     {"name", name},
                     {"version", opt.version},
                     {"author", opt.author},
                     {"mcVersion", inst.mcVersion},
                     {"loader", inst.loader},
                     {"loaderVersion", inst.loaderVersion},
                     {"memoryMb", inst.memoryMb},
                     {"extraJvmArgs", inst.extraJvmArgs},
                     {"group", inst.group}};
        zip.addText("slac-instance.json", meta.dump(2));
        for (size_t i = 0; i < files.size(); i++) {
            zip.addFile(gd / fromU8(files[i]), "minecraft/" + files[i]);
            if ((i + 1) % 50 == 0) say(log, tl("Упаковано файлов: ") + std::to_string(i + 1) + " / " + std::to_string(files.size()));
        }
        zip.close();
        res.bundled = static_cast<int>(files.size());
        return res;
    }

    // ---------- Modrinth / CurseForge: что можно записать ссылкой ----------
    std::vector<std::string> candidates;
    for (auto& f : files)
        if (linkable(f) && f.size() > 9 && f.substr(f.size() - 9) != ".disabled") candidates.push_back(f);

    std::set<std::string> linked;
    ZipWriter zip(opt.outFile);

    if (opt.format == PackFormat::Modrinth) {
        say(log, tl("Ищу файлы на Modrinth..."));
        std::map<std::string, std::string> sha1Of;  // путь -> sha1
        json hashes = json::array();
        for (auto& f : candidates) {
            sha1Of[f] = sha1File(gd / fromU8(f));
            hashes.push_back(sha1Of[f]);
        }
        json found = json::object();
        if (!hashes.empty()) {
            auto r = httpPostJson(std::string(MR_API) + "/version_files", {{"hashes", hashes}, {"algorithm", "sha1"}});
            if (r.status == 200) found = json::parse(r.body, nullptr, false);
        }
        json index = {{"formatVersion", 1},
                      {"game", "minecraft"},
                      {"versionId", opt.version},
                      {"name", name},
                      {"files", json::array()},
                      {"dependencies", {{"minecraft", inst.mcVersion}}}};
        if (const char* k = mrLoaderKey(inst.loader)) index["dependencies"][k] = inst.loaderVersion;
        if (!opt.author.empty()) index["summary"] = tl("Автор: ") + opt.author;
        for (auto& f : candidates) {
            const std::string& sha1 = sha1Of[f];
            if (!found.is_object() || !found.contains(sha1)) continue;
            for (auto& file : found[sha1].value("files", json::array())) {
                if (!file.contains("hashes") || file["hashes"].value("sha1", "") != sha1) continue;
                const fs::path p = gd / fromU8(f);
                index["files"].push_back({{"path", f},
                                          {"hashes", {{"sha1", sha1}, {"sha512", file["hashes"].value("sha512", sha512File(p))}}},
                                          {"env", {{"client", "required"}, {"server", "required"}}},
                                          {"downloads", json::array({file.value("url", "")})},
                                          {"fileSize", static_cast<long long>(fs::file_size(p))}});
                linked.insert(f);
                break;
            }
        }
        zip.addText("modrinth.index.json", index.dump(2));
    } else {
        say(log, tl("Ищу файлы на CurseForge..."));
        std::map<uint32_t, std::string> byPrint;
        json prints = json::array();
        for (auto& f : candidates) {
            const uint32_t fp = cfFingerprint(gd / fromU8(f));
            byPrint[fp] = f;
            prints.push_back(fp);
        }
        json manifestFiles = json::array();
        std::string modlist = "<ul>\n";
        if (!prints.empty()) {
            json r = cfPost("/fingerprints/432", {{"fingerprints", prints}}, api);
            for (auto& m : r["data"].value("exactMatches", json::array())) {
                const json& file = m["file"];
                const uint32_t fp = file.value("fileFingerprint", 0u);
                auto it = byPrint.find(fp);
                if (it == byPrint.end()) continue;
                manifestFiles.push_back({{"projectID", file.value("modId", 0)}, {"fileID", file.value("id", 0)}, {"required", true}});
                modlist += "<li>" + file.value("displayName", it->second) + "</li>\n";
                linked.insert(it->second);
            }
        }
        modlist += "</ul>\n";
        json loaders = json::array();
        if (inst.loader != "vanilla") loaders.push_back({{"id", inst.loader + "-" + inst.loaderVersion}, {"primary", true}});
        json manifest = {{"minecraft", {{"version", inst.mcVersion}, {"modLoaders", loaders}}},
                         {"manifestType", "minecraftModpack"},
                         {"manifestVersion", 1},
                         {"name", name},
                         {"version", opt.version},
                         {"author", opt.author},
                         {"files", manifestFiles},
                         {"overrides", "overrides"}};
        zip.addText("manifest.json", manifest.dump(2));
        zip.addText("modlist.html", modlist);
    }

    // всё остальное — в overrides/
    int n = 0;
    for (auto& f : files) {
        if (linked.count(f)) continue;
        zip.addFile(gd / fromU8(f), "overrides/" + f);
        if (++n % 50 == 0) say(log, tl("Упаковано файлов: ") + std::to_string(n));
    }
    zip.close();
    res.linked = static_cast<int>(linked.size());
    res.bundled = n;
    return res;
}

// ======================================================================
// Импорт
// ======================================================================

PackInfo readPackInfo(const fs::path& file) {
    ZipReader zip(file);
    PackInfo info;
    if (zip.has("modrinth.index.json")) {
        info.format = PackFormat::Modrinth;
        json j = json::parse(zip.read("modrinth.index.json"), nullptr, false);
        if (!j.is_object()) throw std::runtime_error(tl("Повреждён modrinth.index.json"));
        info.name = j.value("name", "");
        info.version = j.value("versionId", "");
        const json deps = j.value("dependencies", json::object());
        info.mcVersion = deps.value("minecraft", "");
        for (const char* l : {"fabric", "quilt", "forge", "neoforge"})
            if (const char* k = mrLoaderKey(l); k && deps.contains(k)) {
                info.loader = l;
                info.loaderVersion = deps.value(k, "");
            }
    } else if (zip.has("manifest.json")) {
        info.format = PackFormat::CurseForge;
        json j = json::parse(zip.read("manifest.json"), nullptr, false);
        if (!j.is_object() || !j.contains("minecraft")) throw std::runtime_error(tl("Повреждён manifest.json"));
        info.name = j.value("name", "");
        info.version = j.value("version", "");
        info.mcVersion = j["minecraft"].value("version", "");
        for (auto& l : j["minecraft"].value("modLoaders", json::array())) {
            const std::string id = l.value("id", "");
            const size_t dash = id.find('-');
            if (dash == std::string::npos) continue;
            info.loader = id.substr(0, dash);
            info.loaderVersion = id.substr(dash + 1);
            if (l.value("primary", false)) break;
        }
        // у старых паков Forge версия бывает вида "1.20.1-47.2.0"
        if (info.loader == "forge" && info.loaderVersion.rfind(info.mcVersion + "-", 0) == 0)
            info.loaderVersion = info.loaderVersion.substr(info.mcVersion.size() + 1);
    } else if (zip.has("slac-instance.json")) {
        info.format = PackFormat::Slac;
        json j = json::parse(zip.read("slac-instance.json"), nullptr, false);
        if (!j.is_object()) throw std::runtime_error(tl("Повреждён slac-instance.json"));
        info.name = j.value("name", "");
        info.version = j.value("version", "");
        info.mcVersion = j.value("mcVersion", "");
        info.loader = j.value("loader", "vanilla");
        info.loaderVersion = j.value("loaderVersion", "");
    } else {
        throw std::runtime_error(tl("Неизвестный формат: это не сборка Modrinth, CurseForge или Slac Launcher"));
    }
    if (info.mcVersion.empty()) throw std::runtime_error(tl("В сборке не указана версия Minecraft"));
    static const std::set<std::string> known = {"vanilla", "fabric", "quilt", "forge", "neoforge"};
    if (!known.count(info.loader)) throw std::runtime_error(tl("Загрузчик не поддерживается: ") + info.loader);
    return info;
}

PackImportResult importPack(Launcher& L, const fs::path& file, const std::string& name, const ModApi& api, const PackLog& log,
                            const std::atomic<bool>* cancel, const PackProgress& progress) {
    const PackInfo info = readPackInfo(file);
    ZipReader zip(file);
    PackImportResult res;
    Tracker tr;
    tr.cb = progress;

    say(log, tl("Создаю сборку: Minecraft ") + info.mcVersion + " " + info.loader + " " + info.loaderVersion);
    Instance inst = L.createInstance(name, info.mcVersion, info.loader, info.loaderVersion);
    try {
        const fs::path gd = inst.gameDir();
        auto checkCancel = [&] {
            if (cancel && *cancel) throw std::runtime_error(kCancelled);
        };

        if (info.format == PackFormat::Modrinth) {
            json j = json::parse(zip.read("modrinth.index.json"));
            const json list = j.value("files", json::array());
            for (auto& f : list)
                if (!(f.contains("env") && f["env"].value("client", "required") == "unsupported")) tr.total += f.value("fileSize", 0LL);
            tr.total += treeSize(zip, "overrides/") + treeSize(zip, "client-overrides/");
            tr.setStage(tl("Скачиваю моды"));
            int i = 0;
            for (auto& f : list) {
                checkCancel();
                i++;
                if (f.contains("env") && f["env"].value("client", "required") == "unsupported") continue;
                const std::string rel = safeZipPath(f.value("path", ""));
                const json urls = f.value("downloads", json::array());
                if (rel.empty() || urls.empty()) continue;
                say(log, "[" + std::to_string(i) + "/" + std::to_string(list.size()) + "] " + rel);
                const std::string sha1 = f.contains("hashes") ? f["hashes"].value("sha1", "") : "";
                try {
                    downloadChecked(urls[0].get<std::string>(), gd / fromU8(rel), sha1, cancel, tr, f.value("fileSize", 0LL));
                } catch (const std::exception& e) {
                    if (std::string(e.what()) == kCancelled) throw;
                    res.skipped.push_back(rel + " — " + e.what());
                }
            }
            say(log, tl("Распаковываю файлы сборки..."));
            tr.setStage(tl("Распаковываю файлы сборки"));
            extractTree(zip, "overrides/", gd, log, tr, cancel);
            extractTree(zip, "client-overrides/", gd, log, tr, cancel);
        } else if (info.format == PackFormat::CurseForge) {
            json j = json::parse(zip.read("manifest.json"));
            std::string ov = j.value("overrides", "overrides");
            if (!ov.empty() && ov.back() != '/') ov += '/';
            tr.total = treeSize(zip, ov);
            json ids = json::array();
            for (auto& f : j.value("files", json::array())) ids.push_back(f.value("fileID", 0));
            if (!ids.empty()) {
                say(log, tl("Получаю список файлов с CurseForge..."));
                json filesResp = cfPost("/mods/files", {{"fileIds", ids}}, api);
                json files = filesResp.value("data", json::array());
                for (auto& f : files) tr.total += f.value("fileLength", 0LL);
                tr.setStage(tl("Скачиваю моды"));
                json modIds = json::array();
                for (auto& f : files) modIds.push_back(f.value("modId", 0));
                std::map<long long, int> classOf;  // modId -> classId (моды / ресурспаки / шейдеры)
                if (!modIds.empty()) {
                    json mods = cfPost("/mods", {{"modIds", modIds}}, api);
                    for (auto& m : mods.value("data", json::array())) classOf[m.value("id", 0LL)] = m.value("classId", 6);
                }
                int i = 0;
                for (auto& f : files) {
                    checkCancel();
                    i++;
                    const std::string fileName = safeZipPath(f.value("fileName", ""));
                    if (fileName.empty() || fileName.find('/') != std::string::npos) continue;
                    const int cls = classOf.count(f.value("modId", 0LL)) ? classOf[f.value("modId", 0LL)] : 6;
                    const char* folder = cls == 12 ? "resourcepacks" : cls == 6552 ? "shaderpacks" : "mods";
                    if (!f.contains("downloadUrl") || f["downloadUrl"].is_null()) {
                        res.skipped.push_back(fileName + tl(" — автор запретил скачивание из сторонних лаунчеров"));
                        continue;
                    }
                    say(log, "[" + std::to_string(i) + "/" + std::to_string(files.size()) + "] " + fileName);
                    std::string sha1;
                    for (auto& h : f.value("hashes", json::array()))
                        if (h.value("algo", 0) == 1) sha1 = h.value("value", "");
                    std::string url = f["downloadUrl"].get<std::string>();
                    for (size_t p = 0; (p = url.find(' ', p)) != std::string::npos;) url.replace(p, 1, "%20");
                    try {
                        downloadChecked(url, gd / folder / fromU8(fileName), sha1, cancel, tr, f.value("fileLength", 0LL));
                    } catch (const std::exception& e) {
                        if (std::string(e.what()) == kCancelled) throw;
                        res.skipped.push_back(fileName + " — " + e.what());
                    }
                }
            }
            say(log, tl("Распаковываю файлы сборки..."));
            tr.setStage(tl("Распаковываю файлы сборки"));
            extractTree(zip, ov, gd, log, tr, cancel);
        } else {
            say(log, tl("Распаковываю файлы сборки..."));
            tr.total = treeSize(zip, "minecraft/");
            tr.setStage(tl("Распаковываю файлы сборки"));
            extractTree(zip, "minecraft/", gd, log, tr, cancel);
            json j = json::parse(zip.read("slac-instance.json"));
            inst.memoryMb = j.value("memoryMb", inst.memoryMb);
            inst.extraJvmArgs = j.value("extraJvmArgs", inst.extraJvmArgs);
            inst.group = j.value("group", inst.group);
            L.updateInstance(inst);
        }
    } catch (...) {
        removeQuietly(inst.dir);  // не оставляем полусозданную сборку
        throw;
    }
    tr.done = tr.total;
    tr.emit(true);
    res.instance = inst;
    return res;
}

bool isAlwaysExcludedFromExport(const std::string& rel) { return skipForExport(rel, true); }
