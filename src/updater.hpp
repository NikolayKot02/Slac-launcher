#pragma once
#include <string>
#include "util.hpp"

// Обновление лаунчера через GitHub Releases.
//
// ВЕРСИЯ ЛАУНЧЕРА ЗАДАЁТСЯ ТОЛЬКО ЗДЕСЬ. Её же читают установщик (installer/SlacLauncher.iss)
// и сборка на GitHub Actions. Чтобы выпустить обновление: поднимите версию, закоммитьте
// и запушьте тег v<версия> (например v0.2.0).
// Формат строки ниже не меняйте — установщик и сборка ищут её как есть.
#define SLAC_VERSION "1.3.1"

// Репозиторий GitHub с релизами: ссылка или «владелец/имя»
#define SLAC_GITHUB_REPO "https://github.com/Slac-launcher/Slac-launcher"

// Репозиторий GitHub с переводами лаунчера (ссылка или «владелец/имя») и его ветка.
// Пусто — только встроенные переводы. Устройство репозитория — в translations.hpp.
#define SLAC_TRANSLATIONS_REPO "https://github.com/Slac-launcher/Slac-translation" 
#define SLAC_TRANSLATIONS_BRANCH "main"

inline constexpr const char* kAppVersion = SLAC_VERSION;
inline constexpr const char* kUpdateRepo = SLAC_GITHUB_REPO;
inline constexpr const char* kTranslationsRepo = SLAC_TRANSLATIONS_REPO;
inline constexpr const char* kTranslationsBranch = SLAC_TRANSLATIONS_BRANCH;

// "https://github.com/owner/name(.git)(/)" или "owner/name" -> "owner/name"
std::string normalizeGithubRepo(std::string repo);

struct ReleaseInfo {
    std::string tag;          // v1.2.0
    std::string version;      // 1.2.0
    std::string name;         // заголовок релиза
    std::string notes;        // описание (Markdown)
    std::string pageUrl;      // страница релиза на GitHub
    std::string publishedAt;  // ISO 8601
    std::string setupUrl, setupName;        // установщик SlacLauncher-Setup-*.exe
    long long setupSize = 0;
    std::string portableUrl, portableName;  // портативный *-portable-*.zip
    long long portableSize = 0;
};

// Последний релиз (не черновик и не пре-релиз). Бросает исключение при ошибке сети/API.
ReleaseInfo fetchLatestRelease(const std::string& repo);

// true, если версия a новее b. Понимает «1.2.3», «v1.2.3», «0.1.0-dev.5»
// (версия с суффиксом считается старше той же версии без него: 1.0.0-dev < 1.0.0).
bool isNewerVersion(const std::string& a, const std::string& b);
