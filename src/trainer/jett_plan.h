// What a dash and a smoke will do, before they are done: the same rules of the player and of Jett, run ahead. Nothing here is guessed.
#pragma once
#include "game/abilities/jett.h"
#include "game/player/movement.h"
#include <optional>
#include <vector>

namespace trainer {

struct DashPlan {
    std::vector<Vec3> path;  // feet, from where one is
    Vec3 land;  // feet, once on the ground again
    float length = 0;  // cm over the ground
    bool wall = false;  // something stops it
    float seconds = 0;
    bool falls = false;  // it ends where nobody can stand
};

struct SmokePlan {
    std::vector<Vec3> path;
    Vec3 center;
    float seconds = 0;  // until it opens
};

class JettPlan {
public:
    static constexpr float kFree = 1040;  // cm of a dash from standing, with nothing in the way
    static constexpr float kSmokeRadius = 335, kSmokeHides = 2.5f;
    JettPlan();
    // moves: the keys being held, and where one looks. updraft: it goes up first, and dashes at the top.
    DashPlan dash(const World& world, const Player& from, const Command& moves, const MovementSettings& mov, bool updraft = false) const;
    DashPlan updraft(const World& world, const Player& from, const Command& moves, const MovementSettings& mov) const;
    SmokePlan smoke(const World& world, const Player& from, const Vec3& look, bool bends) const;
private:
    DashPlan run(const World& world, Player p, Command moves, const MovementSettings& mov, bool up, bool dashes) const;
    Jett primed_;  // with the dash ready
};

// Whether a smoke there hides one place from the other.
bool smokeHides(const Vec3& center, float radius, const Vec3& from, const Vec3& to);

// Who could see somebody: of the places where people stand, the ones with a line to there; and how many different ways that is to look.
struct Exposure {
    std::vector<size_t> seen;
    int angles = 0;
};
Exposure exposure(const World& world, const Vec3& feet, const std::vector<Vec3>& places, const std::vector<World::Veil>& smokes = {});

}
