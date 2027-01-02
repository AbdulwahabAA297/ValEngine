// Where people really stand on a map: from every drill there is of it, such as the ones made from matches of professionals.
#pragma once
#include "game/maps/ways.h"
#include <filesystem>
#include <string>
#include <vector>

namespace trainer {

struct KnownPlaces {
    std::vector<Vec3> defenders, attackers;  // feet
    bool real = false;  // false: only spread over the floor, because nobody marked any
    const std::vector<Vec3>& against(bool attack) const { return attack ? defenders : attackers; }
};
KnownPlaces placesFrom(const std::vector<std::filesystem::path>& folders, const std::string& map);
// Points all over the floor, this far from each other at least.
std::vector<Vec3> spreadOver(const Ways& ways, float each, size_t most = 400);

}
