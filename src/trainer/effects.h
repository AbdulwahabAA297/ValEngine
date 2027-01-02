// What the abilities of the enemies do to me: a flash blinds who looks at it, a fire hurts, a slow slows, and a recon tells them where I am. The things
// themselves are the ones of utility.h, whether they come from a real match, from a drill or from a training.
#pragma once
#include "engine/physics/collision.h"
#include "game/drills/drill_plan.h"
#include "trainer/match_file.h"
#include <functional>
#include <map>
#include <random>
#include <set>
#include <span>

namespace trainer {

class Effects {
public:
    struct Me { Vec3 feet; float eye = 175, yaw = 0, pitch = 0; bool alive = true; };
    struct Step {
        float damage = 0;  // of this step
        float slow = 1;  // times the speed
        bool popped = false, blinded = false, revealed = false;  // a flash went off; it caught me; they were told where I am
        Vec3 from;  // where what hurts or tells is
    };
    // ms: the time of the things. hostile: whether it is from one of them.
    Step step(std::span<const Object> all, const std::function<bool(const Object&)>& hostile, double ms, const World& world, const Me& me, float dt);
    void clear();
    float white() const;  // how much of the screen, from 0 to 1
    float blindFor() const { return blind_; }  // seconds
    int flashes() const { return flashes_; }  // of this round, in sight of me
    int caught() const { return caught_; }

    static constexpr float kFull = 1.75f;  // seconds, looking right at it
    static constexpr float kBurns = 60;  // per second
    static constexpr float kSlows = .5f;
    // How much of the blinding one gets, from 0 to 1, by where one looks. off: degrees from the flash.
    static float caughtBy(float off);
private:
    float blind_ = 0;
    double before_ = -1e18;
    std::set<int> popped_;
    std::map<int, double> told_;
    int flashes_ = 0, caught_ = 0;
};

// What the enemies of a drill use in this round, with its times drawn. who: the place of the bot in the plan, or -1.
std::vector<Object> thingsOf(const DrillPlan& plan, std::mt19937& rng);
// One of them, thrown from there so that it works at that moment.
Object thing(DrillUse::Kind kind, const Vec3& at, const Vec3& from, double ms, float lasts, int id, int who);

}
