// How real people fight, one person at a time: how long until the first bullet, where it goes, how many follow, how they strafe and what they do after losing
// sight of somebody. It comes from habits/enemies.habits; without enough of a rank there, a person is made up from the numbers of that rank in here.
#pragma once
#include "game/modes/ranks.h"
#include "trainer/match_file.h"
#include <map>
#include <random>

namespace trainer {

struct Person {
    struct Fight { float away = 15, reaction = .3f, side = 0, height = 0; bool hits = false, moving = false, crouched = false, aimedThere = false; };  // m, seconds, degrees
    struct Burst { int thing = 13; float away = 15; int bullets = 4; float pause = .3f; };  // pause below 0: there was no other
    struct Strafe { float cm = 90, rest = .2f; };
    enum After { Holds, Repeeks, Elsewhere, Leaves, Pushes };
    struct Next { After what = Holds; float wait = .8f; bool same = false, hurt = false; };
    struct Trade { float wait = 1.5f, away = 8; bool done = false; };
    struct Utility { Object::Kind kind = Object::Flash; float wait = .6f; };
    struct Long { float away = 30, reaction = .35f; bool hits = true; After then = Holds; float wait = 1.5f; };  // with an Operator
    int fights = 0;
    std::vector<Fight> shots;
    std::vector<Burst> bursts;
    std::vector<Strafe> strafes;
    std::vector<float> holds;
    std::vector<Next> nexts;
    std::vector<std::pair<int, float>> swings;  // how many together, and seconds from the first to the last
    std::vector<Trade> trades;
    std::vector<Utility> utility;
    std::vector<Long> longs;
    // Of the gun, which no replay says: how much of the recoil is held, how fast the aim closes in on a head, and what is left at the end.
    float control = .61f, settle = .3f, rest = .5f;

    const Fight& fightAt(float metres, bool aimedThere, std::mt19937& rng) const;  // one of the closest to that distance
    const Burst& burstAt(int thing, float metres, std::mt19937& rng) const;
};

struct Habits {
    static constexpr int kFights = 300, kPersons = 30, kOwnFights = 5;  // from here on a rank is used, and a person
    struct Rank { int fights = 0; std::vector<Person> persons; };
    std::string date;
    std::array<Rank, kRanks.size()> ranks;  // as in kRanks
    bool enough(int rank) const;
};
bool readHabits(Habits& habits, std::string_view text, std::string& error);

// One person of a rank. real: from the file; empty habits, or not enough of them, give one that is made up.
Person personOf(const Habits* habits, int rank, std::mt19937& rng, bool* real = nullptr);

}
