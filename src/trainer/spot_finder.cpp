#include "trainer/spot_finder.h"
#include "trainer/rest.h"
#include <algorithm>
#include <chrono>

namespace trainer {

std::vector<const Area*> SpotFinder::areasOf(const std::string& names) const {
    std::vector<const Area*> r;
    for (size_t at = 0; at <= names.size();) {
        const size_t end = std::min(names.find('|', at), names.size());
        for (const Area* a : areas_.called(names.substr(at, end - at))) r.push_back(a);
        at = end + 1;
    }
    return r;
}

bool SpotFinder::isIn(const std::vector<const Area*>& areas, const Vec3& p) const {
    return std::any_of(areas.begin(), areas.end(), [&](const Area* a) { return a->holds(p + Vec3{0, 0, 90}); });
}

std::vector<Vec3> SpotFinder::pointsIn(const std::string& names, size_t most) const {
    const auto in = areasOf(names);
    std::vector<Vec3> r;
    for (size_t i = 0; i < ways_->size(); i++)
        if (isIn(in, ways_->at(int(i)))) r.push_back(ways_->at(int(i)));
    if (r.size() <= most) return r;
    std::vector<Vec3> some;
    for (size_t k = 0; k < most; k++) some.push_back(r[k * r.size() / most]);
    return some;
}

SpotFinder::SpotFinder(const Idea& idea, const World& world, std::shared_ptr<const Ways> ways, const Areas& areas, std::vector<Vec3> places)
    : idea_(idea), world_(world), ways_(std::move(ways)), areas_(areas), places_(std::move(places)) {
    constexpr float kReach = 1500;
    to_ = areasOf(idea.to);
    hides_ = areasOf(idea.hides);
    const std::vector<Vec3> from = pointsIn(idea.from, 4000);
    targets_ = pointsIn(idea.to, 60);
    if (from.empty() || targets_.empty()) {
        error_ = std::string("This map does not call a place ") + (from.empty() ? idea.from : idea.to) + ". Stand there yourself, do it, and press F10 to keep it.";
        for (char& c : error_)
            if (c == '|') c = '/';
        return;
    }
    best_.title = idea.title;
    best_.why = idea.why;
    best_.side = idea.side;
    best_.source = std::string("guide ") + idea.source;
    best_.updraft = idea.updraft;
    const auto name = [](const char* names) { const std::string s = names; return s.substr(0, s.find('|')); };
    best_.from = name(idea.from);
    best_.to = name(idea.to);
    // from the places that are close enough, every way that goes there; or, to get out, every way
    std::vector<std::pair<float, Vec3>> order;
    for (const Vec3& p : from) {
        float away = 1e9f;
        for (const Vec3& t : targets_) away = std::min(away, flatDistance(p, t));
        if (idea.out || away < kReach) order.emplace_back(away, p);
    }
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    constexpr size_t kMost = 90;
    for (size_t k = 0; k < std::min(kMost, order.size()); k++) {
        const Vec3& p = order[order.size() <= kMost ? k : k * order.size() / kMost].second;
        for (int w = 0; w < 16; w++) {
            const float yaw = float(w) * 22.5f * kDegree;
            bool goes = idea.out;
            for (const Vec3& t : targets_) goes |= std::fabs(std::remainder(yawTo(p, t) - yaw, 2 * 3.14159265f)) < 30 * kDegree;
            if (goes) todo_.emplace_back(p, yaw);
        }
    }
    if (todo_.empty()) error_ = "From there the dash does not get to " + best_.to + ".";
}

float SpotFinder::part() const { return todo_.empty() ? 1.f : (float(at_) * .6f / float(todo_.size()) + (good_.empty() ? 0.f : float(smoke_) * .4f / float(good_.size()))); }

void SpotFinder::tryDash(const Vec3& from, float yaw) {
    const auto feet = rest(world_, from, 45, 80);
    if (!feet) return;
    Player p;
    p.pos = *feet;
    p.onGround = true;
    Command c;
    c.forward = 1;
    c.yaw = yaw;
    MovementSettings mov;
    Try t{*feet, yaw, jett_.dash(world_, p, c, mov, idea_.updraft), 0, {}};
    if (t.plan.falls || t.plan.length < 350) return;
    if (idea_.out) {
        // first it has to see who comes, and then nobody of them may see where it lands
        int sees = 0, seen = 0;
        for (const Vec3& q : targets_) {
            sees += world_.sees(*feet + Vec3{0, 0, 175}, q + Vec3{0, 0, 155});
            seen += world_.sees(t.plan.land + Vec3{0, 0, 155}, q + Vec3{0, 0, 175});
        }
        if (sees < std::max(2, int(targets_.size()) / 6)) return;
        t.cost = float(seen) * 300 - float(sees) * 6;
    } else {
        const bool in = isIn(to_, t.plan.land);
        float away = 1e9f;
        for (const Vec3& q : targets_) away = std::min(away, flatDistance(q, t.plan.land));
        if (!in && away > 250) return;
        t.open = exposure(world_, t.plan.land, places_);
        t.cost = float(t.open.angles) * 100 + (in ? 0.f : 120) + (t.plan.wall ? 60.f : 0);
        // a start that many see is no start
        t.cost += float(exposure(world_, *feet, places_).angles) * 45;
    }
    good_.push_back(std::move(t));
}

// Every throw from there, and the one that hides most.
void SpotFinder::trySmokes(const Try& t) {
    Spot s = best_;
    s.stand = t.from;
    s.yaw = t.yaw / kDegree;
    s.pitch = 0;
    s.dash = t.plan.land;
    s.smokes.clear();
    s.clear = toClear(world_, t.plan.land, idea_.out ? targets_ : places_);
    float cost = t.cost;
    if (std::string(idea_.hides) != "-") {
        std::vector<Vec3> bad;  // who should not see it
        for (const size_t i : t.open.seen)
            if (hides_.empty() || isIn(hides_, places_[i])) bad.push_back(places_[i]);
        if (bad.empty())
            for (const size_t i : t.open.seen) bad.push_back(places_[i]);
        Player p;
        p.pos = t.from;
        float most = -1;
        for (int side = -3; side <= 3; side++)
            for (int up = -2; up <= 4; up++) {
                const float yaw = t.yaw + float(side) * 11 * kDegree, pitch = float(up) * 7 * kDegree;
                const SmokePlan q = jett_.smoke(world_, p, heading(yaw, pitch), false);
                int hidden = 0;
                for (const Vec3& b : bad) hidden += smokeHides(q.center, JettPlan::kSmokeRadius, b + Vec3{0, 0, 175}, t.plan.land + Vec3{0, 0, 140});
                // near where one lands it also hides the last metres
                const float close = std::clamp(1 - flatDistance(q.center, t.plan.land) / 900, 0.f, 1.f), good = bad.empty() ? close : float(hidden) / float(bad.size()) + close * .3f;
                if (good <= most) continue;
                most = good;
                s.smokes = {q.center};
                s.yaw = yaw / kDegree;
                s.pitch = pitch / kDegree;
            }
        cost -= most * 160;
    }
    if (cost >= bestCost_) return;
    bestCost_ = cost;
    best_ = std::move(s);
}

bool SpotFinder::step(double milliseconds) {
    if (!error_.empty()) return true;
    constexpr size_t kBest = 8;
    const auto start = std::chrono::steady_clock::now();
    const auto late = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > milliseconds; };
    while (at_ < todo_.size()) {
        tryDash(todo_[at_].first, todo_[at_].second);
        at_++;
        if (at_ == todo_.size()) {
            std::sort(good_.begin(), good_.end(), [](const Try& a, const Try& b) { return a.cost < b.cost; });
            if (good_.size() > kBest) good_.resize(kBest);
            if (good_.empty()) return error_ = "From there no dash gets to " + best_.to + ".", true;
        }
        if (late()) return false;
    }
    while (smoke_ < good_.size()) {
        trySmokes(good_[smoke_++]);
        if (late()) return false;
    }
    return true;
}

std::vector<Vec3> toClear(const World& world, const Vec3& land, const std::vector<Vec3>& places, size_t most) {
    const Exposure e = exposure(world, land, places);
    std::vector<Vec3> open;
    for (const size_t i : e.seen) open.push_back(places[i]);
    std::sort(open.begin(), open.end(), [&](const Vec3& a, const Vec3& b) { return flatDistance(a, land) < flatDistance(b, land); });
    std::vector<Vec3> r;
    for (const Vec3& p : open)
        if (r.size() < most && std::none_of(r.begin(), r.end(), [&](const Vec3& q) { return std::fabs(std::remainder(yawTo(land, p) - yawTo(land, q), 2 * 3.14159265f)) < 25 * kDegree; })) r.push_back(p);
    return r;
}

}
