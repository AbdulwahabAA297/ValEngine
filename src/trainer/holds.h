// Where to stand on defense, and after a plant: holds/<map>.holds, which both programs write, and the places of professional matches in the pack of drills.
// How many places can see each one, and how one gets out of it, is worked out on the real map.
#pragma once
#include "trainer/areas.h"
#include "trainer/jett_plan.h"
#include "trainer/places.h"
#include "trainer/words.h"
#include "game/drills/drill_plan.h"
#include <array>
#include <map>
#include <optional>

namespace trainer {

struct Hold {
    std::string id;  // never changes
    std::string title, side = "defense", site, source = "me", why;
    Advice advice;
    Vec3 stand;  // feet
    float yaw = 0, pitch = 0;  // degrees
    bool crouched = false, sniper = false, dash = false;
    std::vector<Vec3> watch;  // feet of where they come into view, the most common first
    std::optional<Vec3> leave;
    std::array<int, 3> used{}, ended{};  // times, players, by a Jett; first kill, died first, neither
    std::optional<std::array<int, 3>> mine;  // times, first kill, died first
    bool mineOnly() const { return used[0] == 0 && mine && source != "pro"; }  // I stand here, and good players do not
};

struct Holds {
    static constexpr size_t kMost = 60;
    std::string map;
    std::vector<Hold> all;
    const Hold* find(const std::string& id) const;
    std::string freshId() const;
};
bool readHolds(Holds& holds, std::string_view text, std::string& error);
bool loadHolds(Holds& holds, const std::filesystem::path& file, std::string& error);
std::string holdsText(const Holds& holds);

// What the map says of a place.
struct HoldFacts {
    std::vector<size_t> seenFrom;  // of the places of who attacks
    int angles = 0;  // different ways to look
    bool quickOut = false;  // out of every sight within a second of walking
    bool dashOut = false;  // or with one dash
    std::optional<Vec3> out;  // to where
    float note = 0;  // how good it is, for the order of a list
};
HoldFacts factsOf(const Hold& hold, const World& world, const Ways* ways, const std::vector<Vec3>& attackers);

// The places of the drills of a map as places to hold: at most this many for each site, far from each other and the best first. They come from matches of
// professionals, and nobody says who won there.
Holds holdsFrom(const std::vector<DrillPlan>& plans, const World& world, const Ways* ways, const Areas& areas, const KnownPlaces& places, size_t each = 6);

}
