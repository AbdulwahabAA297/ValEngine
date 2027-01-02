// Preaiming every part of a map: for each way in there are three routes made from where people really stand, the usual places first. Each one has a score out of
// 100, from where the crosshair was when each angle opened, and the next one opens with a good score.
#pragma once
#include "trainer/history.h"
#include "trainer/rest.h"
#include "trainer/route.h"
#include <map>

namespace trainer {

struct Entry {
    static constexpr int kStages = 3;  // the usual places, more of them, and the corners nobody expects
    static constexpr const char* kNames[kStages]{"Usual places", "All of them", "Rare corners"};
    std::string title;  // "C Main"
    std::array<std::vector<std::filesystem::path>, kStages> files;  // the drills each one is made of
    std::string id() const;  // "c-main"
    std::string source(int stage) const;  // as in the results: the name of its first file
};
// What there is for a map in these folders, by name.
std::vector<Entry> entriesOf(const std::vector<std::filesystem::path>& folders, const std::string& map);
// The places people use the most, in the order in which one comes to see them. Its ids stay the same.
std::optional<Route> preaimRoute(const Entry& e, int stage, const World& world, const Ways& ways);

// How good one angle was, from 0 to 100: on the head before it opened is 100.
float angleScore(bool opened, std::string_view aimed, float heightDeg, float sideDeg);

// From level 0 to level 10. Two good rounds in a row go up one, and a level is never lost. Each one asks for a better score, and they get harder: the usual
// places with their marks, then more of them, then the corners nobody expects, and every time at first with the marks and then without.
struct PreaimLevel {
    static constexpr int kTop = 10;
    int level = 0, times = 0, inARow = 0;  // times: rounds; inARow: good ones, towards the next level
    float last = 0, best = 0;  // scores
    float heightDeg = 0;  // middle of the last angles: below 0, too low
    static float needs(int level) { return 50 + 4 * float(level); }
};
int stageAt(const Entry& e, int level);
Grade gradeAt(int level);
// One round of it, as the results have it.
struct PreaimRound { std::string source; float score = 0; int angles = 0; std::vector<float> heights; };
std::vector<PreaimRound> preaimRounds(const History& all);  // the oldest first
PreaimLevel preaimLevel(const Entry& e, const std::vector<PreaimRound>& rounds);
float mapLevel(const std::vector<PreaimLevel>& entries);  // the middle of all of its ways in: 0 to 10

}
