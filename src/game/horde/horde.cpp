#include "game/horde/horde.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kTurn = 6.2831853f;
    constexpr float kNearest = 1850, kFarthest = 2650;  // where they appear, from the center
    constexpr float kFar = 1300;  // from here on they only come closer
    constexpr float kGap = .3f;  // seconds between two that appear, so they do not come as a wall
    constexpr float kBodyRadius = 42;

    float apart(float a, float b) { return std::fabs(std::remainder(a - b, kTurn)); }
    float fromCenter(const Vec3& p) { return std::hypot(p.x, p.y); }
}

void Horde::reset(unsigned seed) {
    rng_.seed(seed);
    runners_.clear();
    bag_.clear();
    sinceLast_ = 9;
    reached_ = streak_ = best_ = 0;
}

void Horde::keepInside(Player& p) const {
    const float d = fromCenter(p.pos);
    if (d <= arena_.walk) return;
    const Vec3 out{p.pos.x / d, p.pos.y / d, 0};
    p.pos.x = out.x * arena_.walk;
    p.pos.y = out.y * arena_.walk;
    if (const float v = dot(p.vel, out); v > 0) p.vel = p.vel - out * v;
}

Horde::Runner& Horde::runner(size_t which) {
    if (runners_.size() <= which) runners_.resize(which + 1);
    return runners_[which];
}

void Horde::tick(float dt) { sinceLast_ += dt; }

// Each way once, in an order of its own, before any of them comes again.
Approach Horde::next() {
    if (bag_.empty()) {
        for (int k = 1; k < kApproaches; k++) bag_.push_back(Approach(k));
        std::shuffle(bag_.begin(), bag_.end(), rng_);
    }
    const Approach a = bag_.back();
    bag_.pop_back();
    return a;
}

std::optional<Vec3> Horde::appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) {
    if (sinceLast_ < kGap) return {};
    Runner& r = runner(which);
    // of a few places, the emptiest side, better if a cover hides it: they surround the player and come out from behind something
    float best = -1, side = 0;
    Vec3 place;
    for (int k = 0; k < 12; k++) {
        const float a = between(0, kTurn), far = between(kNearest, kFarthest);
        const Vec3 p{std::cos(a) * far, std::sin(a) * far, 0};
        if (!paths_.isFree(p) || !paths_.reaches(p)) continue;
        float empty = r.known ? apart(a, r.from) : kTurn / 2;
        bool taken = false;
        for (const Bot& b : list) {
            if (!b.exists) continue;
            taken |= fromCenter(b.j.pos - p) < 150;
            if (b.alive) empty = std::min(empty, apart(a, std::atan2(b.j.pos.y, b.j.pos.x)));
        }
        const float score = empty + (arena_.covers(eye, p) ? .7f : 0.f);
        if (taken || score <= best) continue;
        best = score;
        side = a;
        place = p;
    }
    if (best < 0) return {};
    r = {};
    r.from = side;
    r.known = true;
    start(r, approach == Approach::Mixed ? next() : approach);
    if (approach == Approach::Mixed && rng_() % 100 < 40) r.changes = between(1.5f, 3);
    if (r.way != Approach::Straight) r.roams = between(.8f, 3.5f);
    sinceLast_ = 0;
    return place;
}

void Horde::start(Runner& r, Approach way) {
    r.way = way;
    r.side = way == Approach::Straight ? 0 : anySide();
    r.resting = r.crouched = false;
    r.left = way == Approach::Circling ? between(1.2f, 2.4f) : between(.3f, .8f);
}

// What comes after the time of each decision runs out.
void Horde::decide(Runner& r, bool roaming) {
    switch (r.way) {
    case Approach::Strafing:  // sometimes only a feint, too short to follow
        r.side = -r.side;
        r.left = rng_() % 4 ? between(.28f, .65f) : between(.12f, .2f);
        break;
    case Approach::Jumping:
        r.side = float(int(rng_() % 3)) - 1;
        r.left = between(.05f, .55f);  // running, until the next jump
        break;
    case Approach::Crouching:
        r.resting = r.crouched = !r.resting;
        if (!r.resting) r.side = float(int(rng_() % 3)) - 1;
        r.left = r.resting ? between(.25f, .6f) : between(.4f, .95f);
        break;
    case Approach::StopAndGo:
        r.resting = !r.resting;
        r.crouched = r.resting && rng_() % 3 == 0;
        if (!r.resting) r.side = rng_() % 4 ? -r.side : r.side;
        r.left = r.resting ? between(.18f, .42f) : between(.35f, .8f);
        break;
    case Approach::Circling:
        r.side = -r.side;
        r.left = between(1.2f, 2.4f);
        break;
    default: r.left = 9;
    }
    if (!roaming) return;
    // far away the runs to the side are longer, from one cover to another
    if (r.side == 0) r.side = anySide();
    if (!r.resting) r.left += between(.2f, .7f);
}

// The command is relative to where the bot looks, which is always the player; the way it goes is another thing.
Command Horde::drive(size_t which, const Bot& b, float dt) {
    Runner& r = runner(which);
    const Vec3& p = b.j.pos;
    r.roams -= dt;
    const bool roaming = r.roams > 0 && fromCenter(p) > kFar;
    if (r.changes > 0 && (r.changes -= dt) <= 0 && b.j.onGround) {
        const Approach before = r.way;
        for (int k = 0; k < 2 && r.way == before; k++) start(r, next());
        r.changes = between(1.5f, 3);
    }
    Command c;
    c.yaw = b.yaw;
    // in the air nothing is decided: the jump goes where it started
    if (b.j.onGround && (r.left -= dt) <= 0) {
        c.jump = r.way == Approach::Jumping;
        decide(r, roaming);
    }
    if ((r.looks -= dt) <= 0) {
        r.target = paths_.ahead(p);
        r.looks = .08f;
    }
    c.crouch = r.crouched;
    if (r.resting && r.way == Approach::StopAndGo) return c;
    const auto unit = [](Vec3 v) {
        v.z = 0;
        return v * (1 / std::max(1e-3f, std::hypot(v.x, v.y)));
    };
    const Vec3 to = unit(r.target - p), across{-to.y, to.x, 0};
    const float aside = roaming ? 3.5f : r.way == Approach::Circling ? 1.4f : r.way == Approach::Strafing ? 1.3f
        : r.way == Approach::Crouching ? .7f : .8f;
    Vec3 way = to;
    // to the side only where there is room; if there is not, the other side; if neither, straight on
    for (int k = 0; k < 2 && r.side != 0; k++) {
        const Vec3 v = unit(to + across * (r.side * aside));
        if (paths_.isOpen(p, p + v * 110)) {
            way = v;
            break;
        }
        r.side = -r.side;
    }
    c.forward = way.x * std::cos(b.yaw) + way.y * std::sin(b.yaw);
    c.side = -way.x * std::sin(b.yaw) + way.y * std::cos(b.yaw);
    return c;
}

bool Horde::arrived(size_t, const Bot& b) {
    if (fromCenter(b.j.pos) > arena_.zone + kBodyRadius) return false;
    reached_++;
    streak_ = 0;
    return true;
}

void Horde::died(size_t) { best_ = std::max(best_, ++streak_); }
