#include "trainer/walls.h"
#include <algorithm>
#include <chrono>

namespace trainer {

bool WallFinder::step(double milliseconds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double, std::milli>(milliseconds);
    constexpr float kLeast = 350, kMost = 3000, kWorth = .4f;  // cm, cm, and part of the damage
    while (next_ < mine_.size() && std::chrono::steady_clock::now() < until) {
        const Vec3 stand = mine_[next_++], eyes = stand + Vec3{0, 0, 175};
        std::optional<WallSpot> best;
        for (const Vec3& e : theirs_) {
            const Vec3 chest = e + Vec3{0, 0, 122}, d = chest - eyes;
            const float away = std::sqrt(dot(d, d));
            if (away < kLeast || away > kMost || inSight(*world_, eyes, e)) continue;
            const Vec3 way = d * (1 / away);
            const RayHit wall = world_->raycast(eyes, chest);
            if (!wall.found || wall.t * away < 120) continue;
            const BulletPath path = crosses_(*world_, eyes, way, away + 1);
            const float left = path.until < away - 1 ? 0 : path.left(away);
            if (left < kWorth || (best && left <= best->left)) continue;
            best = WallSpot{stand, e, eyes + way * (wall.t * away), left, away, {}};
        }
        if (best) all_.push_back(*best);
    }
    if (next_ < mine_.size()) return false;
    std::stable_sort(all_.begin(), all_.end(), [](const WallSpot& a, const WallSpot& b) { return a.left > b.left; });
    // the same wall from a step beside is the same one
    std::vector<WallSpot> r;
    for (const WallSpot& s : all_)
        if (r.size() < 40 && std::none_of(r.begin(), r.end(), [&](const WallSpot& q) { return flatDistance(q.aim, s.aim) < 260 && flatDistance(q.stand, s.stand) < 500; })) r.push_back(s);
    all_ = std::move(r);
    return true;
}

WallDrill::WallDrill(WallSpot spot, std::string source, const World& world, std::shared_ptr<const Ways> ways, PlanDrill::Team team)
    : CrowdDrill("training", std::move(source), cardFor("walls", spot.title.empty() ? "Through the wall" : spot.title), world, std::move(ways)), spot_(std::move(spot)), team_(std::move(team)) {}

DrillPlan WallDrill::draw(std::mt19937&) {
    DrillPlan p;
    p.title = spot_.title;
    p.start = spot_.stand;
    p.yaw = yawTo(spot_.stand, spot_.aim);
    return p;
}

void WallDrill::fill(Crowd& crowd) {
    there_ = 0;
    Crowd::Member m;
    m.person = personOf(team_.habits.get(), team_.rank, rng_);
    m.agent = 0;
    m.life = team_.armor ? 150.f : 100.f;
    // he runs there from a place near it, so that one hears him
    Vec3 from = spot_.enemy;
    if (ways_ && !ways_->empty())
        for (int at = ways_->nearest(spot_.enemy), n = 0; at >= 0 && n < 60; n++) {
            const auto& around = ways_->around(at);
            if (around.empty()) break;
            at = around[rng_() % around.size()];
            const Vec3 p = ways_->at(at);
            if (flatDistance(p, spot_.enemy) > flatDistance(from, spot_.enemy) && !inSight(world(), spot_.stand + Vec3{0, 0, 175}, p)) from = p;
            if (flatDistance(from, spot_.enemy) > 650) break;
        }
    m.feet = from;
    m.goal.kind = Goal::Go;
    m.goal.at = spot_.enemy;
    m.goal.yaw = yawTo(spot_.enemy, spot_.stand) + 1.2f;
    m.goal.starts = between(1, 5);
    m.yaw = flatDistance(from, spot_.enemy) > 50 ? yawTo(from, spot_.enemy) : m.goal.yaw;
    crowd.add(std::move(m));
}

void WallDrill::watch(float dt) {
    if (crowd_->living(1) == 0) return finish(true, "THROUGH THE WALL", "cleared");
    if (flatDistance(crowd_->scene().actors[1].feet, spot_.enemy) < 90) there_ += dt;
    if (there_ > 5) finish(false, "HE WAS THERE", "time");
    if (played_ > 25) finish(false, "TIME OUT", "time");
}

std::vector<Hint> WallDrill::marks() const {
    if (!helps() || ended()) return {};
    const int percent = int(std::lround(spot_.left * 100));
    return {{Hint::Head, spot_.aim, {}, std::to_string(percent) + "% of the damage gets through", 14}, {Hint::Floor, spot_.stand, {}, {}, 45}};
}

std::string WallDrill::summary() const {
    return ended() && ended()->won ? "He never saw you." : "He stood behind it for " + std::to_string(int(there_)) + " seconds.";
}

}
