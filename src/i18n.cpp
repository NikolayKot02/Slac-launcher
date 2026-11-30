#include "i18n.hpp"

#include <cstdlib>
#include <string_view>
#include <unordered_map>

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
}  // namespace

void setLanguage(const std::string& code) {
    g_lang = (code == "en" || code == "uk") ? code : "ru";
}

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

const char* tl(const char* ru) { return tl(ru, g_lang); }

const char* tl(const char* ru, const std::string& lang) {
    if (!ru || (lang != "en" && lang != "uk")) return ru;
    auto it = index().find(ru);
    if (it == index().end()) return ru;
    const char* t = lang == "en" ? it->second->en : it->second->uk;
    return (t && *t) ? t : ru;
}
