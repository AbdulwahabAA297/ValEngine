#include "trainer/film.h"
#include "trainer/history.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <random>

namespace trainer {

namespace { constexpr float kDegrees = 180 / 3.14159265f; }

void Film::start(std::string map, std::string agent) {
    *this = {};
    map_ = std::move(map);
    agent_ = std::move(agent);
    going_ = true;
}

Sample Film::sampleOf(const Body& b, int ms) {
    Sample s;
    s.ms = ms;
    s.feet = b.feet;
    s.yaw = std::remainder(b.yaw * kDegrees, 360.f);
    s.pitch = b.pitch * kDegrees;
    s.height = b.height;
    s.flags = static_cast<unsigned char>((b.height < (kStandingHeight + kCrouchedHeight) / 2 ? Crouched : 0) | (b.scoped ? Scoped : 0) | (b.inAir ? InAir : 0) | (b.silent ? Silent : 0));
    return s;
}

void Film::note(Life& l, const Body& b, int ms) {
    l.samples.push_back(sampleOf(b, ms));
    if (l.held.empty() || l.held.back().thing != b.thing) l.held.push_back({ms, 0, b.thing});
    if (l.health.empty() || l.health.back().health != b.life || l.health.back().armour != b.armour) l.health.push_back({ms, 0, b.life, b.armour});
}

int Film::lifeNow(int who) const { return who >= 0 && size_t(who) < now2_.size() ? now2_[size_t(who)] : -1; }

void Film::step(const Body& me, const std::vector<Body>& others, float dt) {
    if (!going_) return;
    now_ += dt;
    const int ms = int(now_ * 1000);
    constexpr int kEach = 15;
    if (ms - last_ < kEach) return;
    last_ = ms;
    me_.slot = me.slot;
    if (me.alive && me_.until == 1 << 30) note(me_, me, ms);
    now2_.resize(std::max(now2_.size(), others.size()), -1);
    for (size_t k = 0; k < others.size(); k++) {
        const Body& b = others[k];
        if (!b.alive) {
            now2_[k] = -1;
            continue;
        }
        if (now2_[k] < 0) {
            now2_[k] = int(lives_.size());
            lives_.emplace_back();
            lives_.back().who = int(k);
            lives_.back().agent = b.agent;
            lives_.back().ally = b.ally;
            lives_.back().slot = b.slot;
        }
        note(lives_[size_t(now2_[k])], b, ms);
    }
}

void Film::shot(int who, int thing, float yaw, float pitch) {
    if (!going_) return;
    const int l = lifeNow(who);
    if (who == kMe || l >= 0) shots_.push_back({int(now_ * 1000), who == kMe ? kMe : l, thing, true, std::remainder(yaw * kDegrees, 360.f), pitch * kDegrees});
    if (l >= 0) lives_[size_t(l)].weight += 3;
}

void Film::hit(int from, int to, int thing, int region, float damage, bool wall) {
    if (!going_) return;
    const auto place = [&](int who) {
        const int l = lifeNow(who);
        if (l >= 0) lives_[size_t(l)].weight += 20;
        return who == kMe ? kMe : l >= 0 ? l : -2;
    };
    const int a = place(from), b = place(to);
    if (a != -2 && b != -2) blows_.push_back({int(now_ * 1000), a, b, thing, region, damage, wall});
}

void Film::died(int who, int by, int thing, bool head, bool wall) {
    if (!going_) return;
    const int ms = int(now_ * 1000), l = lifeNow(who), b = lifeNow(by);
    if (who == kMe) me_.until = ms;
    else if (l < 0) return;
    else {
        lives_[size_t(l)].until = ms;
        lives_[size_t(l)].weight += 50;
        now2_[size_t(who)] = -1;
    }
    if (b >= 0) lives_[size_t(b)].weight += 100;
    deaths_.push_back({ms, by == kMe ? kMe : b >= 0 ? b : -2, who == kMe ? kMe : l, thing, head, wall});
}

void Film::matters(int who) {
    if (const int l = lifeNow(who); l >= 0) lives_[size_t(l)].weight += 10;
}

void Film::spike(const Vec3& at, float yaw, bool mine, float since) {
    if (planted_) return;
    planted_ = true;
    myPlant_ = mine;
    plant_ = {int((now_ - double(since)) * 1000), 0, at, yaw * kDegrees, "A"};
}

int Film::seatOf(const std::vector<Who>& all, int who, double ms) {
    for (const Who& w : all)
        if (w.who == who && ms >= w.from - 20 && ms <= w.until + 20) return w.seat;
    return kNobody;
}

std::shared_ptr<const Match> Film::finish(bool won, const std::string& how) {
    if (!std::exchange(going_, false) || me_.samples.size() < 2) return nullptr;
    auto m = std::make_shared<Match>();
    m->map = map_;
    m->mode = "training";
    m->date = dateOf(dayOf(wallNow()));
    std::random_device random;
    for (int k = 0; k < 8; k++) m->id += "abcdefghijkmnpqrstuvwxyz23456789"[random() % 32];
    // the ones that fought, and then the ones that were there for longer
    std::vector<size_t> order;
    for (size_t i = 0; i < lives_.size(); i++)
        if (lives_[i].samples.size() > 1) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return std::pair(lives_[a].weight, lives_[a].samples.size()) > std::pair(lives_[b].weight, lives_[b].samples.size()); });
    if (order.size() > size_t(kMostSeats)) order.resize(size_t(kMostSeats));
    std::sort(order.begin(), order.end());
    for (int k = 0; k < kSeats; k++) m->fighters[size_t(k)] = {k < 5 ? 1 : 2, "-", "-", false};
    m->fighters[0] = {1, agent_.empty() ? "Jett" : agent_, "Me", true};
    Round r;
    r.attackers = plant_.ms >= 0 && planted_ ? (myPlant_ ? 1 : 2) : 1;
    r.length = int(now_ * 1000);
    r.winner = won ? 1 : 2;
    r.how = how;
    int seat = 1;
    std::map<std::string, int> names;
    const auto take = [&](Life& l, int as) {
        l.seat = as;
        slots[size_t(as)] = l.slot;
        for (Held& h : l.held) h.who = as, r.held.push_back(h);
        for (Health& h : l.health) h.who = as, r.health.push_back(h);
        whos.push_back({l.who, as, l.samples.front().ms, std::min(l.until, int(now_ * 1000))});
        r.tracks[size_t(as)] = std::move(l.samples);
    };
    slots.fill(-1);
    me_.who = kMe;
    take(me_, 0);
    for (const size_t i : order) {
        Life& l = lives_[i];
        Fighter& f = m->fighters[size_t(seat)];
        f.team = l.ally ? 1 : 2;
        f.agent = l.agent.empty() ? "-" : l.agent;
        const std::string name = l.ally ? "Teammate" : "Enemy";
        f.label = name + ' ' + std::to_string(++names[name]);
        take(l, seat++);
    }
    for (Life& l : lives_) l.samples.clear();
    const auto seatFor = [&](int place) { return place == kMe ? 0 : place < 0 ? -2 : lives_[size_t(place)].seat == kNobody ? -2 : lives_[size_t(place)].seat; };
    for (Shot s : shots_)
        if ((s.who = seatFor(s.who)) >= 0) r.shots.push_back(s);
    for (Blow b : blows_) {
        b.from = seatFor(b.from);
        b.to = seatFor(b.to);
        if (b.from >= 0 && b.to >= 0) r.blows.push_back(b);
    }
    for (Death d : deaths_) {
        d.victim = seatFor(d.victim);
        d.killer = d.killer == -2 ? kNobody : std::max(int(kNobody), seatFor(d.killer));
        if (d.victim >= 0) r.deaths.push_back(d);
    }
    if (planted_) r.plant = plant_, r.planted = true;
    for (const auto& t : r.tracks) m->samples += t.size();
    m->rounds.push_back(std::move(r));
    return m;
}

}
