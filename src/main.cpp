#include <cstdlib>
#include <iostream>

#include "launcher.hpp"
#include "modrinth.hpp"
#include "translations.hpp"
#include "modpack.hpp"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static void usage() {
    std::cout << R"(Slac Launcher

  SlacLauncher account add-offline <ник>
  SlacLauncher account add-ely <логин>
  SlacLauncher account add-ms
  SlacLauncher account list
  SlacLauncher account remove <номер>

  SlacLauncher create <имя> <версия MC> [vanilla|fabric|quilt|forge|neoforge]
  SlacLauncher list
  SlacLauncher play <имя> [номер аккаунта]

  SlacLauncher mod search <сборка> <запрос>
  SlacLauncher mod add <сборка> <slug мода>

  SlacLauncher export <сборка> <mrpack|curseforge|slac> <файл> [--worlds]
  SlacLauncher import <файл> [имя сборки]

  SlacLauncher translations export <папка>   — файлы для репозитория переводов
  SlacLauncher translations update <папка>   — дописать новые ключи в файлы репозитория переводов

Данные хранятся в папке ./data (или в $LAUNCHER_HOME).
Настройки (путь к Java, память, msClientId): data/config.json
)";
}

static void listAccounts(Launcher& L) {
    if (L.accounts.accounts.empty()) std::cout << tl("Аккаунтов нет\n");
    for (size_t i = 0; i < L.accounts.accounts.size(); i++) {
        auto& a = L.accounts.accounts[i];
        std::cout << i << ": " << a.username << "  [" << a.typeName() << "]\n";
    }
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    httpInit();
    std::vector<std::string> a(argv + 1, argv + argc);
    if (a.empty()) {
        usage();
        return 0;
    }

    // Выгрузка встроенных переводов в файлы для репозитория переводов
    if (a[0] == "translations" && a.size() >= 3 && a[1] == "export") {
        try {
            exportTranslations(fs::u8path(a[2]));
            std::cout << "OK: " << a[2] << "\n";
            return 0;
        } catch (const std::exception& e) {
            std::cerr << e.what() << "\n";
            return 1;
        }
    }
    // Дописать новые ключи в существующую папку репозитория переводов
    if (a[0] == "translations" && a.size() >= 3 && a[1] == "update") {
        try {
            for (const auto& u : updateTranslationFiles(fs::u8path(a[2]))) {
                std::cout << u.file << ": +" << u.added.size() << " new";
                if (!u.obsolete.empty()) std::cout << ", " << u.obsolete.size() << " no longer used";
                std::cout << "\n";
                for (const auto& k : u.added) std::cout << "    + " << k << "\n";
            }
            return 0;
        } catch (const std::exception& e) {
            std::cerr << e.what() << "\n";
            return 1;
        }
    }

    try {
        const char* home = std::getenv("LAUNCHER_HOME");
        Launcher L(home ? home : "data");
        // Проценты загрузки в консоли
        L.onProgress = [](long long done, long long total, const std::string& stage) {
            if (total <= 0) return;
            std::cout << "\r" << stage << ": " << (done * 100 / total) << "%   " << std::flush;
        };

        if (a[0] == "account" && a.size() >= 2) {
            const std::string& sub = a[1];
            if (sub == "add-offline" && a.size() >= 3) {
                L.accounts.accounts.push_back(loginOffline(a[2]));
            } else if (sub == "add-ely" && a.size() >= 3) {
                std::string pw = readPassword(tl("Пароль Ely.by: "));
                L.accounts.accounts.push_back(loginElyBy(a[2], pw));
            } else if (sub == "add-ms") {
                L.accounts.accounts.push_back(loginMicrosoft(L.msClientId()));
            } else if (sub == "list") {
                listAccounts(L);
                return 0;
            } else if (sub == "remove" && a.size() >= 3) {
                size_t i = std::stoul(a[2]);
                if (i >= L.accounts.accounts.size()) throw std::runtime_error(tl("Нет такого аккаунта"));
                L.accounts.accounts.erase(L.accounts.accounts.begin() + i);
            } else {
                usage();
                return 1;
            }
            L.accounts.save();
            listAccounts(L);

        } else if (a[0] == "create" && a.size() >= 3) {
            std::string loader = a.size() >= 4 ? a[3] : "vanilla";
            auto inst = L.createAndInstall(a[1], a[2], loader);
            std::cout << tl("Сборка создана: ") << inst.name << " (" << inst.versionId << ")\n"
                      << tl("Папка: ") << inst.gameDir().string() << "\n";

        } else if (a[0] == "list") {
            for (auto& i : L.listInstances())
                std::cout << i.name << "  " << i.mcVersion << "  " << i.loader
                          << (i.loaderVersion.empty() ? "" : " " + i.loaderVersion) << "\n";

        } else if (a[0] == "play" && a.size() >= 2) {
            size_t idx = a.size() >= 3 ? std::stoul(a[2]) : 0;
            if (idx >= L.accounts.accounts.size())
                throw std::runtime_error(tl("Сначала добавьте аккаунт: SlacLauncher account add-offline <ник>"));
            Account& acc = L.accounts.accounts[idx];
            refreshAccount(acc, L.msClientId());
            L.accounts.save();
            int code = L.play(L.getInstance(a[1]), acc);
            std::cout << tl("Игра завершилась с кодом ") << code << "\n";
            return code;

        } else if (a[0] == "export" && a.size() >= 4) {
            // export <сборка> <mrpack|curseforge|slac> <файл> [--worlds]
            const auto inst = L.getInstance(a[1]);
            PackExportOptions opt;
            opt.format = a[2] == "curseforge" ? PackFormat::CurseForge : a[2] == "slac" ? PackFormat::Slac : PackFormat::Modrinth;
            opt.outFile = fs::u8path(a[3]);
            opt.includeWorlds = a.size() >= 5 && a[4] == "--worlds";
            const auto r = exportPack(inst, opt, ModApi{L.curseforgeKey()}, [](const std::string& s) { std::cout << s << "\n"; });
            std::cout << "OK: " << r.linked << " linked, " << r.bundled << " bundled -> " << a[3] << "\n";
        } else if (a[0] == "import" && a.size() >= 2) {
            // import <файл> [имя]
            const fs::path file = fs::u8path(a[1]);
            const PackInfo info = readPackInfo(file);
            const std::string name = a.size() >= 3 ? a[2] : (info.name.empty() ? file.stem().string() : info.name);
            const auto r = importPack(L, file, name, ModApi{L.curseforgeKey()}, [](const std::string& s) { std::cout << s << "\n"; });
            std::cout << "OK: " << r.instance.name << " (" << r.instance.mcVersion << " " << r.instance.loader << ")\n";
            for (auto& s : r.skipped) std::cout << "  skipped: " << s << "\n";
        } else if (a[0] == "mod" && a.size() >= 4) {
            auto inst = L.getInstance(a[2]);
            if (a[1] == "search") {
                for (auto& p : modrinthSearch(inst, a[3]))
                    std::cout << p.slug << "  -  " << p.title << "\n    " << p.description << "\n";
            } else if (a[1] == "add") {
                std::set<std::string> visited;
                modrinthAdd(inst, a[3], visited);
            } else {
                usage();
                return 1;
            }

        } else {
            usage();
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << tl("Ошибка: ") << e.what() << "\n";
        return 1;
    }
    return 0;
}
