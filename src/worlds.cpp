#include "worlds.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

#include "zipfile.hpp"

namespace {
std::string u8(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

// Имя папки из названия мира: без запрещённых в Windows символов
std::string folderNameFor(const std::string& name) {
    std::string out;
    for (char c : name) out += std::string("\\/:*?\"<>|").find(c) == std::string::npos && static_cast<unsigned char>(c) >= 32 ? c : '_';
    while (!out.empty() && (out.back() == '.' || out.back() == ' ')) out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(0, 1);
    return out.empty() ? std::string("World") : out;
}

// Свободное имя папки в saves: «Имя», «Имя (2)», «Имя (3)»...
std::string uniqueFolder(const fs::path& saves, const std::string& base, const std::string& except = {}) {
    std::string name = base;
    for (int i = 2; fs::exists(saves / fs::u8path(name)) && name != except; i++) name = base + " (" + std::to_string(i) + ")";
    return name;
}

Nbt readLevel(const fs::path& levelDat) { return nbtParse(gzipDecompress(readFile(levelDat))); }

void setLevelName(const fs::path& worldDir, const std::string& name) {
    const fs::path p = worldDir / "level.dat";
    std::string rootName;
    Nbt root = nbtParse(gzipDecompress(readFile(p)), &rootName);
    Nbt* data = root.find("Data");
    if (!data || data->type != Nbt::Compound) throw std::runtime_error(tl("В level.dat нет данных мира"));
    data->setString("LevelName", name);
    // резервная копия, как делает сама игра
    std::error_code ec;
    fs::copy_file(p, worldDir / "level.dat_old", fs::copy_options::overwrite_existing, ec);
    writeFile(p, gzipCompress(nbtWrite(root, rootName)));
}

std::string levelName(const fs::path& worldDir, const std::string& fallback) {
    try {
        Nbt root = readLevel(worldDir / "level.dat");
        if (const Nbt* data = root.find("Data")) return data->getString("LevelName", fallback);
    } catch (const std::exception&) {
    }
    return fallback;
}
}  // namespace

fs::path worldsDir(const Instance& inst) { return inst.gameDir() / "saves"; }

std::vector<WorldInfo> listWorlds(const Instance& inst) {
    std::vector<WorldInfo> out;
    const fs::path saves = worldsDir(inst);
    std::error_code ec;
    if (!fs::exists(saves, ec)) return out;
    for (auto& e : fs::directory_iterator(saves, fs::directory_options::skip_permission_denied, ec)) {
        if (!e.is_directory(ec) || !fs::exists(e.path() / "level.dat", ec)) continue;
        WorldInfo w;
        w.dir = e.path();
        w.folder = u8(e.path().filename());
        w.name = w.folder;
        w.hasIcon = fs::exists(e.path() / "icon.png", ec);
        try {
            Nbt root = readLevel(e.path() / "level.dat");
            if (const Nbt* data = root.find("Data")) {
                w.name = data->getString("LevelName", w.folder);
                w.lastPlayed = data->getNum("LastPlayed", 0);
                w.gameType = static_cast<int>(data->getNum("GameType", -1));
                w.hardcore = data->getNum("hardcore", 0) != 0;
                if (const Nbt* v = data->find("Version")) w.version = v->getString("Name");
            }
        } catch (const std::exception&) {
            // повреждённый level.dat — показываем мир по имени папки
        }
        if (w.lastPlayed == 0) {
            const auto ft = fs::last_write_time(e.path() / "level.dat", ec);
            if (!ec)
                w.lastPlayed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::clock_cast<std::chrono::system_clock>(ft).time_since_epoch())
                                   .count();
        }
        out.push_back(std::move(w));
    }
    std::sort(out.begin(), out.end(), [](const WorldInfo& a, const WorldInfo& b) { return a.lastPlayed > b.lastPlayed; });
    return out;
}

std::string renameWorld(const Instance& inst, const std::string& folder, const std::string& newName) {
    const fs::path saves = worldsDir(inst);
    const fs::path dir = saves / fs::u8path(folder);
    if (!fs::exists(dir / "level.dat")) throw std::runtime_error(tl("Мир не найден: ") + folder);
    setLevelName(dir, newName);
    const std::string target = uniqueFolder(saves, folderNameFor(newName), folder);
    if (target != folder) fs::rename(dir, saves / fs::u8path(target));
    return target;
}

std::string copyWorld(const Instance& inst, const std::string& folder) {
    const fs::path saves = worldsDir(inst);
    const fs::path dir = saves / fs::u8path(folder);
    if (!fs::exists(dir / "level.dat")) throw std::runtime_error(tl("Мир не найден: ") + folder);
    const std::string name = levelName(dir, folder) + tl(" (копия)");
    const std::string target = uniqueFolder(saves, folderNameFor(name));
    const fs::path to = saves / fs::u8path(target);
    fs::copy(dir, to, fs::copy_options::recursive);
    std::error_code ec;
    fs::remove(to / "session.lock", ec);  // блокировка игры не нужна в копии
    setLevelName(to, name);
    return target;
}

std::string importWorld(const Instance& inst, const fs::path& source) {
    const fs::path saves = worldsDir(inst);
    fs::create_directories(saves);
    std::error_code ec;
    if (fs::is_directory(source, ec)) {
        if (!fs::exists(source / "level.dat")) throw std::runtime_error(tl("В папке нет level.dat — это не мир Minecraft"));
        const std::string target = uniqueFolder(saves, folderNameFor(u8(source.filename())));
        fs::copy(source, saves / fs::u8path(target), fs::copy_options::recursive);
        fs::remove(saves / fs::u8path(target) / "session.lock", ec);
        return target;
    }
    // zip: ищем level.dat (в корне или в одной папке внутри)
    ZipReader zip(source);
    std::string prefix;
    bool found = false;
    for (auto& e : zip.entries()) {
        if (e.isDir) continue;
        const std::string& n = e.name;
        if (n == "level.dat" || (n.size() > 10 && n.compare(n.size() - 10, 10, "/level.dat") == 0)) {
            const std::string p = n.substr(0, n.size() - 9);  // с завершающим '/' или пусто
            if (!found || p.size() < prefix.size()) prefix = p;
            found = true;
        }
    }
    if (!found) throw std::runtime_error(tl("В архиве нет level.dat — это не мир Minecraft"));
    std::string base = prefix.empty() ? u8(source.stem()) : prefix.substr(0, prefix.size() - 1);
    if (base.find('/') != std::string::npos) base = base.substr(base.rfind('/') + 1);
    const std::string target = uniqueFolder(saves, folderNameFor(base));
    const fs::path to = saves / fs::u8path(target);
    try {
        for (auto& e : zip.entries()) {
            if (e.isDir || e.name.rfind(prefix, 0) != 0) continue;
            const std::string rel = safeZipPath(e.name.substr(prefix.size()));
            if (rel.empty() || rel == "session.lock") continue;
            zip.extract(e.name, to / fs::u8path(rel));
        }
    } catch (...) {
        fs::remove_all(to, ec);
        throw;
    }
    return target;
}

void exportWorld(const Instance& inst, const std::string& folder, const fs::path& zipFile) {
    const fs::path dir = worldsDir(inst) / fs::u8path(folder);
    if (!fs::exists(dir / "level.dat")) throw std::runtime_error(tl("Мир не найден: ") + folder);
    ZipWriter zip(zipFile);
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec) || it->path().filename() == "session.lock") continue;
        const auto rel = fs::relative(it->path(), dir, ec).generic_u8string();
        zip.addFile(it->path(), folder + "/" + std::string(rel.begin(), rel.end()));
    }
    zip.close();
}

// ---------------- servers.dat ----------------

std::vector<ServerEntry> readServers(const Instance& inst) {
    std::vector<ServerEntry> out;
    const fs::path p = inst.gameDir() / "servers.dat";
    std::error_code ec;
    if (!fs::exists(p, ec)) return out;
    Nbt root = nbtParse(readFile(p));  // servers.dat не сжат
    if (const Nbt* list = root.find("servers"))
        for (auto& s : list->list) {
            if (s.type != Nbt::Compound) continue;
            ServerEntry e;
            e.raw = s;
            e.name = s.getString("name");
            e.address = s.getString("ip");
            out.push_back(std::move(e));
        }
    return out;
}

void writeServers(const Instance& inst, const std::vector<ServerEntry>& servers) {
    const fs::path p = inst.gameDir() / "servers.dat";
    Nbt list;
    list.type = Nbt::List;
    list.listType = Nbt::Compound;
    for (auto& s : servers) {
        Nbt e = s.raw;
        e.type = Nbt::Compound;
        e.setString("name", s.name);
        e.setString("ip", s.address);
        list.list.push_back(std::move(e));
    }
    Nbt root;
    std::error_code ec;
    if (fs::exists(p, ec)) {
        try {
            root = nbtParse(readFile(p));
        } catch (const std::exception&) {
            root = Nbt{};
        }
    }
    if (Nbt* old = root.find("servers")) *old = list;
    else root.items.emplace_back("servers", list);
    fs::create_directories(p.parent_path());
    writeFile(p, nbtWrite(root));
}
