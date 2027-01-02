// Practising a place to hold: they come from where they really came, one of them at least. It is won with a kill, or a bullet that hit, and leaving alive.
#pragma once
#include "trainer/crowd_drill.h"
#include "trainer/holds.h"
#include "trainer/plan_drill.h"

namespace trainer {

class HoldDrill : public CrowdDrill {
public:
    enum Way { Job, Angles, Sound };  // Sound: I do not know from where he comes, and hear him (trainer/senses.h)
    // attackers: where people stand who come for it. known: the levels of each place, by its id
    HoldDrill(std::vector<Hold> holds, std::string file, const World& world, std::shared_ptr<const Ways> ways, std::vector<Vec3> attackers, PlanDrill::Team team, std::map<std::string, Known> known, std::optional<Grade> fixed = {}, Way way = Job);
    const Hold& hold() const { return holds_[at_]; }
    std::string id() const { return hold().id; }
    // Holding an angle: the same places, with long waits, and what counts is the first bullet when he comes out. It says where the crosshair was waiting.
    static constexpr float kLeast = 2, kMost = 15;  // seconds
    struct Shown { float side = 0, height = 0, cm = 0, reaction = 0; bool moving = false, flicked = false; };  // degrees; ms, 0: no bullet
    const std::optional<Shown>& cameOut() const { return first_; }
    void fired(bool first, bool moving) override;
    bool usesHabits() const override { return team_.habits && team_.habits->enough(team_.rank); }
    bool attacks() const override { return hold().side == "attack"; }
    std::vector<Hint> marks() const override;
    std::string step() const override;
    std::string job() const override { return "hold " + hold().id; }
    std::optional<bool> jobDone() const override { return ended() ? std::optional(left_ && shot_) : std::nullopt; }
    std::string summary() const override;
    std::vector<Vec3> places() const override { return hold().watch; }
    void hitSomebody(int who, int region, bool killed) override;
    bool replay() override { return last_ = lastBefore_, CrowdDrill::replay(); }
    bool leaves() const { return shot_; }  // it is time to go
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void fill(Crowd& crowd) override;
    void began() override;
    void watch(float dt) override;
private:
protected:
    std::optional<Shown> first_;  // when the first one of this round came into view
    float shownAt_ = -1, yawThen_ = 0;
    const Way way_;
private:
    std::optional<std::vector<Vec3>> wayIn(const Vec3& through);  // hidden at first, and past that place
    std::vector<Hold> holds_;
    std::vector<Vec3> attackers_;
    PlanDrill::Team team_;
    std::map<std::string, Known> known_;
    std::optional<Grade> fixed_;
    size_t at_ = 0, last_ = 99, lastBefore_ = 99;
    std::map<size_t, HoldFacts> facts_;
    bool shot_ = false, left_ = false, nobody_ = false, dashed_ = false;
    float since_ = 0, hidden_ = 0, longest_ = 0;  // seconds since the shot, out of sight, and in the same place after it
    const bool angles_;  // what counts is the angle
    int twice_ = 0;
    bool two_ = false;
};

}
