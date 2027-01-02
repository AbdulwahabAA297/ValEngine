// Where a Jett dashes and smokes: spots/<map>.spots. Both programs write these files; docs/TRAINER.md says how.
#pragma once
#include "trainer/words.h"
#include <optional>

namespace trainer {

struct Spot {
    std::string id;  // never changes: the results count by it
    std::string title, side = "attack", source = "me", from, to, why;
    Advice advice;
    std::optional<Vec3> stand, dash;  // feet
    float yaw = 0, pitch = 0;  // degrees, of the view when it starts
    std::vector<Vec3> smokes;  // the middle of each one, up to two
    bool updraft = false;
    std::vector<Vec3> clear;  // feet of who could stand there, in the order to look
    bool whole() const { return stand && (dash || !smokes.empty()); }  // otherwise it is an idea, and its place still has to be found
    const char* kind() const { return dash && !smokes.empty() ? "smoke_dash" : dash ? "dash" : "smoke"; }
};

struct Spots {
    static constexpr size_t kMost = 60;
    std::string map;
    std::vector<Spot> all;
    const Spot* find(const std::string& id) const;
    std::string freshId() const;
};
bool readSpots(Spots& spots, std::string_view text, std::string& error);
bool loadSpots(Spots& spots, const std::filesystem::path& file, std::string& error);
std::string spotsText(const Spots& spots);

}
