// Where it is worth shooting through a wall: from a place one stands in to a place where people really stand, when enough of the damage gets to the other side.
#pragma once
#include "game/weapons/penetration.h"
#include "trainer/crowd_drill.h"
#include "trainer/plan_drill.h"
#include <functional>

namespace trainer {

struct WallSpot {
    Vec3 stand, enemy;  // feet
    Vec3 aim;  // on the wall
    float left = 0;  // part of the damage that gets through, at the chest
    float away = 0;  // cm
    std::string title;
};

class WallFinder {
public:
    using Crosses = std::function<BulletPath(const World&, const Vec3& from, const Vec3& dir, float range)>;
    WallFinder(const World& world, std::vector<Vec3> mine, std::vector<Vec3> theirs, Crosses crosses) : world_(&world), mine_(std::move(mine)), theirs_(std::move(theirs)), crosses_(std::move(crosses)) {}
    bool step(double milliseconds);  // true: it ended
    float part() const { return mine_.empty() ? 1.f : float(next_) / float(mine_.size()); }
    const std::vector<WallSpot>& found() const { return all_; }  // the best ones first, once it ended
private:
    const World* world_;
    std::vector<Vec3> mine_, theirs_;
    Crosses crosses_;
    std::vector<WallSpot> all_;
    size_t next_ = 0;
};

// Somebody behind that wall: one hears him come, and shoots him through it.
class WallDrill : public CrowdDrill {
public:
    WallDrill(WallSpot spot, std::string source, const World& world, std::shared_ptr<const Ways> ways, PlanDrill::Team team);
    std::vector<Hint> marks() const override;
    std::string step() const override { return helps() && !ended() ? "Listen. When he is behind it, shoot at the mark." : ""; }
    std::string summary() const override;
    std::vector<Vec3> places() const override { return {spot_.enemy}; }
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void fill(Crowd& crowd) override;
    void watch(float dt) override;
private:
    WallSpot spot_;
    PlanDrill::Team team_;
    float there_ = 0;  // seconds he has been behind it
};

}
