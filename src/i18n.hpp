#pragma once
#include <string>
#include <unordered_map>
#include <vector>

void setLanguage(const std::string& code);
const std::string& currentLanguage();
std::string systemLanguage();

const char* tl(const char* ru);
const char* tl(const char* ru, const std::string& lang);

void setTranslationOverlay(const std::string& lang, std::unordered_map<std::string, std::string> map);
void clearTranslationOverlay();

struct BuiltinTranslation {
    const char* ru;
    const char* en;
    const char* uk;
};
std::vector<BuiltinTranslation> builtinTranslations();
