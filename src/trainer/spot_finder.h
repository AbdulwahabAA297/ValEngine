// From an idea to a place: tries Jett's real dash and smoke from everywhere in the first area until it knows where one should stand. A little in each frame.
#pragma once
#include "game/maps/ways.h"
#include "trainer/areas.h"
#include "trainer/ideas.h"
#include "trainer/jett_plan.h"
#include "trainer/spots.h"
#include <memory>

namespace trainer {

class SpotFinder {
public:
    // places: where the others stand
    SpotFinder(const Idea& idea, const World& world, std::shared_ptr<const Ways> ways, const Areas& areas, std::vector<Vec3> places);
    bool step(double milliseconds);  // true: it ended
    float part() const;
    const std::string& error() const { return error_; }
    const Spot& found() const { return best_; }
private:
    struct Try { Vec3 from; float yaw; DashPlan plan; float cost; Exposure open; };
    void tryDash(const Vec3& from, float yaw);
    void trySmokes(const Try& t);
    std::vector<Vec3> pointsIn(const std::string& names, size_t most) const;
    bool isIn(const std::vector<const Area*>& areas, const Vec3& p) const;
    std::vector<const Area*> areasOf(const std::string& names) const;
    const Idea& idea_;
    const World& world_;
    std::shared_ptr<const Ways> ways_;
    const Areas& areas_;
    std::vector<Vec3> places_;
    JettPlan jett_;
    std::vector<std::pair<Vec3, float>> todo_;
    std::vector<Try> good_;
    std::vector<const Area*> to_, hides_;
    std::vector<Vec3> targets_;
    size_t at_ = 0, smoke_ = 0;
    Spot best_;
    float bestCost_ = 1e9f;
    std::string error_;
};

// What one has to clear where one lands: the nearest places that can see it, one for each side, in the order to look.
std::vector<Vec3> toClear(const World& world, const Vec3& land, const std::vector<Vec3>& places, size_t most = 3);

}
