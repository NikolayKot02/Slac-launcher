#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "launcher.hpp"
#include "mods.hpp"

// Экспорт и импорт сборок:
//   Modrinth   (.mrpack)   — моды/ресурспаки/шейдеры, которые есть на Modrinth, записываются ссылками,
//                            остальное (конфиги, свои файлы) кладётся в overrides/;
//   CurseForge (.zip)      — manifest.json со ссылками на файлы CurseForge (поиск по отпечатку файла),
//                            остальное — в overrides/;
//   Slac       (.slacpack) — вся сборка целиком: настройки сборки + все файлы игры.

enum class PackFormat { Modrinth, CurseForge, Slac };

const char* packExtension(PackFormat f);  // ".mrpack" / ".zip" / ".slacpack"

struct PackExportOptions {
    PackFormat format = PackFormat::Modrinth;
    fs::path outFile;
    std::string name;
    std::string version = "1.0.0";
    std::string author;
    bool includeWorlds = false;  // папка saves
    // Папки и файлы сборки (пути относительно .minecraft, через /), которые не попадут в экспорт
    std::vector<std::string> exclude;
};

struct PackExportResult {
    int linked = 0;   // файлов записано ссылками на Modrinth / CurseForge
    int bundled = 0;  // файлов положено в архив
};

using PackLog = std::function<void(const std::string&)>;
// Прогресс импорта в байтах: сделано, всего, что сейчас происходит. Вызывается из рабочего потока.
using PackProgress = std::function<void(long long done, long long total, const std::string& stage)>;

PackExportResult exportPack(const Instance& inst, const PackExportOptions& opt, const ModApi& api, const PackLog& log = {});

// Служебное, что никогда не экспортируется (logs, crash-reports, screenshots, кэш...)
bool isAlwaysExcludedFromExport(const std::string& rel);

struct PackInfo {
    PackFormat format = PackFormat::Modrinth;
    std::string name, version, mcVersion, loader = "vanilla", loaderVersion;
};

// Определяет формат архива и читает его описание (быстро, без скачиваний)
PackInfo readPackInfo(const fs::path& file);

struct PackImportResult {
    Instance instance;
    std::vector<std::string> skipped;  // что не удалось скачать (нужно поставить вручную)
};

// Создаёт сборку name из архива: версия и загрузчик, моды по ссылкам, файлы из архива.
// Если что-то пошло не так, недосозданная сборка удаляется.
PackImportResult importPack(Launcher& L, const fs::path& file, const std::string& name, const ModApi& api,
                            const PackLog& log = {}, const std::atomic<bool>* cancel = nullptr,
                            const PackProgress& progress = {});
