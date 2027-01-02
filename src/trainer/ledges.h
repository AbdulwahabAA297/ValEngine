// Everything one can get on top of with Updraft, found by going up with the real rules from everywhere next to it.
#pragma once
#include "game/maps/ways.h"
#include "trainer/jett_plan.h"
#include <memory>

namespace trainer {

struct Ledge {
    Vec3 from, top;  // feet
    float yaw = 0;  // radians, to go there
    int sees = 0, seen = 0;  // places one sees from up there, and how many different ways one is seen from
    float high = 0;  // cm over where it started
};

class LedgeFinder {
public:
    LedgeFinder(const World& world, std::shared_ptr<const Ways> ways, std::vector<Vec3> places) : world_(world), ways_(std::move(ways)), places_(std::move(places)) {}
    bool step(double milliseconds);  // true: it ended
    float part() const { return ways_->size() ? float(next_) / float(ways_->size()) : 1.f; }
    const std::vector<Ledge>& found() const { return all_; }  // the best ones first, once it ended
private:
    void look(const Vec3& feet);
    const World& world_;
    std::shared_ptr<const Ways> ways_;
    std::vector<Vec3> places_;
    JettPlan jett_;
    std::vector<Ledge> all_;
    size_t next_ = 0;
};

}
