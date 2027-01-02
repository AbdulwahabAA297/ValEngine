// What real teams did in the rounds of the matches of one map: where each one went and when, what they carried and what they did when it went wrong. The full
// match plays them again, one team at a time.
#pragma once
#include "trainer/match_play.h"
#include <memory>
#include <random>

namespace trainer {

inline constexpr int kLightShield = 400, kHeavyShield = 1000, kHalf = 12;  // credits, and rounds until the sides change
int priceOf(int thing);  // 0: nothing, or not a gun

struct RealTeam {
    std::shared_ptr<const Match> match;
    int round = 0, team = 1;  // round: its place in the list
    bool attacks = true, pistol = false, met = false;  // met: they played against me
    int worth = 0;  // credits of what each one carries
    const Round& of() const { return match->rounds[size_t(round)]; }
};

struct RealPlace { Vec3 at; float yaw = 0; std::string site; };  // feet and radians

class RealRounds {
public:
    enum Who { Anybody, Met, Strangers, kWho };  // who one plays against: any team, the ones I met, the ones of matches I was not in
    explicit RealRounds(Who who = Anybody) : who_(who) {}
    void add(const std::shared_ptr<const Match>& match);
    const std::vector<RealTeam>& all() const { return all_; }
    size_t matches() const { return matches_; }
    int count(bool attacks) const;

    // A round of that side with about that money, and not one of the last ones. avoid: with these, the one that stays away from them the most.
    const RealTeam* draw(bool attacks, bool pistol, int worth, std::mt19937& rng, const std::vector<Vec3>& avoid = {});

    // What the attackers did after losing the first one of them.
    enum Choice { GoOn, Wait, Change, Save, kChoices };
    std::array<float, kChoices> choices() const;  // parts of 1
    float comes() const;  // the part of the defenders of the other site who come when one is attacked
    const std::vector<RealPlace>& plants() const { return plants_; }
    const RealPlace* plantNear(const Vec3& at) const;  // the nearest one
    std::vector<RealPlace> afterPlant(const Vec3& spike) const;  // where the ones who planted there stood some seconds later
    std::vector<RealPlace> defends(const Vec3& plant) const;  // where the ones of that site stand early in a round
private:
    Who who_;
    size_t matches_ = 0;
    std::vector<RealTeam> all_;
    std::vector<RealPlace> plants_, after_, holds_;
    std::array<int, kChoices> chose_{};
    std::array<int, 2> came_{};  // who came, of how many
    std::vector<size_t> last_;
};

// When the two teams of a round meet: a moment before the first death or the plant. A wound alone is often a bullet through a wall. Milliseconds.
int firstContact(const Round& r);

}
