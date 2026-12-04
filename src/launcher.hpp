#pragma once
#include <atomic>
#include <cctype>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "accounts.hpp"
#include "util.hpp"

// Вставьте сюда ID вашего приложения из Azure — тогда вход через Microsoft будет работать
// «из коробки», без ввода Client ID в настройках (как в Prism Launcher).
inline constexpr const char* kBuiltinMsClientId = "";

// API-ключ CurseForge, вшитый в лаунчер: с ним каталог CurseForge работает у всех сразу.
// В репозитории здесь пусто. При сборке на GitHub Actions шаг «Secrets into code» (build.yml) вписывает
// сюда ключ из секрета CURSEFORGE_API_KEY — только в копию на сборочной машине, в git он не попадает.
// Строку с пустыми кавычками ниже не меняйте: сборка ищет её как есть.
// Ключ, введённый пользователем в настройках лаунчера, важнее встроенного.
inline constexpr const char* kBuiltinCurseForgeKey = "";

// Убирает пробелы, переносы строк и кавычки вокруг ключа — частая ошибка при копировании
inline std::string cleanApiKey(const std::string& key) {
    std::string out;
    for (char c : key)
        if (!std::isspace(static_cast<unsigned char>(c))) out += c;
    while (!out.empty() && (out.front() == '"' || out.front() == '\x27')) out.erase(0, 1);
    while (!out.empty() && (out.back() == '"' || out.back() == '\x27')) out.pop_back();
    return out;
}

// Текст ошибки, когда пользователь сам отменил загрузку
inline constexpr const char* kCancelled = "Отменено";

struct Config {
    std::string javaPath;  // пусто = автоматически (лаунчер сам ставит нужную Java)
    std::string msClientId;
    std::string curseforgeKey;
    std::string language;  // ru | en | uk; пусто = как в системе
    int memoryMb = 4096;
};

// Java-рантайм Mojang (тот же, что ставит официальный лаунчер)
struct JavaRuntime {
    std::string component;  // например java-runtime-delta
    std::string version;    // например 21.0.7
    int major = 0;
    bool installed = false;
    std::string installedVersion;
    fs::path exe;           // javaw.exe внутри папки лаунчера
};

struct Instance {
    std::string name;
    std::string mcVersion;
    std::string loader = "vanilla";  // vanilla | fabric | quilt | forge | neoforge
    std::string group;               // группа в списке (необязательно)
    std::string loaderVersion;
    std::string versionId;           // что реально запускаем (для Fabric: fabric-loader-X-Y)
    std::string extraJvmArgs;
    std::string javaPath;            // пусто = как в настройках лаунчера
    bool openConsole = false;        // открывать консоль лаунчера при запуске игры
    int memoryMb = 4096;
    fs::path dir;

    fs::path gameDir() const { return dir / ".minecraft"; }
    fs::path contentRoot;  // не сохраняется: куда ставить контент вместо .minecraft (папка мира для наборов данных)
};

class Launcher {
public:
    explicit Launcher(fs::path root);

    fs::path root;
    Config cfg;
    AccountStore accounts;

    Instance createInstance(const std::string& name, const std::string& mcVersion,
        const std::string& loader, const std::string& loaderVersion = "",
        const std::string& group = "");
    // Создаёт сборку И сразу скачивает версию (клиент, библиотеки, ассеты, загрузчик).
    // Если загрузка не удалась или отменена, недосозданная сборка удаляется.
    Instance createAndInstall(const std::string& name, const std::string& mcVersion,
        const std::string& loader, const std::string& loaderVersion = "",
        const std::string& group = "");
    // Докачивает всё нужное для сборки (ничего не делает, если всё уже скачано).
    void install(const Instance& inst);
    // Смена версии Minecraft / загрузчика: скачивает новую версию и возвращает копию сборки
    // с новыми mcVersion, loader, loaderVersion, versionId. Саму сборку не сохраняет —
    // если загрузка не удалась, старая версия остаётся. Можно звать из рабочего потока.
    Instance prepareVersion(const Instance& inst, const std::string& mcVersion,
        const std::string& loader, const std::string& loaderVersion);

    // Client ID для входа через Microsoft: из настроек, иначе встроенный
    std::string msClientId() const { return cfg.msClientId.empty() ? kBuiltinMsClientId : cfg.msClientId; }

    // API-ключ CurseForge: из настроек, иначе встроенный
    std::string curseforgeKey() const {
        return cleanApiKey(cleanApiKey(cfg.curseforgeKey).empty() ? kBuiltinCurseForgeKey : cfg.curseforgeKey);
    }

    std::vector<Instance> listInstances();
    Instance getInstance(const std::string& name);
    void updateInstance(Instance& instance);
    void saveConfig();

    // Необязательный колбэк прогресса. Вызывается из рабочих потоков!
    std::function<void(const std::string&)> onStatus;

    // Прогресс загрузки в байтах. Вызывается из рабочих потоков (не чаще ~12 раз в секунду)!
    // Когда total == 0 — загрузка закончена (или качать было нечего), окно прогресса можно убрать.
    std::function<void(long long done, long long total, const std::string& stage)> onProgress;
    // Просит прервать текущую загрузку (можно вызывать из любого потока).
    void cancelDownload() { cancel_ = true; }
    // Принудительно закрывает запущенную игру (можно вызывать из любого потока).
    void stopGame() { stopGame_ = true; }

    // ---- Java ----
    // Список рантаймов Mojang для этой системы (нужен интернет) с отметкой, какие уже стоят
    std::vector<JavaRuntime> javaRuntimes();
    // Только установленные (без сети)
    std::vector<JavaRuntime> installedJavaRuntimes() const;
    // Скачивает рантайм в root/java/<component>. Возвращает путь к javaw. Прогресс — через onProgress.
    fs::path installJava(const std::string& component);
    void removeJava(const std::string& component);
    fs::path javaExe(const std::string& component) const;
    // Какой Java запускать сборку (при «авто» может скачать нужную)
    std::string resolveJava(const Instance& inst, const json& version);
    // Какая Java нужна версии Minecraft (0 — неизвестно, версия ещё не скачана)
    int requiredJavaMajor(const Instance& inst) const;

    // Вывод запущенной игры построчно (имя сборки, строка). Вызывается из рабочего потока!
    std::function<void(const std::string&, const std::string&)> onGameOutput;

    // Докачивает всё нужное и запускает игру. Возвращает код выхода Java.
    int play(const Instance& inst, Account& acc);

private:
    json loadVersionJson(const std::string& id);
    json resolve(const std::string& id);
    void installFabricLike(Instance& inst);
    void installForgeLike(Instance& inst);  // Forge / NeoForge через официальный установщик
    void report(const std::string& s) { if (onStatus) onStatus(s); }
    void saveInstance(const Instance& inst);
    void ensureFile(const std::string& url, const fs::path& dst, const std::string& sha1,
        long long size);
    fs::path ensureAuthlib();
    void installAll(const json& v, std::vector<fs::path>& libPaths);
    void addBytes(long long n);
    void emitProgress(bool force);
    fs::path installJavaImpl(const std::string& component);

    std::atomic<bool> cancel_{false};
    std::atomic<bool> stopGame_{false};
    std::atomic<long long> dlDone_{0}, dlTotal_{0}, lastEmitMs_{0};
    std::string stage_;
};
