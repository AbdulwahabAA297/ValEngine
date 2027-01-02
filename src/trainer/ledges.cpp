#include "trainer/ledges.h"
#include "trainer/rest.h"
#include <algorithm>
#include <chrono>

namespace trainer {

void LedgeFinder::look(const Vec3& at) {
    constexpr float kLow = 130, kHigh = 520, kReach = 190, kSame = 220;  // cm
    for (int k = 0; k < 8; k++) {
        const float yaw = float(k) * 45 * kDegree;
        const Vec3 d = heading(yaw);
        // something stops the body here, and it has a top
        const RayHit wall = world_.raycast(at + Vec3{0, 0, 110}, at + Vec3{0, 0, 110} + d * kReach, true);
        if (!wall.found) continue;
        const Vec3 over = at + d * (kReach * wall.t + 46) + Vec3{0, 0, kHigh};
        const RayHit top = world_.raycast(over, over - Vec3{0, 0, kHigh - kLow}, true);
        if (!top.found || top.n.z < .8f) continue;
        const Vec3 up = over - Vec3{0, 0, (kHigh - kLow) * top.t};
        if (std::any_of(all_.begin(), all_.end(), [&](const Ledge& l) { return flatDistance(l.top, up) < kSame && std::fabs(l.top.z - up.z) < 60; })) continue;
        const auto feet = rest(world_, at, 45, 60);
        if (!feet || !rest(world_, up, 8, 20)) continue;
        Player p;
        p.pos = *feet;
        p.onGround = true;
        Command c;
        c.forward = 1;
        c.yaw = yaw;
        const MovementSettings mov;
        const DashPlan plan = jett_.updraft(world_, p, c, mov);
        if (plan.land.z < feet->z + kLow - 10 || std::fabs(plan.land.z - up.z) > 60) continue;
        Ledge l{*feet, plan.land, yaw, 0, 0, plan.land.z - feet->z};
        if (std::any_of(all_.begin(), all_.end(), [&](const Ledge& q) { return flatDistance(q.top, l.top) < kSame && std::fabs(q.top.z - l.top.z) < 60; })) continue;
        const Exposure e = exposure(world_, l.top, places_);
        l.sees = int(e.seen.size());
        l.seen = e.angles;
        all_.push_back(l);
    }
}

bool LedgeFinder::step(double milliseconds) {
    const auto start = std::chrono::steady_clock::now();
    while (next_ < ways_->size()) {
        look(ways_->at(int(next_++)));
        if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > milliseconds) return false;
    }
    // many places in sight, and few ways to be seen
    std::sort(all_.begin(), all_.end(), [](const Ledge& a, const Ledge& b) { return float(a.sees) - 4 * float(a.seen) > float(b.sees) - 4 * float(b.seen); });
    return true;
}

}
