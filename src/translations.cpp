#include "translations.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>

#include "updater.hpp"

namespace {
const LanguageInfo kBuiltin[] = {{"en", "English"}, {"ru", "Русский"}, {"uk", "Українська"}};

// Ключи в файлах переводов — английский текст. Где у разных русских строк одинаковый английский
// (падежи, «Отмена»/«Отменить»…), ключ уточняется контекстом, чтобы каждая строка переводилась отдельно.
const std::pair<const char*, const char*> kKeyOverrides[] = {
    {" шт. ", " pcs. "},
    {"✓ установлена", "✓ installed (feminine)"},
    {"Отменить", "Cancel (action)"},
    {"Отменяю...", "Cancelling... (in progress)"},
    {"Загрузка", "Download (process)"},
    {"папка", "folder (lowercase)"},
    {"Папка с ", "Folder with "},
    {"У вас: ", "You have: "},
    {"моды", "mods (lowercase)"},
    {"модов", "mods (genitive)"},
    {"модами", "mods (instrumental)"},
    {"ресурспаки", "resource packs (lowercase)"},
    {"ресурспаков", "resource packs (genitive)"},
    {"ресурспаками", "resource packs (instrumental)"},
    {"шейдеры", "shaders (lowercase)"},
    {"шейдеров", "shaders (genitive)"},
    {"шейдерами", "shaders (instrumental)"},
    {"Найти", "Find"},
    {"Вход не выполнен", "Sign-in failed (browser page)"},
    {"Импортировать", "Import (button)"},
    {"Экспортировать", "Export (button)"},
    {"наборы данных", "data packs (lowercase)"},
    {"наборов данных", "data packs (genitive)"},
    {"наборами данных", "data packs (instrumental)"},
    {"набора данных", "data pack (genitive)"},
};

struct KeyedEntry {
    std::string key;  // английский ключ
    const char* ru;
    const char* en;
    const char* uk;
};

// Все строки лаунчера с английскими ключами (уникальными)
const std::vector<KeyedEntry>& keyedEntries() {
    static const std::vector<KeyedEntry> list = [] {
        std::map<std::string, std::string> overrides;
        for (auto& [ru, key] : kKeyOverrides) overrides[ru] = key;
        std::vector<KeyedEntry> out;
        std::map<std::string, int> used;
        for (const auto& e : builtinTranslations()) {
            auto ov = overrides.find(e.ru);
            std::string key = ov != overrides.end() ? ov->second : std::string(e.en && *e.en ? e.en : e.ru);
            // страховка: если новая строка совпала по-английски с уже существующей — номер в скобках
            if (int n = ++used[key]; n > 1) key += " (" + std::to_string(n) + ")";
            out.push_back({key, e.ru, e.en, e.uk});
        }
        return out;
    }();
    return list;
}

json readJsonFile(const fs::path& p) {
    std::error_code ec;
    if (!fs::exists(p, ec)) return nullptr;
    json j = json::parse(readFile(p), nullptr, false);
    return j.is_discarded() ? json(nullptr) : j;
}

bool validCode(const std::string& c) {
    if (c.empty() || c.size() > 12) return false;
    for (char ch : c)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')) return false;
    return true;
}

// Пишет файл, только если содержимое изменилось
bool writeIfChanged(const fs::path& p, const std::string& data) {
    std::error_code ec;
    if (fs::exists(p, ec) && readFile(p) == data) return false;
    writeFile(p, data);
    return true;
}

std::string rawUrl(const std::string& repo, const std::string& branch, const std::string& file) {
    return "https://raw.githubusercontent.com/" + repo + "/" + branch + "/" + file;
}

const char* kReadme = R"(# Slac Launcher — Translations

This repository contains the interface translations for **Slac Launcher**.
The launcher downloads them on startup (branch `main`) and applies them right away —
no launcher update is needed to fix a translation or to add a new language.

## About Slac Launcher

Slac Launcher is a desktop Minecraft: Java Edition launcher for Windows, written in C++ and Qt 6.

- **Instances** — separate game folders with their own Minecraft version, mod loader
  (vanilla, Fabric or Quilt), memory, JVM arguments and Java. The version and the loader
  can be changed at any time.
- **Mods, resource packs and shaders** from **Modrinth** and **CurseForge**: search with
  descriptions and images, install several at once, required dependencies are downloaded
  automatically, pick a specific version, update, enable/disable and remove installed ones.
- **Java** — the right Java runtime for each Minecraft version is downloaded automatically
  (or chosen manually).
- **Accounts** — Microsoft, Ely.by and offline.
- **Console** — game output inside the launcher, with the log of the last run.
- **Updates** — the launcher checks GitHub Releases and installs new versions itself.
- **Languages** — English, Russian and Ukrainian are built in; more can be added here.

## Files

| File | Purpose |
|---|---|
| `languages.json` | List of languages shown in the launcher settings. `code` is the file name, `name` is the language name written in that language. |
| `en.json`, `ru.json`, `uk.json`, … | Translations. **Key** — the English source text, **value** — the translation. |
| `template.json` | Every launcher string with an empty translation — a starting point for a new language. |

Some keys have a context in parentheses, e.g. `mods (genitive)` or `Cancel (action)`.
The same English word is used in several places where other languages need different
forms — translate the key according to its context and do not copy the parentheses.

## Fixing a translation

Edit the value in the right `<code>.json` file and commit. Do **not** change the keys —
the launcher finds strings by them. An empty value means the built-in translation
(or the English text) is used.

Keep placeholders such as `%1`, `%2` and line breaks `\n` — the launcher puts values there.

## Adding a language

1. Copy `template.json` to `<code>.json` (for example `de.json`) and fill in the translations.
2. Add the language to `languages.json`: `{"code": "de", "name": "Deutsch"}`.
3. Commit. The language appears in the launcher (Settings → Choose language) after a restart.

## Updating the files

When the launcher gets new strings, regenerate the files from the launcher sources:

```
slac-cli translations export <folder>
```

and copy the **new keys** into the files here (do not overwrite translations edited in this repository).
)";
}  // namespace

std::vector<LanguageInfo> availableLanguages(const fs::path& cacheDir) {
    std::vector<LanguageInfo> out(std::begin(kBuiltin), std::end(kBuiltin));
    const json j = readJsonFile(cacheDir / "languages.json");
    if (!j.is_object() || !j.contains("languages") || !j["languages"].is_array()) return out;
    for (const auto& l : j["languages"]) {
        if (!l.is_object()) continue;
        const std::string code = l.value("code", "");
        const std::string name = l.value("name", code);
        if (!validCode(code)) continue;
        bool found = false;
        for (auto& e : out)
            if (e.code == code) {
                if (!name.empty()) e.name = name;  // название из репозитория важнее
                found = true;
            }
        if (!found) out.push_back({code, name.empty() ? code : name});
    }
    return out;
}

bool applyCachedTranslation(const fs::path& cacheDir) {
    const std::string lang = currentLanguage();
    const json j = readJsonFile(cacheDir / (lang + ".json"));
    if (!j.is_object()) {
        clearTranslationOverlay();
        return false;
    }
    // в файле ключи английские, а код лаунчера спрашивает по русскому тексту
    std::unordered_map<std::string, std::string> map;
    for (const auto& e : keyedEntries()) {
        auto it = j.find(e.key);
        if (it != j.end() && it->is_string() && !it->get<std::string>().empty()) map[e.ru] = it->get<std::string>();
    }
    setTranslationOverlay(lang, std::move(map));
    return true;
}

bool refreshTranslations(const std::string& repoIn, const std::string& branch, const fs::path& cacheDir) {
    const std::string repo = normalizeGithubRepo(repoIn);
    if (repo.empty()) return false;
    const auto r = httpGet(rawUrl(repo, branch, "languages.json"));
    if (r.status == 404) throw std::runtime_error(tl("В репозитории переводов нет файла languages.json"));
    if (r.status != 200) throw std::runtime_error("Translations: HTTP " + std::to_string(r.status));
    const json langs = json::parse(r.body, nullptr, false);
    if (!langs.is_object() || !langs.contains("languages") || !langs["languages"].is_array())
        throw std::runtime_error(tl("Неверный формат languages.json в репозитории переводов"));

    fs::create_directories(cacheDir);
    bool changed = writeIfChanged(cacheDir / "languages.json", r.body);
    for (const auto& l : langs["languages"]) {
        const std::string code = l.is_object() ? l.value("code", "") : "";
        if (!validCode(code)) continue;
        const auto f = httpGet(rawUrl(repo, branch, code + ".json"));
        if (f.status != 200) continue;  // язык объявлен, но файла ещё нет
        const json t = json::parse(f.body, nullptr, false);
        if (!t.is_object()) continue;    // битый файл не затирает рабочий кэш
        changed |= writeIfChanged(cacheDir / (code + ".json"), f.body);
    }
    return changed;
}

std::vector<TranslationFileUpdate> updateTranslationFiles(const fs::path& dir) {
    std::vector<TranslationFileUpdate> report;
    // какие файлы есть: из languages.json + template.json
    std::vector<std::string> codes;
    const json langs = readJsonFile(dir / "languages.json");
    if (langs.is_object() && langs.contains("languages") && langs["languages"].is_array())
        for (const auto& l : langs["languages"]) {
            const std::string c = l.is_object() ? l.value("code", "") : "";
            if (validCode(c)) codes.push_back(c);
        }
    for (const char* b : {"en", "ru", "uk"})
        if (std::find(codes.begin(), codes.end(), b) == codes.end()) codes.push_back(b);

    std::map<std::string, bool> known;
    for (const auto& e : keyedEntries()) known[e.key] = true;

    auto process = [&](const std::string& fileName, const std::string& code) {
        const fs::path p = dir / fileName;
        json j = readJsonFile(p);
        const bool existed = j.is_object();
        if (!existed) j = json::object();
        TranslationFileUpdate u;
        u.file = fileName;
        for (const auto& e : keyedEntries()) {
            if (j.contains(e.key)) continue;
            // встроенный перевод для en / ru / uk, для остальных языков и шаблона — пусто (перевести вручную)
            const char* v = code == "en" ? e.en : code == "ru" ? e.ru : code == "uk" ? e.uk : "";
            j[e.key] = v ? v : "";
            u.added.push_back(e.key);
        }
        for (auto it = j.begin(); it != j.end(); ++it)
            if (!known.count(it.key())) u.obsolete.push_back(it.key());
        if (!u.added.empty() || !existed) writeFile(p, j.dump(2) + "\n");
        report.push_back(std::move(u));
    };
    for (const auto& c : codes) process(c + ".json", c);
    process("template.json", "");
    return report;
}

void exportTranslations(const fs::path& outDir) {
    fs::create_directories(outDir);
    json en = json::object(), ru = json::object(), uk = json::object(), tpl = json::object();
    for (const auto& e : keyedEntries()) {
        en[e.key] = e.en ? e.en : "";
        ru[e.key] = e.ru;
        uk[e.key] = e.uk ? e.uk : "";
        tpl[e.key] = "";
    }
    json langs = {{"languages", json::array({{{"code", "en"}, {"name", "English"}},
                                             {{"code", "ru"}, {"name", "Русский"}},
                                             {{"code", "uk"}, {"name", "Українська"}}})}};
    writeFile(outDir / "languages.json", langs.dump(2) + "\n");
    writeFile(outDir / "en.json", en.dump(2) + "\n");
    writeFile(outDir / "ru.json", ru.dump(2) + "\n");
    writeFile(outDir / "uk.json", uk.dump(2) + "\n");
    writeFile(outDir / "template.json", tpl.dump(2) + "\n");
    writeFile(outDir / "README.md", kReadme);
}
