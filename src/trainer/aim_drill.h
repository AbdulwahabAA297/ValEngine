// One run of an aim scenario (aim.h): who comes and how he moves, what counts, and what it says afterwards. Real bodies and heads, the real movement, and my
// own gun. Nobody shoots unless that was asked for, except where being slow has to cost something.
#pragma once
#include "trainer/aim.h"
#include "trainer/exercise.h"
#include "trainer/habits.h"
#include "trainer/modes.h"

namespace trainer {

class AimDrill : public Exercise {
public:
    struct Choices {
        int level = 1;
        bool shootsBack = false;
        bool guard = false;  // two quick misses, and the screen goes black for a moment
        int rank = 7;  // whose strafes they use, as in kRanks
        std::shared_ptr<const Strafes> strafes;
        std::shared_ptr<const MapData> map;  // for the one on real maps
        std::string file;  // of one that I made
    };
    AimDrill(Scenario s, Choices c, const World& world, std::shared_ptr<const Ways> ways);

    const Scenario scenario;
    const Choices choices;

    // What the program needs to know.
    bool helps() const override { return choices.level <= 2; }
    std::optional<int> gun() const override { return gun_; }
    bool knives() const override { return scenario.flow == Scenario::Knives; }
    bool tellsFights() const override { return false; }
    bool tellsRound() const override { return false; }
    bool endlessMagazine() const override;
    bool mayFire() const override { return !scenario.beam && !resting() && (scenario.flow != Scenario::Five || bulletsLeft_ > 0); }
    bool wantsDash() const override { return scenario.flow == Scenario::DashShot; }
    float black() const override { return played_ < blackUntil_ ? 1.f : 0.f; }
    std::optional<float> rhythm() const override;  // until the gun has settled: from 1 to 0
    std::optional<std::pair<int, int>> score() const override { return std::pair{int(std::lround(points())), deaths_}; }
    std::vector<std::pair<const char*, std::string>> columns() const override;
    std::optional<float> clock() const override { return std::max(0.f, scenario.seconds - played_); }
    int remaining() const override { return -1; }
    bool attacks() const override { return true; }
    void adjust(BotRules& r) const override;
    std::vector<Hint> marks() const override;
    std::vector<Prop> props() const override;
    std::string step() const override { return played_ < sayUntil_ ? say_ : step_; }
    std::string summary() const override;
    std::vector<std::string> lines(const std::string& time, const Context& c) override;
    bool over() const override { return ended() && again_; }
    void again() { again_ = true; }

    void fired(bool first, bool moving) override;
    void damaged(int who, int region, float damage) override;
    void hitSomebody(int who, int region, bool killed) override;
    void died(size_t which) override;
    void playerDied() override {}  // only its own numbers can kill me here
    bool leads(size_t) const override { return true; }
    Led lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    bool arrived(size_t which, const Bot&) override { return which < targets_.size() && !targets_[which].here; }

    // ---- what came out of it
    struct Result {
        int bullets = 0, moving = 0, firsts = 0, firstsMoving = 0, early = 0, head = 0, body = 0, leg = 0, kills = 0, deaths = 0, guards = 0;
        int tooEarly = 0, tooLate = 0, scoping = 0, baits = 0, missed = 0;  // of holding; missed: he came and was not shot
        float onMs = 0, hurt = 0, extra = 0;  // extra: points that are not kills
        std::vector<float> reactions, edges, heights, waited;  // ms, cm from the edge, cm from the height of his head, and seconds waited before each
        std::vector<float> firstHeights, firstSides;  // degrees from his head to the crosshair at each first bullet; below 0: too low
        int flicks = 0;  // the crosshair was moved to him instead of waiting for him
    } result;
    float points() const;
    float good() const { return scenario.par > 0 ? points() / (scenario.par * 100) : .7f; }
    std::string advice() const;  // the one thing that cost the most, and what to do about it
    std::optional<float> reaction() const;  // the middle one, in seconds
    std::optional<float> edge() const;
    const std::string& strafesUsed() const { return used_; }

    // For the tests.
    struct Target {
        bool here = false, alive = false, fresh = true;  // fresh: the bot does not have it yet
        Player body;
        Vec3 home, way, to;
        float yaw = 0, pitch = 0, life = 150, side = 1, wait = 0, run = 0, since = 0, on = 0, seesMe = 0;
        Scenario::Move move = Scenario::Still;
        int gun = 13, role = 0, stage = 0;
        bool crouched = false, aims = false, knife = false, shown = false, hit = false, shot = false;
        float shownAt = -1, shoots = 0;  // shoots: a bullet in this step, with that damage to me; below 0: one that misses
        const StrafePath* path = nullptr;
        size_t at = 0;
        float pathMs = 0, mirror = 1;
        Vec3 pathFrom, pathRight;
        bool drops = false;  // it dies without a bullet: the beam did it
        float height() const { return body.height; }
        Vec3 head() const { return body.pos + Vec3{0, 0, kHeadCrouched + (body.height - kCrouchedHeight)}; }
    };
    const std::vector<Target>& targets() const { return targets_; }
    using Act = Scenario::Act;
    Act act() const { return act_; }
    Vec3 eye() const { return me_.feet + Vec3{0, 0, me_.eye}; }
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void watch(float dt) override;
    float shown() const override { return 1e9f; }
private:
    static constexpr size_t kSlots = 16;
    using S = Scenario;
    float at(const Range& r) const { return r.at(choices.level); }
    bool resting() const { return scenario.burst && burst_ >= scenario.burst && played_ - lastShot_ < scenario.rests; }
    int living() const;
    Target* put(const Vec3& feet, S::Move move);
    std::optional<Vec3> somewhere(const Vec3* near_);  // where the next one appears
    void moves(Target& t, float dt);
    void strafes(Target& t, float dt);
    void leaves(Target& t) { t.here = false; t.alive = false; }
    void kill(Target& t, float worth = 1);
    void shootMe(Target& t, float damage);  // below 0: it misses
    void hurtMe(float damage, const char* why);
    bool seesMe(const Target& t) const;
    bool seen(const Target& t) const;  // some of him
    bool covered() const;  // nobody in the places of the yard could see me
    int on(const Target& t) const;  // the crosshair: 0 nothing, or 1 + region
    Vec3 look() const { return heading(me_.yaw, me_.pitch); }
    void says(std::string what, float seconds = 1.8f) { say_ = std::move(what), sayUntil_ = played_ + seconds; }
    // the kinds of run
    void pool(float dt);
    void holdEvent(float dt);
    void startAct();
    void yard(float dt);
    void dashShot(float dt);
    void mapPeeks(float dt);
    void beams(float dt);
    int yardPick(bool high, int notThis);
    Vec3 yardSide(int place) const;

    std::vector<Target> targets_;
    int gun_ = 13;
    Person person_;
    std::string used_ = "own";
    Vec3 start_;
    float startYaw_ = 0;
    bool again_ = false;
    float myLife_ = 150;
    int deaths_ = 0, burst_ = 0, bulletsLeft_ = 5;
    float lastShot_ = -9, lastKill_ = -9, lastMiss_ = -9, blackUntil_ = -9, nextAt_ = 0, sayUntil_ = -9, killedFrom_ = 0;
    std::string say_, step_;
    bool pending_ = false, hitNow_ = false, firstNow_ = false;
    std::optional<Vec3> last_;  // head of the last one
    Vec3 killFeet_;
    // holding
    Act act_ = S::Nobody;
    int gap_ = 0;
    float dir_ = 1, waitFor_ = 0, edgeY_ = 0, slope_ = 0, turnsAt_ = 0, aimAt_ = 0;
    bool waiting_ = true, counted_ = false;
    float yawBefore_ = 0;
    std::vector<float> yaws_;  // of the last tenths
    // the yard
    int place_ = -1, wall_ = -1, left_ = 0;
    float coveredFor_ = 0, shotAt_ = -9;
    bool out_ = false, dashed_ = false;
    int shooter_ = -1;
    // on a map
    struct Peek { Vec3 hide, out; };
    std::vector<Peek> peeks_;
};

// Until a gun has settled after one bullet, when one taps: seconds.
float settles(int gun);

}
