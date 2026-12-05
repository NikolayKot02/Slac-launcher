#pragma once
#include <map>
#include <string>
#include <vector>
#include "launcher.hpp"

struct ConfigEntry {
    enum class Type { Bool, Int, Float, String };
    Type type = Type::String;
    std::string section;
    std::string key;
    std::string value;
    std::string comment;
    size_t line = 0;
    size_t valueStart = 0, valueLen = 0;
    char quote = 0;
};

struct ConfigFile {
    fs::path path;
    std::vector<std::string> lines;
    std::vector<ConfigEntry> entries;
    std::string eol = "\n";
    bool finalNewline = true;
    std::string header;
    std::map<std::string, std::string> sectionComments;
};

std::vector<fs::path> listConfigFiles(const Instance& inst);
fs::path configDir(const Instance& inst);

ConfigFile parseConfigFile(const fs::path& path);
void setConfigValue(ConfigFile& f, size_t entryIndex, const std::string& value);
void saveConfigFile(ConfigFile& f);
