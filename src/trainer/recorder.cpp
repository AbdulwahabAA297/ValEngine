#include "trainer/recorder.h"
#include "game/weapons/recoil.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace trainer {

namespace {
    constexpr float kDegrees = 180 / 3.14159265f;
    constexpr double kForgets = 1.5;   // seconds without a line or a bullet, and a fight is over
    constexpr float kNear = 2000;      // cm
    constexpr float kHead = 12;        // radius of a head, cm
    constexpr double kCover = 1;       // seconds to be out of sight after a fight
    constexpr double kTogether = .15;  // seconds within which two places came into view at the same moment

    float flat(const Vec3& d) { return std::hypot(d.x, d.y); }
    float length(const Vec3& d) { return std::sqrt(dot(d, d)); }
    Vec3 directionOf(float yaw, float pitch) { return {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)}; }
}

float accurateSpeed(const WeaponStats& weapon, float maxSpeed) {
    const float most = maxSpeed * weapon.speed;
    Recoil r;
    r.use(&weapon);
    r.reset(1);
    const float still = r.errors({})[1];
    constexpr int kSteps = 1000;
    for (int k = 1; k <= kSteps; k++) {
        const float share = float(k) / kSteps;
        if (r.errors({.speed = share})[1] > still + .01f) return most * float(k - 1) / kSteps;
    }
    return most;
}

const char* peekName(Peek p) {
    static constexpr const char* kNames[]{"none", "slice", "jiggle", "shoulder", "wide", "dash", "updraft", "held"};
    return kNames[size_t(p)];
}

const char* mistakeName(Mistake m) {
    static constexpr const char* kNames[]{"", "did_not_clear", "open_to_two", "same_peek_twice", "shot_moving", "clicked_early", "too_low", "too_high", "wide_of_it", "slow_first_bullet", "reloading",
        "crouching", "dash_unused", "skipped_angle"};
    return kNames[size_t(m)];
}

const char* mistakeText(Mistake m) {
    static constexpr const char* kTexts[]{"", "You walked past a place without looking at it, and died from there.", "You were open to two or more of them at once.",
        "You came out at the same place twice in a row.", "Your first bullet was shot while still moving.", "You clicked before the crosshair was on him.", "Your crosshair was too low when he came into view.",
        "Your crosshair was too high when he came into view.", "Your crosshair was far to the side when he came into view.", "Your first bullet came late.", "You died while reloading.",
        "Crouching put your head where his bullet was.", "You died with your dash unused.", "You went past an angle without aiming at it."};
    return kTexts[size_t(m)];
}

std::vector<Mistake> Fight::mistakes() const {
    std::vector<Mistake> r;
    const bool lost = result == FightEnd::Lost;
    if (didNotClear) r.push_back(DidNotClear);
    if (openTo >= 2) r.push_back(OpenToTwo);
    if (samePeek) r.push_back(SamePeekTwice);
    if (moving.value_or(false)) r.push_back(ShotMoving);
    if (clickedEarly.value_or(false)) r.push_back(ClickedEarly);
    if (heightCm && *heightCm < -15) r.push_back(TooLow);
    if (heightCm && *heightCm > 15) r.push_back(TooHigh);
    if (side && std::fabs(*side) > 5) r.push_back(WideOfIt);
    if (firstBullet && *firstBullet > 600) r.push_back(SlowFirstBullet);
    if (reloadBullets) r.push_back(Reloading);
    if (crouchCost) r.push_back(Crouching);
    if (lost && dashReady.value_or(false)) r.push_back(DashUnused);
    return r;
}

Mistake RoundReport::mistake() const {
    std::array<int, kMistakes> times{};
    for (const Fight& f : fights)
        for (const Mistake m : f.mistakes()) times[size_t(m)] += f.result == FightEnd::Lost ? 2 : 1;  // what came before a death counts twice
    const auto most = std::max_element(times.begin() + 1, times.end());
    return *most ? Mistake(most - times.begin()) : NoMistake;
}

void Recorder::start(std::vector<Vec3> places) {
    contacts_.clear();
    live_.clear();
    places_.clear();
    for (const Vec3& p : places) places_.push_back({p + Vec3{0, 0, heads.standing}});
    path_.clear();
    shots_.clear();
    report_ = {};
    me_ = {};
    now_ = 0;
    accurateSince_ = -1;
    lastShot_ = -99;
    turn_ = 0;
    going_ = true;
}

float Recorder::headOf(float height) const {
    return heads.crouched + (heads.standing - heads.crouched) * std::clamp((height - 156) / 40, 0.f, 1.f);
}

// To the head, the chest or one of the shoulders of somebody.
bool Recorder::clear(const World& w, const Vec3& from, const Vec3& feet, float height) const {
    const Vec3 way = feet - from;
    const float n = std::max(1.f, flat(way)), high = headOf(height);
    const Vec3 side{-way.y / n * 20, way.x / n * 20, 0};
    return w.sees(from, feet + Vec3{0, 0, high}) || w.sees(from, feet + Vec3{0, 0, high * .78f}) || w.sees(from, feet + side + Vec3{0, 0, high * .82f})
        || w.sees(from, feet - side + Vec3{0, 0, high * .82f});
}

float Recorder::offAim(const Vec3& at) const {
    const Vec3 d = at - eye();
    return std::acos(std::clamp(dot(d, directionOf(me_.yaw, me_.pitch)) / std::max(1.f, length(d)), -1.f, 1.f)) * kDegrees;
}

bool Recorder::onScreen(const Vec3& at) const {
    const Vec3 d = at - eye(), ahead = directionOf(me_.yaw, me_.pitch), right{-std::sin(me_.yaw), std::cos(me_.yaw), 0}, up = cross(ahead, right);
    const float far = dot(d, ahead), half = std::tan(me_.fov / 2 / kDegrees);
    return far > 1 && std::fabs(dot(d, right)) < far * half && std::fabs(dot(d, up)) < far * half * 9 / 16;
}

int Recorder::begin(int who) {
    Contact& c = contacts_[size_t(who)];
    if (c.fight >= 0) return c.fight;
    Fight f;
    f.who = who;
    f.number = int(report_.fights.size()) + 1;
    f.began = now_;
    f.enemy = c.now.feet;
    f.mine = me_.feet;
    f.enemyCrouched = c.now.height < 176;
    f.enemyGun = c.now.gun;
    f.distance = length(headAt(c.now) - eye()) / 100;
    report_.fights.push_back(f);
    Live l;
    l.hisSince = c.his ? c.hisSince : -1;
    l.mineSince = c.mine ? c.mineSince : -1;
    l.from = me_.feet;
    // how much each one moved just before
    constexpr double kBefore = .4;
    for (const Seen& s : path_)
        if (s.time >= now_ - kBefore) {
            l.moved = flat(me_.feet - s.feet);
            break;
        }
    for (const Seen& s : path_)
        if (s.time >= now_ - .3) l.dash |= s.dash, l.updraft |= s.updraft;
    l.heMoved = c.path.empty() ? 0 : flat(c.now.feet - c.path.front());
    l.speed = flat(me_.vel);
    live_.push_back(l);
    c.fight = int(report_.fights.size()) - 1;
    return c.fight;
}

// He is on my screen for the first time in this fight.
void Recorder::view(int fight, int who) {
    Fight& f = report_.fights[size_t(fight)];
    Live& l = live_[size_t(fight)];
    if (std::exchange(l.viewed, true)) return;
    l.viewedAt = now_;
    const Contact& c = contacts_[size_t(who)];
    l.mineSince = c.mineSince;
    f.enemy = c.now.feet;
    f.mine = me_.feet;
    f.enemyCrouched = c.now.height < 176;
    const Vec3 d = headAt(c.now) - eye();
    const float away = std::max(1.f, flat(d)), high = std::atan2(d.z, away);
    f.distance = length(d) / 100;
    f.height = (me_.pitch - high) * kDegrees;
    f.side = std::remainder(me_.yaw - std::atan2(d.y, d.x), 2 * 3.14159265f) * kDegrees;
    f.heightCm = away * (std::tan(std::clamp(me_.pitch, -1.5f, 1.5f)) - std::tan(high));
    // the same angle as the last time I shot, from the same place, and not in view since
    for (const Shot& s : shots_)
        if (s.leftSight && now_ - s.time < 5 && flat(s.feet - me_.feet) < 100 && std::fabs(std::remainder(s.yaw - std::atan2(d.y, d.x), 2 * 3.14159265f)) < 10 / kDegrees) f.samePeek = true;
}

void Recorder::step(const World& world, const Me& me, const std::vector<Enemy>& enemies, float dt) {
    if (!going_) return;
    now_ += dt;
    world_ = &world;
    me_ = me;
    contacts_.resize(std::max(contacts_.size(), enemies.size()));
    path_.push_back({now_, me.feet, me.vel, me.yaw, me.pitch, me.dashing, me.updrafting});
    while (path_.size() > 2 && path_.front().time < now_ - 2) path_.pop_front();

    const bool accurate = me.onGround && flat(me.vel) <= me.accurate;
    if (!accurate) accurateSince_ = -1;
    else if (accurateSince_ < 0) {
        accurateSince_ = now_;
        // a first bullet that did not wait for this
        for (size_t k = 0; k < live_.size(); k++)
            if (std::exchange(live_[k].early, false)) report_.fights[k].stop = float(live_[k].shotAt - now_) * 1000;
    }
    for (size_t k = 0; k < live_.size(); k++)
        if (live_[k].early && now_ - live_[k].shotAt > .5) live_[k].early = false, report_.fights[k].stop = -500.f;
    if (!me.alive) return;

    int near = 0, open = 0;
    bool anyHis = false;
    for (size_t i = 0; i < enemies.size(); i++) {
        Contact& c = contacts_[i];
        const Enemy& e = enemies[i];
        if (!e.alive) {
            c.mine = c.his = false;
            c.path.clear();
            continue;
        }
        c.path.push_back(e.feet);
        if (c.path.size() > 52) c.path.pop_front();
        c.now = e;
        near += flat(e.feet - me.feet) < kNear;
        // with many of them, each one is looked at every few steps
        const size_t apart = 1 + enemies.size() / 9;
        if ((turn_ + i) % apart == 0) {
            const bool mine = clear(world, eye(), e.feet, e.height), his = clear(world, headAt(e), me.feet, me.height);
            if (mine && !c.mine) c.mineSince = now_, c.leastAim = 180;
            if (his && !c.his) c.hisSince = now_;
            c.mine = mine;
            c.his = his;
        }
        open += c.his;
        anyHis |= c.his;
        if (c.mine) c.leastAim = std::min(c.leastAim, offAim(headAt(e)));
        if (c.mine || c.his) c.last = now_;
        if (c.mine && onScreen(headAt(e))) view(begin(int(i)), int(i));
        if (c.fight >= 0) {
            Live& l = live_[size_t(c.fight)];
            if (c.his && l.hisSince < 0) l.hisSince = c.hisSince;
            l.out = std::max(l.out, flat(me.feet - l.from));
            if (now_ - c.last > kForgets && now_ - l.lastBullet > kForgets) end(int(i), FightEnd::BrokeOff);
        }
    }
    for (Shot& s : shots_)
        if (!s.leftSight) s.leftSight = !anyHis || flat(s.feet - me.feet) > 60;
    for (size_t k = 0; k < live_.size(); k++) {
        Live& l = live_[k];
        Fight& f = report_.fights[k];
        if (f.result == FightEnd::Open) {
            l.nearby = std::max(l.nearby, near);
            l.most = std::max(l.most, open);
            if (!l.hitMe) f.openTo = l.most;
        }
        settle(k, false);
    }
    // places where somebody could stand, a few each time
    if (!places_.empty())
        for (size_t n = 0; n < 1 + places_.size() / 8; n++) {
            Place& p = places_[(turn_ * (1 + places_.size() / 8) + n) % places_.size()];
            const bool was = p.open;
            p.open = world.sees(eye(), p.head);
            if (p.open && !was) p.since = now_;
        }
    turn_++;
}

// What needs some time after the fact. now: there will be no more.
void Recorder::settle(size_t k, bool now) {
    Live& l = live_[k];
    Fight& f = report_.fights[k];
    if (l.viewed && !l.anglesDone && (now || now_ - l.viewedAt > kTogether)) {
        l.anglesDone = true;
        const auto together = std::count_if(places_.begin(), places_.end(), [&](const Place& p) { return p.open && std::fabs(p.since - l.viewedAt) <= kTogether && flat(p.head - f.enemy) > 100; });
        f.anglesOpen = 1 + int(together);
    }
    const double last = std::max(l.endedAt, l.lastBullet);
    if (f.result != FightEnd::Open && !l.coverDone) {
        const bool open = std::any_of(contacts_.begin(), contacts_.end(), [](const Contact& c) { return c.his; }) || (world_ && me_.alive && clear(*world_, headAt({f.enemy, 196.f}), me_.feet, me_.height));
        if (!open) f.backToCover = l.coverDone = true;
        if (now || now_ - last > kCover) l.coverDone = true;
    }
}

void Recorder::shot(float own, float moving) {
    if (!going_) return;
    const bool fast = !me_.onGround || flat(me_.vel) > me_.accurate, newBurst = now_ - lastShot_ > .2;
    report_.bullets++;
    report_.movingBullets += fast;
    report_.bursts += newBurst;
    report_.burstsMoving += newBurst && fast;
    report_.errors.push_back({now_, moving, own, fast});
    shots_.push_back({now_, me_.feet, me_.yaw, false});
    if (shots_.size() > 60) shots_.erase(shots_.begin());
    // it belongs to the one closest to the crosshair, of those in view or just seen
    int best = -1;
    float least = 30;
    for (size_t i = 0; i < contacts_.size(); i++) {
        const Contact& c = contacts_[i];
        if (c.fight < 0 || report_.fights[size_t(c.fight)].result != FightEnd::Open || (!c.mine && now_ - c.last > 1)) continue;
        if (const float off = offAim(headAt(c.now)); off < least) least = off, best = int(i);
    }
    lastShot_ = now_;
    if (best < 0) return;
    const Contact& c = contacts_[size_t(best)];
    Fight& f = report_.fights[size_t(c.fight)];
    Live& l = live_[size_t(c.fight)];
    f.bullets++;
    f.movingBullets += fast;
    l.lastBullet = now_;
    if (f.bullets > 1) return;

    // the first bullet of the fight
    if (l.viewed) f.firstBullet = float(now_ - l.viewedAt) * 1000;
    f.moving = fast;
    f.speed = flat(me_.vel);
    f.crouched = me_.height < 176;
    if (l.hisSince >= 0) f.seenBeforeShot = float(now_ - l.hisSince) * 1000;
    l.shotAt = now_;
    // the fastest I was in the last moment says from where to where I was going
    Vec3 fastest;
    for (const Seen& s : path_)
        if (s.time >= now_ - .35 && flat(s.vel) > flat(fastest)) fastest = s.vel;
    if (flat(fastest) > me_.accurate) {
        const float right = -fastest.x * std::sin(me_.yaw) + fastest.y * std::cos(me_.yaw), ahead = fastest.x * std::cos(me_.yaw) + fastest.y * std::sin(me_.yaw);
        f.strafe = std::fabs(right) < std::fabs(ahead) ? Went::Other : right > 0 ? Went::Right : Went::Left;
        if (fast) l.early = true;
        else if (accurateSince_ >= 0) f.stop = float(now_ - accurateSince_) * 1000;
    }
    // how far from his head, and how fast it was still getting there
    const Vec3 head = headAt(c.now);
    const float off = offAim(head);
    f.aimOff = off;
    constexpr double kSpan = .03;
    for (const Seen& s : path_)
        if (s.time >= now_ - kSpan) {
            const double t = std::max(1. / 128, now_ - s.time);
            const float turned = std::acos(std::clamp(dot(directionOf(s.yaw, s.pitch), directionOf(me_.yaw, me_.pitch)), -1.f, 1.f)) * kDegrees;
            f.aimSpeed = float(turned / t);
            const Vec3 d = head - (s.feet + Vec3{0, 0, me_.eye});
            const float before = std::acos(std::clamp(dot(d, directionOf(s.yaw, s.pitch)) / std::max(1.f, length(d)), -1.f, 1.f)) * kDegrees;
            const float size = std::atan2(kHead, std::max(1.f, length(d))) * kDegrees;
            f.clickedEarly = off > size + .2f && float((before - off) / t) > 20;
            break;
        }
    // how much of me he sees
    if (world_) {
        int seen = 0, all = 0;
        const Vec3 his = head, way = me_.feet - his;
        const float n = std::max(1.f, flat(way));
        for (const float high : {.12f, .35f, .55f, .75f, .93f})
            for (const float side : {-18.f, 0.f, 18.f}) {
                all++;
                seen += world_->sees(his, me_.feet + Vec3{-way.y / n * side, way.x / n * side, me_.height * high});
            }
        f.bodyShown = 100 * seen / all;
    }
}

void Recorder::hit(int who, int region, bool killed, bool wall) {
    if (!going_ || who < 0) return;
    contacts_.resize(std::max(contacts_.size(), size_t(who) + 1));
    (region == 1 ? report_.head : region == 2 ? report_.leg : report_.body)++;
    const int k = begin(who);
    Fight& f = report_.fights[size_t(k)];
    f.through = wall ? Fight::Wall : Fight::Nothing;
    if (world_ && !wall) {
        World empty;
        empty.veils = world_->veils;
        empty.prepare();
        if (!empty.sees(eye(), headAt(contacts_[size_t(who)].now))) f.through = Fight::Smoke;
    }
    contacts_[size_t(who)].last = now_;
    if (killed) {
        report_.kills++;
        end(who, FightEnd::Won);
    }
}

void Recorder::shotAtMe(int who) {
    if (!going_ || who < 0) return;
    contacts_.resize(std::max(contacts_.size(), size_t(who) + 1));
    contacts_[size_t(who)].last = now_;
    live_[size_t(begin(who))].fought = true;
}

void Recorder::hurt(int who, const Vec3& from, const Vec3& dir, int region, bool killed) {
    if (!going_ || who < 0) return;
    contacts_.resize(std::max(contacts_.size(), size_t(who) + 1));
    Contact& c = contacts_[size_t(who)];
    const bool wasOpen = c.fight >= 0;
    const int k = begin(who);
    Fight& f = report_.fights[size_t(k)];
    Live& l = live_[size_t(k)];
    c.last = now_;
    l.fought = true;
    for (Live& x : live_) x.hitMe = true;  // how many they were open to is counted until here
    if (!killed) return;
    f.didNotClear = c.mine && c.mineSince >= 0 && now_ - c.mineSince > .2 && c.leastAim > 10 && !l.viewed;
    f.didNotClear |= c.mine && l.viewed && c.leastAim > 10 && f.bullets == 0;
    f.dashReady = me_.dashReady;
    if (me_.reloading) f.reloadBullets = me_.bullets;
    if (f.bullets == 0 && !wasOpen) f.openTo = std::max(f.openTo, 1);
    if (region == 1 && me_.height < 176) {
        // the head of somebody standing there, and how far from it the bullet went
        const Vec3 d = me_.feet + Vec3{0, 0, heads.standing} - from;
        const float along = dot(d, dir);
        f.crouchCost = length(d - dir * along) > kHead + 2;
    }
    if (!f.bodyShown && world_) {
        int seen = 0, all = 0;
        const Vec3 way = me_.feet - from;
        const float n = std::max(1.f, flat(way));
        for (const float high : {.12f, .35f, .55f, .75f, .93f})
            for (const float side : {-18.f, 0.f, 18.f}) {
                all++;
                seen += world_->sees(from, me_.feet + Vec3{-way.y / n * side, way.x / n * side, me_.height * high});
            }
        f.bodyShown = 100 * seen / all;
    }
    end(who, FightEnd::Lost);
    for (size_t i = 0; i < contacts_.size(); i++)
        if (contacts_[i].fight >= 0) end(int(i), FightEnd::BrokeOff);
    me_.alive = false;
}

void Recorder::end(int who, FightEnd how) {
    if (who < 0 || size_t(who) >= contacts_.size()) return;
    Contact& c = contacts_[size_t(who)];
    if (c.fight < 0) return;
    const size_t k = size_t(std::exchange(c.fight, -1));
    Fight& f = report_.fights[k];
    Live& l = live_[k];
    f.result = how;
    f.ended = now_;
    l.endedAt = now_;
    if (how != FightEnd::BrokeOff) l.most = std::max(l.most, 1);
    f.openTo = std::max(f.openTo, how == FightEnd::Lost ? 1 : 0);
    f.oneAtATime = l.nearby >= 2 && l.most <= 1;
    if (l.hisSince >= 0 && l.mineSince >= 0) f.heSawFirst = float(l.mineSince - l.hisSince) * 1000;
    // how I came out
    const double shown = (l.hisSince >= 0 ? now_ - l.hisSince : 0);
    constexpr float kStill = 25;
    f.peek = l.dash ? Peek::Dash : l.updraft ? Peek::Updraft : !l.viewed && l.moved >= kStill ? Peek::Shoulder : l.moved < kStill ? (l.heMoved >= kStill ? Peek::Held : Peek::None)
        : l.speed < 200 ? Peek::Slice : how == FightEnd::BrokeOff && shown < .35 + kForgets && l.out < 150 ? Peek::Jiggle : Peek::Wide;
}

RoundReport Recorder::finish() {
    if (!going_) return report_;
    for (size_t i = 0; i < contacts_.size(); i++)
        if (contacts_[i].fight >= 0) end(int(i), FightEnd::BrokeOff);
    for (size_t k = 0; k < live_.size(); k++) {
        if (std::exchange(live_[k].early, false)) report_.fights[k].stop = -500.f;
        settle(k, true);
    }
    // somebody who only crossed the screen is not a fight
    std::vector<Fight> fights;
    for (size_t k = 0; k < live_.size(); k++)
        if (const Fight& f = report_.fights[k]; f.result != FightEnd::BrokeOff || f.bullets || live_[k].fought) fights.push_back(f);
    report_.fights = std::move(fights);
    for (size_t k = 0; k < report_.fights.size(); k++) report_.fights[k].number = int(k) + 1;
    report_.seconds = now_;
    going_ = false;
    return report_;
}

}
