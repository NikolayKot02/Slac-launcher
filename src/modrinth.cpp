#include "modrinth.hpp"

#include <iostream>

std::vector<ModrinthProject> modrinthSearch(const Instance& inst, const std::string& query) {
    return searchMods(ModSource::Modrinth, ContentType::Mod, inst, query, {});
}

void modrinthAdd(const Instance& inst, const std::string& project, std::set<std::string>& visited) {
    installMod(ModSource::Modrinth, ContentType::Mod, inst, project, {}, visited,
               [](const std::string& s) { std::cout << s << "\n"; });
}
