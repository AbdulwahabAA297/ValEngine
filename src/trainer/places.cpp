#include "trainer/places.h"
#include "game/drills/drill_plan.h"
#include "trainer/rest.h"
#include <algorithm>

namespace trainer {

KnownPlaces placesFrom(const std::vector<std::filesystem::path>& folders, const std::string& map) {
    KnownPlaces r;
    const auto add = [](std::vector<Vec3>& to, const Vec3& p) {
        constexpr float kSame = 130;
        if (to.size() < 600 && std::none_of(to.begin(), to.end(), [&](const Vec3& q) { return flatDistance(p, q) < kSame && std::fabs(p.z - q.z) < 150; })) to.push_back(p);
    };
    for (const auto& folder : folders)
        for (const SavedDrill& d : savedDrills(folder, map)) {
            DrillPlan p;
            if (!loadPlan(p, d.file)) continue;
            // who attacks finds defenders, unless the spike is already down: then they come to take it back
            for (const DrillSpot& s : p.spots) add(p.defense ? r.attackers : r.defenders, s.looksFrom());
        }
    r.real = r.defenders.size() >= 20;
    return r;
}

std::vector<Vec3> spreadOver(const Ways& ways, float each, size_t most) {
    std::vector<Vec3> r;
    for (size_t i = 0; i < ways.size() && r.size() < most; i++) {
        const Vec3& p = ways.at(int(i));
        if (std::none_of(r.begin(), r.end(), [&](const Vec3& q) { return flatDistance(p, q) < each && std::fabs(p.z - q.z) < 200; })) r.push_back(p);
    }
    return r;
}

}
