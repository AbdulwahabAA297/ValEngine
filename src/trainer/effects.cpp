#include "trainer/effects.h"
#include "trainer/angles.h"
#include "trainer/utility.h"
#include <algorithm>
#include <cmath>

namespace trainer {

float Effects::caughtBy(float off) {
    // nearly all of it while it is on the screen, and nothing with the back to it
    return off <= 52 ? 1.f : off >= 118 ? 0.f : 1 - (off - 52) / 66;
}

void Effects::clear() {
    blind_ = 0;
    before_ = -1e18;
    popped_.clear();
    told_.clear();
    flashes_ = caught_ = 0;
}

float Effects::white() const { return std::clamp(blind_ / .65f, 0.f, 1.f); }

Effects::Step Effects::step(std::span<const Object> all, const std::function<bool(const Object&)>& hostile, double ms, const World& world, const Me& me, float dt) {
    Step r;
    if (ms < before_) clear();
    const double before = before_;
    before_ = ms;
    blind_ = std::max(0.f, blind_ - dt);
    if (!me.alive) return r;
    const Vec3 eye = me.feet + Vec3{0, 0, me.eye};
    for (const Object& o : all) {
        if (ms < o.from || !hostile(o)) continue;
        const float flat = std::hypot(o.at.x - me.feet.x, o.at.y - me.feet.y);
        switch (o.kind) {
            case Object::Flash: {
                // from when it opens, and once
                if (before >= o.from || before < o.from - 400 || !popped_.insert(o.id).second) break;
                r.popped = true;
                if (!world.sees(eye, o.at)) break;
                flashes_++;
                const Off off = offFrom(eye, me.yaw, me.pitch, o.at);
                const float part = caughtBy(std::hypot(off.side, off.height));
                if (part <= .05f) break;
                blind_ = std::max(blind_, kFull * part);
                caught_ += part > .35f;
                r.blinded = part > .35f;
                r.from = o.at;
                break;
            }
            case Object::Molly:
                if (ms <= o.until && flat < radiusOf(o) && std::fabs(o.at.z - me.feet.z) < 130) r.damage += kBurns * dt, r.from = o.at;
                break;
            case Object::Slow:
                if (ms <= o.until && flat < radiusOf(o) && std::fabs(o.at.z - me.feet.z) < 130) r.slow = kSlows;
                break;
            case Object::Recon:
                // it looks around once per second
                if (ms <= o.until && ms - (told_.contains(o.id) ? told_[o.id] : -1e9) >= 1000 && flat < radiusOf(o) && world.sees(o.at + Vec3{0, 0, 60}, me.feet + Vec3{0, 0, me.eye - 45})) {
                    told_[o.id] = ms;
                    r.revealed = true;
                    r.from = o.at;
                }
                break;
            default: break;
        }
    }
    return r;
}

Object thing(DrillUse::Kind kind, const Vec3& at, const Vec3& from, double ms, float lasts, int id, int who) {
    static constexpr struct { Object::Kind kind; float flies, lasts, up; } kOf[]{{Object::Smoke, .8f, 15, 150}, {Object::Flash, .9f, .1f, 170}, {Object::Recon, .7f, 2.2f, 30}, {Object::Molly, .9f, 7, 0}, {Object::Slow, .9f, 7, 0}};
    const auto& k = kOf[kind];
    Object o;
    o.id = id;
    o.who = std::max(0, who);
    o.kind = k.kind;
    if (kind == DrillUse::Recon) o.radius = 3000;
    o.from = int(ms);
    o.until = int(ms + double(lasts > 0 && kind != DrillUse::Flash ? lasts : k.lasts) * 1000);
    o.at = at + Vec3{0, 0, k.up};
    // in the air, in a curve
    constexpr int kSteps = 8;
    for (int n = 0; n <= kSteps; n++) {
        const float p = float(n) / kSteps;
        o.path.push_back({int(ms - double(k.flies * (1 - p)) * 1000), from + (o.at - from) * p + Vec3{0, 0, 180 * 4 * p * (1 - p)}});
    }
    return o;
}

std::vector<Object> thingsOf(const DrillPlan& plan, std::mt19937& rng) {
    std::vector<Object> r;
    for (size_t k = 0; k < plan.uses.size(); k++) {
        const DrillUse& u = plan.uses[k];
        const float when = std::max(1.f, u.from + std::uniform_real_distribution<float>(-u.vary, std::nextafter(u.vary, 1e9f))(rng));
        const Vec3 from = u.spot >= 0 ? plan.spots[size_t(u.spot)].looksFrom() + Vec3{0, 0, 150} : u.pos + Vec3{0, 0, 500};
        r.push_back(thing(u.kind, u.pos, from, double(when) * 1000, u.lasts, int(k) + 1, u.spot));
        r.back().who = u.spot;
    }
    std::stable_sort(r.begin(), r.end(), [](const Object& a, const Object& b) { return a.begins() < b.begins(); });
    return r;
}

}
