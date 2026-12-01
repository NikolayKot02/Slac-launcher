#include "i18n.hpp"

#include <atomic>
#include <cctype>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {
struct Entry {
    const char* ru;
    const char* en;
    const char* uk;
};

const Entry kTable[] = {
#include "i18n_table.inc"
};

std::string g_lang = "ru";

const std::unordered_map<std::string_view, const Entry*>& index() {
    static const std::unordered_map<std::string_view, const Entry*> map = [] {
        std::unordered_map<std::string_view, const Entry*> m;
        for (const auto& e : kTable) m.emplace(e.ru, &e);
        return m;
    }();
    return map;
}

// Перевод, загруженный из файла (репозиторий переводов). Важнее встроенной таблицы.
// Старые версии не удаляются: tl() отдаёт указатели на их строки, они должны жить до конца программы.
struct Overlay {
    std::string lang;
    std::unordered_map<std::string, std::string> map;
};
std::mutex g_overlayMx;
std::vector<std::unique_ptr<Overlay>> g_overlays;
std::atomic<const Overlay*> g_overlay{nullptr};

bool validCode(const std::string& c) {
    if (c.empty() || c.size() > 12) return false;
    for (char ch : c)
        if (!(std::islower(static_cast<unsigned char>(ch)) || std::isdigit(static_cast<unsigned char>(ch)) || ch == '-' ||
              ch == '_'))
            return false;
    return true;
}
}  // namespace

void setLanguage(const std::string& code) { g_lang = validCode(code) ? code : "ru"; }

const std::string& currentLanguage() { return g_lang; }

std::string systemLanguage() {
#ifdef _WIN32
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_UKRAINIAN: return "uk";
        case LANG_RUSSIAN:
        case LANG_BELARUSIAN: return "ru";
        default: return "en";
    }
#else
    const char* l = std::getenv("LANG");
    std::string s = l ? l : "";
    if (s.rfind("uk", 0) == 0) return "uk";
    if (s.rfind("ru", 0) == 0 || s.rfind("be", 0) == 0) return "ru";
    return "en";
#endif
}

void setTranslationOverlay(const std::string& lang, std::unordered_map<std::string, std::string> map) {
    auto o = std::make_unique<Overlay>();
    o->lang = lang;
    o->map = std::move(map);
    std::lock_guard<std::mutex> lock(g_overlayMx);
    g_overlays.push_back(std::move(o));
    g_overlay = g_overlays.back().get();
}

void clearTranslationOverlay() { g_overlay = nullptr; }

const char* tl(const char* ru) { return tl(ru, g_lang); }

const char* tl(const char* ru, const std::string& lang) {
    if (!ru) return ru;
    // 1) перевод из репозитория переводов
    if (const Overlay* o = g_overlay.load(); o && o->lang == lang) {
        auto it = o->map.find(ru);
        if (it != o->map.end() && !it->second.empty()) return it->second.c_str();
    }
    // 2) встроенная таблица (en, uk)
    if (lang != "en" && lang != "uk") return ru;
    auto it = index().find(ru);
    if (it == index().end()) return ru;
    const char* t = lang == "en" ? it->second->en : it->second->uk;
    return (t && *t) ? t : ru;
}

std::vector<BuiltinTranslation> builtinTranslations() {
    std::vector<BuiltinTranslation> out;
    out.reserve(std::size(kTable));
    for (const auto& e : kTable) out.push_back({e.ru, e.en, e.uk});
    return out;
}
