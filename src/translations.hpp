#pragma once
#include <string>
#include <vector>
#include "util.hpp"

struct LanguageInfo {
    std::string code;
    std::string name;
};

std::vector<LanguageInfo> availableLanguages(const fs::path& cacheDir);

bool applyCachedTranslation(const fs::path& cacheDir);

bool refreshTranslations(const std::string& repo, const std::string& branch, const fs::path& cacheDir);

void exportTranslations(const fs::path& outDir);

struct TranslationFileUpdate {
    std::string file;
    std::vector<std::string> added;
    std::vector<std::string> obsolete;
};
std::vector<TranslationFileUpdate> updateTranslationFiles(const fs::path& dir);
