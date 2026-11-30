#pragma once
#include <set>
#include <string>
#include <vector>
#include "mods.hpp"

// Старый интерфейс (используется консольной версией) — теперь обёртка над mods.hpp
using ModrinthProject = ModProject;
std::vector<ModrinthProject> modrinthSearch(const Instance& inst, const std::string& query);
void modrinthAdd(const Instance& inst, const std::string& project, std::set<std::string>& visited);
