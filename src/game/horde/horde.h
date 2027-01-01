// The horde: enemies that come from every side to the circle in the middle, where the player is, in the ways that are hard to hit.
// They do no harm: one that touches the circle vanishes and comes again from another side. It never ends. Only rules: no video,
// sound or window.
#pragma once
#include "game/bots/bots.h"
#include "game/horde/arena.h"
#include <optional>
#include <random>
#include <vector>

// Mixed gives every way in turn, and some enemies change it on the run. The menu and the settings use this order.
enum class Approach { Mixed, Straight, Strafing, Jumping, Crouching, StopAndGo, Circling };
inline constexpr int kApproaches = 7;

class Horde : public BotPilot {
public:
    explicit Horde(const HordeArena& arena) : arena_(arena), paths_(arena) {}
    void reset(unsigned seed);
    void keepInside(Player& player) const;

    Approach approach = Approach::Mixed;

    int reached() const { return reached_; }  // enemies that got to the circle
    int streak() const { return streak_; }  // kills since the last one that did
    int bestStreak() const { return best_; }

    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t which, const Bot& b) override;
    void died(size_t which) override;
private:
    struct Runner {
        Approach way = Approach::Straight;
        float side = 0;  // -1, 0 or 1: to where it goes while it comes
        float left = 0;  // seconds until the next decision
        float changes = 0;  // seconds until another way, when mixed; never if zero
        float roams = 0;  // seconds it still goes from side to side, far away, before it really comes
        float from = 0;  // side of the arena where it appeared, in radians
        Vec3 target;  // next point of its way
        float looks = 0;  // seconds until it looks for the way again
        bool resting = false;  // stopped or crouched, by the way it comes
        bool crouched = false, known = false;
    };
    float between(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }
    float anySide() { return rng_() & 1 ? 1.f : -1.f; }
    Approach next();
    void start(Runner& r, Approach way);
    void decide(Runner& r, bool roaming);
    Runner& runner(size_t which);

    HordeArena arena_;
    ArenaPaths paths_;
    std::vector<Runner> runners_;
    std::vector<Approach> bag_;  // ways still to come before all of them repeat
    std::mt19937 rng_{1};
    float sinceLast_ = 9;
    int reached_ = 0, streak_ = 0, best_ = 0;
};
