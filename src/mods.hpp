#pragma once
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "launcher.hpp"

// Каталоги контента: Modrinth и CurseForge. Моды, ресурспаки и шейдеры: поиск, подробности,
// установка (моды — с обязательными зависимостями), список установленного и обновления.

enum class ModSource { Modrinth, CurseForge };
enum class ContentType { Mod, ResourcePack, Shader, DataPack };  // DataPack — наборы данных мира

const char* modSourceName(ModSource s);
const char* contentFolder(ContentType t);  // mods | resourcepacks | shaderpacks | datapacks
// Папка контента; у наборов данных это папка мира (Instance::contentRoot = saves/<мир>)
inline fs::path contentDir(const Instance& inst, ContentType t) {
    return (inst.contentRoot.empty() ? inst.gameDir() : inst.contentRoot) / contentFolder(t);
}

struct ModProject {
    ModSource source = ModSource::Modrinth;
    ContentType type = ContentType::Mod;
    std::string id, slug, title, description, author, iconUrl, pageUrl, updated;
    std::vector<std::string> categories;
    long long downloads = 0, follows = 0;

    // Уникальный ключ: "modrinth:<id>" или "curseforge:<id>"
    std::string key() const;
};

struct ModDetails {
    std::string body;          // полное описание
    bool bodyIsHtml = false;   // CurseForge отдаёт HTML, Modrinth — Markdown
    std::string license;
    std::string versionName;   // подходящая версия под сборку (пусто — нет совместимой)
    std::string fileName;
    std::vector<std::string> requiredDeps;                    // названия обязательных зависимостей
    std::vector<std::pair<std::string, std::string>> links;  // подпись, адрес
};

// Параметры доступа к каталогам
struct ModApi {
    std::string curseforgeKey;  // API-ключ CurseForge (console.curseforge.com)
};

std::vector<ModProject> searchMods(ModSource src, ContentType type, const Instance& inst,
                                   const std::string& query, const ModApi& api);
ModDetails fetchModDetails(const ModProject& p, const Instance& inst, const ModApi& api);

// Ставит проект в нужную папку. Для модов — рекурсивно с обязательными зависимостями.
// visited — ключи уже обработанных проектов, общий на всю пачку, чтобы одна зависимость
// не качалась дважды. log(сообщение) вызывается из рабочего потока.
void installMod(ModSource src, ContentType type, const Instance& inst, const std::string& projectId,
                const ModApi& api, std::set<std::string>& visited,
                const std::function<void(const std::string&)>& log = {},
                const std::string& versionId = {});  // пусто — самая свежая подходящая версия

// Версия проекта (Modrinth — версия, CurseForge — файл)
struct ModVersion {
    std::string id;        // id версии Modrinth / id файла CurseForge
    std::string name;      // название версии
    std::string type;      // release | beta | alpha
    std::string date;      // ISO 8601
    std::string fileName, url, sha1;
    std::vector<std::string> gameVersions;
};
// Версии проекта, подходящие сборке (версия Minecraft и загрузчик). Новые первыми.
std::vector<ModVersion> listModVersions(ModSource src, ContentType type, const Instance& inst,
                                        const std::string& projectId, const ModApi& api);
// Индекс версии, которую лаунчер ставит по умолчанию: самый свежий релиз (или просто самая свежая). -1 — пусто.
int defaultVersionIndex(const std::vector<ModVersion>& versions);

// Ключи проектов, установленных в папку (файл которых ещё лежит на месте)
std::set<std::string> installedModKeys(const Instance& inst, ContentType type = ContentType::Mod);

// ---------- установленное ----------
struct InstalledItem {
    std::string fileName;  // имя на диске (может оканчиваться на .disabled)
    bool enabled = true;
    bool isDir = false;
    long long size = 0;

    // заполняется identifyInstalled, если файл удалось опознать в каталоге
    bool known = false;
    ModSource source = ModSource::Modrinth;
    std::string projectId, versionId, versionDate, title, version, description, iconUrl, pageUrl;

    // заполняется checkUpdates
    std::string newVersion, newFileName, newUrl, newSha1;
    bool hasUpdate() const { return !newFileName.empty(); }

    std::string baseName() const;   // имя без .disabled
    std::string displayTitle() const { return title.empty() ? baseName() : title; }
};

// Быстро: только список файлов в папке, без сети
std::vector<InstalledItem> scanInstalled(const Instance& inst, ContentType type);
// По сети: названия, версии и иконки (Modrinth по SHA1 файла, CurseForge — по индексу лаунчера).
// Сетевые ошибки не бросает — неопознанные файлы просто остаются с именем файла.
void identifyInstalled(const Instance& inst, ContentType type, std::vector<InstalledItem>& items,
                       const ModApi& api);
// Ищет новые версии для опознанных файлов. Возвращает число найденных обновлений.
int checkUpdates(const Instance& inst, ContentType type, std::vector<InstalledItem>& items, const ModApi& api);
// Скачивает новую версию и удаляет старую (состояние «выключен» сохраняется)
void applyUpdate(const Instance& inst, ContentType type, InstalledItem& item);
// Ставит выбранную версию вместо установленной (опознанной) — новее или старее
void switchVersion(const Instance& inst, ContentType type, InstalledItem& item, const ModVersion& version);
void setItemEnabled(const Instance& inst, ContentType type, InstalledItem& item, bool enabled);
void removeInstalled(const Instance& inst, ContentType type, const InstalledItem& item);

// Скачивает картинку (иконку, изображение из описания) с кэшем на диске. Пустая строка при ошибке.
std::string fetchCachedImage(const fs::path& cacheDir, const std::string& url);

// Проверка API-ключа CurseForge: пустая строка — ключ рабочий, иначе текст ошибки
std::string checkCurseForgeKey(const std::string& key);
