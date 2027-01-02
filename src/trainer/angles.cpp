#include "trainer/angles.h"
#include <algorithm>

namespace trainer {

void AngleWatch::start(std::vector<AnglePlace> places) {
    places_ = std::move(places);
    tries_.assign(places_.size(), {});
    for (size_t i = 0; i < tries_.size(); i++) tries_[i].which = i;
    open_.assign(places_.size(), {});
    fresh_.clear();
    now_ = 0;
}

bool AngleWatch::allDone() const {
    return std::all_of(tries_.begin(), tries_.end(), [](const AngleTry& t) { return t.done; });
}

std::optional<size_t> AngleWatch::next() const {
    for (size_t i = 0; i < tries_.size(); i++)
        if (!tries_[i].opened && !tries_[i].done) return i;
    return {};
}

std::vector<size_t> AngleWatch::takeDone() { return std::exchange(fresh_, {}); }

void AngleWatch::finish(size_t i) {
    AngleTry& t = tries_[i];
    if (std::exchange(t.done, true)) return;
    const Open& o = open_[i];
    if (t.opened) {
        constexpr float kSlow = 200, kOut = 150, kShort = 1;  // cm per second, cm and seconds
        t.peek = o.fast ? Peek::Dash : o.up ? Peek::Updraft : o.speed < kSlow ? Peek::Slice : o.hidden >= 0 && o.hidden - o.since < kShort && o.out < kOut ? Peek::Jiggle : Peek::Wide;
    }
    t.good = t.opened && std::fabs(t.heightCm) <= kHeight && std::fabs(t.side) <= kSide;
    if (!t.good && t.aimed == Aimed::After) t.good = t.late && *t.late <= kLate;
    fresh_.push_back(i);
}

void AngleWatch::skip(size_t i) {
    if (!tries_[i].opened) finish(i);
}

void AngleWatch::step(const World& world, const Recorder::Me& me, float dt) {
    constexpr double kTogether = .15, kWaits = 1.5, kGone = .25;  // seconds
    constexpr float kFast = 850, kUp = 760;
    now_ += dt;
    const Vec3 eye = me.feet + Vec3{0, 0, me.eye};
    for (size_t i = 0; i < places_.size(); i++) {
        AngleTry& t = tries_[i];
        Open& o = open_[i];
        if (t.done) continue;
        const Vec3 at = head(i);
        const bool clear = world.sees(eye, at);
        const Off off = offFrom(eye, me.yaw, me.pitch, at);
        const float speed = std::hypot(me.vel.x, me.vel.y);
        if (clear && !t.opened) {
            t.opened = true;
            t.at = o.since = now_;
            o.from = me.feet;
            o.speed = speed;
            const Vec3 d = at - eye;
            const float far = std::sqrt(dot(d, d));
            t.distance = far / 100;
            // from his head to the crosshair: the other way round
            t.height = -off.height;
            t.side = -off.side;
            t.heightCm = std::tan(std::clamp(t.height, -80.f, 80.f) * kDegree) * flatDistance(eye, at);
            for (size_t k = 0; k < places_.size(); k++)
                if (k != i && tries_[k].opened && now_ - tries_[k].at <= kTogether && flatDistance(places_[k].feet, places_[i].feet) > 100) tries_[k].together++, t.together++;
            if (off.whole() <= kAim) t.aimed = Aimed::Before;
        }
        if (!t.opened) continue;
        o.speed = std::max(o.speed, speed);
        o.out = std::max(o.out, flatDistance(me.feet, o.from));
        o.fast |= speed > kFast;
        o.up |= me.vel.z > kUp;
        if (t.aimed == Aimed::Skipped && clear && off.whole() <= kAim) {
            t.aimed = Aimed::After;
            t.late = float((now_ - o.since) * 1000);
        }
        if (clear) o.hidden = -1;
        else if (o.hidden < 0) o.hidden = now_;
        // over when it was looked at and one went on, or when it was in view long enough
        const double open = now_ - o.since;
        if (open > kWaits || (o.hidden >= 0 && now_ - o.hidden > kGone) || (t.aimed != Aimed::Skipped && open > .7)) finish(i);
    }
}

std::optional<size_t> NextAngle::step(const World& world, const Vec3& feet, float eye, const Vec3& vel, float yaw, const std::vector<Vec3>& heads, float dt) {
    constexpr float kEach = .12f, kHolds = .25f;  // seconds between two looks, and until it changes its mind
    constexpr float kFar = 6000;
    wait_ -= dt;
    const float speed = std::hypot(vel.x, vel.y);
    if (speed > 60) way_ = Vec3{vel.x / speed, vel.y / speed, 0};
    if (wait_ > 0) return now_;
    wait_ = kEach;
    since_ += kEach;
    const Vec3 from = feet + Vec3{0, 0, eye}, look = heading(yaw), ways[]{dot(way_, way_) > 0 ? way_ : look, look};
    std::optional<size_t> best;
    float least = 1e9f;
    for (size_t i = 0; i < heads.size(); i++) {
        const Vec3 d = heads[i] - from;
        const float far = std::hypot(d.x, d.y);
        if (far < 60 || far > kFar || dot(d, look) < .25f * far || world.sees(from, heads[i])) continue;
        for (const Vec3& way : ways) {
            const RayHit wall = world.raycast(feet + Vec3{0, 0, 90}, feet + Vec3{0, 0, 90} + way * 300, true);
            const float room = wall.found ? 300 * wall.t - 42 : 300.f;
            for (float s = 40; s <= room; s += 52) {
                if (!world.sees(from + way * s, heads[i])) continue;
                // the first one to open; of two that open together, the one nearer to where one looks
                const float cost = s + std::fabs(offFrom(from, yaw, 0, heads[i]).side) * 1.5f;
                if (cost < least) least = cost, best = i;
                break;
            }
        }
    }
    if (best == now_) wanted_ = best, since_ = 0;
    else if (best != wanted_) wanted_ = best, since_ = 0;
    // one that came into view is over at once; the others wait a moment, so that the mark does not jump about
    const bool over = now_ && (*now_ >= heads.size() || world.sees(from, heads[*now_]));
    if (over || !now_ || since_ >= kHolds) now_ = wanted_;
    return now_;
}

}
