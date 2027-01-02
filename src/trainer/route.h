// A preaim route: angles in order, where one stands for each of them and where the head would be. The same file may hold the whole way of a real player from
// the barrier to the site. docs/TRAINER.md says how it is written.
#pragma once
#include "game/drills/drill_plan.h"
#include "game/maps/ways.h"
#include "trainer/words.h"
#include <array>
#include <optional>

namespace trainer {

struct Angle {
    std::string id;  // never changes: the results count by it
    std::vector<Vec3> walk;  // before getting there, feet
    Vec3 stand, enemy;  // feet
    bool crouched = false;
    int chance = 50, weapon = -1;
    std::string callout, why;
    int at = -1;  // ms since the barriers dropped; below 0: not said
    std::string spot;  // done right after this angle
};

struct Route {
    static constexpr size_t kMost = 40;
    std::string title, map, side = "attack", source = "editor";
    Advice advice;
    bool attack = false;  // the whole way
    std::string site;
    std::optional<bool> alone;
    struct Ghost { std::string match; int round = 1, player = 1; };
    std::optional<Ghost> ghost;
    std::optional<std::array<int, 3>> used;
    std::vector<Angle> angles;
    struct After { Vec3 feet; float yaw = 0; };  // degrees
    std::optional<After> after;
    std::string freshId() const;  // one nobody uses
};

bool readRoute(Route& route, std::string_view text, std::string& error);
bool loadRoute(Route& route, const std::filesystem::path& file, std::string& error);
std::string routeText(const Route& route);

// The places of a drill as a route: from its start, always the nearest one that is left, and for each of them where one comes to see it on the way there.
Route routeFrom(const DrillPlan& plan, const World& world, const Ways& ways);

// The places of a route on this map: on the floor, or why not. Up to 60 cm off is put right.
bool settleRoute(Route& route, const World& world, std::string& error);

}
