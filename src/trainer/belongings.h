// What a player has at each moment of a match, as far as it can be known: a replay says neither the bullets left nor the reloads, nor how many abilities
// were bought. They are worked out from the shots and from what was used.
#pragma once
#include "trainer/match_play.h"
#include <functional>

namespace trainer {

struct Magazine { int size = 0; float reload = 2; bool slow = false; };  // slow: one shot at a time, such as a sniper rifle
using Magazines = std::function<Magazine(int thing)>;

struct Ammo {
    int thing = kNothing, bullets = 0, size = 0;
    float reloading = -1;  // seconds since it began, or below 0
};

// Of one player in one round.
class Belongings {
public:
    void work(const Playback& play, int seat, const Magazines& magazines);
    bool isOf(int round, int seat) const { return round_ == round && seat_ == seat; }
    Ammo ammo(double ms) const;
    // The two guns and which of the three things is in the hands: 0 the big one, 1 the pistol, 2 the knife. kNothing: it has none.
    struct Guns { int rifle = kNothing, pistol = kNothing, inHand = 2; };
    Guns guns(double ms) const;
private:
    struct Step { int ms = 0, thing = 0, bullets = 0, size = 0; bool reloads = false; };  // reloads: one begins
    std::vector<Step> steps_;
    std::vector<Held> held_;
    int round_ = -1, seat_ = -1;
};
bool isPistol(int thing);

// The abilities of each player. How many one can have is the most that the same agent used of it in one round of this match, and never less than one.
class Charges {
public:
    explicit Charges(const Match& match);
    struct One { int left = 0, most = 1; bool inUse = false; };  // inUse: used less than a moment ago
    std::array<One, 4> at(const Playback& play, int seat, double ms) const;  // C, Q, E and X
private:
    std::array<std::array<int, 4>, kSeats> most_{};
};

}
