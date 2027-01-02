// The aim scenarios as numbers: who comes, from where, how he moves, with what one shoots and what counts. Each one has five levels. Made for this program from
// the ideas of the people named in "makers"; nothing of KovaaK's is in here. The ones somebody makes are text files, scenarios/<name>.scenario.
#pragma once
#include "trainer/history.h"
#include "trainer/words.h"
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace trainer {

inline constexpr int kAimLevels = 5;
struct Range {
    float from = 0, to = 0;  // at level 1 and at level 5
    float at(int level) const { return from + (to - from) * float(level - 1) / float(kAimLevels - 1); }
};

struct Scenario {
    enum Floor { Open, Stand, Gaps, Boxes, Yard, OnMap, kFloors };  // the open floor, rows of steps, a wall with gaps, boxes to look over, cover of my own, a real map
    enum Move { Still, Strafes, Drifts, Bounces, Crosses, Comes, Flees, Dashes, kMoves };
    enum Flow { Pool, Return, Around, Transfer, Shooter, Timing, Behind, Opposite, Dodge, StopTap, Hold, Peek, Quick, Duel, Leave, Swap, DashShot, NewAngle, Five, Knives, Switch, kFlows };
    enum Act { Run, TurnBack, StepOut, Walk, Low, Shoulder, Jump, Nobody, kActs };  // how somebody comes past an edge
    enum Counts { TimeOn, Hurt, Kills, KillsByAccuracy };  // what the score is made of
    std::string id, title, makers;
    Floor floor = Open;
    Move move = Still;
    Flow flow = Pool;
    Counts counts = Kills;
    int gun = 13;  // as in BotGun
    float seconds = 45;
    bool heads = false, still = false, mine = false;  // only heads; I do not move; made by me
    bool high = false;  // some of them stand on something
    bool beam = false;  // no bullets: what counts is staying on him
    int burst = 0;  // bullets until the gun rests; 0: as it is
    float rests = 0;  // seconds
    Range alive{1, 1}, near_{0, 0}, far_{20, 20};  // at once; m, from and until
    Range spread{30, 30};  // degrees to each side
    Range pace{1, 1};  // of how he moves: 1 is a person with a rifle
    Range shows{0, 0};  // seconds he can be seen or waits; 0: until he dies
    Range closer{0, 0};  // degrees from the one before; 0: anywhere
    Range waitsLeast{.5f, .5f}, waitsMost{3, 3};  // seconds before somebody comes past the edge
    std::array<float, kActs> acts{3, 0, 2, 1, 0, 0, 0, 0};  // how often each way
    int sides = 1, together = 1;  // the edges he can come from; and how many come
    int until = 0;  // it ends after this many kills; then what counts is how fast
    float par = 20;  // a good result: kills, or hits of 100 damage, or seconds on him
    float life = 150;
};
struct AimSet { std::string id, title; std::vector<std::string> has; };
// What there is now comes from the texts of content.h.
const std::vector<Scenario>& scenarios();
const Scenario* scenarioNamed(std::string_view id);
const std::vector<AimSet>& aimSets();
std::vector<std::string> scenariosOf(std::string_view set);  // empty: there is no such set

// One line of a scenario, such as "near 12 24". False: it is wrong, and why says how; a word of a later version is left alone.
bool scenarioLine(Scenario& s, const std::string& what, Words& w, std::string& why);
void settleScenario(Scenario& s);  // after the last line
std::string scenarioLines(const Scenario& s);
// scenarios/<name>.scenario: one that somebody made.
bool readScenario(Scenario& s, std::string_view text, std::string& error);
std::string scenarioText(const Scenario& s);
const char* moveName(Scenario::Move m);

// What the results say of one: the level it is at now, the best, the average and the last ones. Only whole runs at full speed, and with the same choice of
// whether they shoot back.
struct AimScores {
    int level = 1, runs = 0;
    float best = 0, mean = 0;
    std::vector<float> last;  // up to 20, the oldest first; of this level
    std::vector<int> levels;
};
AimScores aimScores(const History& all, std::string_view source, bool shootsBack, std::optional<int> level = {});
int nextLevel(int level, float good);  // good: of the par, 1 is a good run

// The real strafes: habits/strafes.paths.
struct StrafePath {
    struct At { int ms = 0; float right = 0, forward = 0; bool crouched = false; int shots = 0; };
    int thing = 13;
    float away = 20;  // m
    std::vector<At> all;
};
struct Strafes {
    static constexpr int kFights = 50;  // from here on a rank is used
    std::string date;
    std::array<std::vector<StrafePath>, 9> ranks;  // as in kRanks
    bool enough(int rank) const { return rank >= 0 && size_t(rank) < ranks.size() && ranks[size_t(rank)].size() >= size_t(kFights); }
};
bool readStrafes(Strafes& s, std::string_view text, std::string& error);

}
