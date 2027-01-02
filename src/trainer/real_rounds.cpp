#include "trainer/real_rounds.h"
#include "game/weapons/weapon_stats.h"
#include "trainer/rest.h"
#include <algorithm>
#include <cmath>

namespace trainer {

int priceOf(int thing) {
    static const std::array<int, 20> all = [] {
        std::array<int, 20> r{};
        for (const WeaponInfo& w : catalog())
            if (const int k = thingOf(w.name); isGun(k)) r[size_t(k)] = w.price;
        return r;
    }();
    return isGun(thing) ? all[size_t(thing)] : 0;
}

int firstContact(const Round& r) {
    int first = r.planted ? r.plant.ms : 1 << 30;
    for (const Death& d : r.deaths)
        if (d.ms > 0) { first = std::min(first, d.ms); break; }
    return std::max(1000, first - 1500);
}

int RealRounds::count(bool attacks) const {
    return int(std::count_if(all_.begin(), all_.end(), [&](const RealTeam& t) { return t.attacks == attacks; }));
}

const RealPlace* RealRounds::plantNear(const Vec3& at) const {
    const RealPlace* best = nullptr;
    float least = 1e9f;
    for (const RealPlace& p : plants_)
        if (const float d = flatDistance(p.at, at) + std::fabs(p.at.z - at.z); d < least) least = d, best = &p;
    return best;
}

void RealRounds::add(const std::shared_ptr<const Match>& match) {
    const int me = match->me(), mine = me == kNobody ? 0 : match->fighters[size_t(me)].team;
    if (who_ == Strangers && me != kNobody) return;
    if (who_ == Met && me == kNobody) return;
    matches_++;
    for (const Round& r : match->rounds)
        if (r.planted) plants_.push_back({r.plant.at, r.plant.yaw * kDegree, r.plant.site});
    for (size_t k = 0; k < match->rounds.size(); k++) {
        const Round& r = match->rounds[k];
        Playback play(*match);
        play.open(int(k));
        for (const int team : {1, 2}) {
            RealTeam t{match, int(k), team, team == r.attackers, r.number == 1 || r.number == kHalf + 1, mine && team != mine, 0};
            int there = 0;
            for (int seat = 0; seat < kSeats; seat++) {
                if (match->fighters[size_t(seat)].team != team) continue;
                if (!play.at(seat, 200).there) continue;
                there++;
                int gun = 0;
                for (const Held& h : r.held)
                    if (h.who == seat && isGun(h.thing) && h.ms < 12000) gun = std::max(gun, priceOf(h.thing));
                const float armour = play.life(seat, 200)[1];
                t.worth += gun + (armour > 25 ? kHeavyShield : armour > 0 ? kLightShield : 0);
            }
            if (!there) continue;
            t.worth /= there;
            // what follows comes from everybody; who one plays against, only from those who were asked for
            if (who_ != Met || t.met) all_.push_back(t);

            const int contact = firstContact(r);
            if (t.attacks) {
                const auto lost = std::find_if(r.deaths.begin(), r.deaths.end(), [&](const Death& d) { return d.ms > 0 && match->fighters[size_t(d.victim)].team == team; });
                if (r.planted) {
                    for (int seat = 0; seat < kSeats; seat++)
                        if (const Seen s = play.at(seat, r.plant.ms + 9000); match->fighters[size_t(seat)].team == team && s.there && !s.inAir && flatDistance(s.feet, r.plant.at) < 3500) after_.push_back({s.feet, s.yaw, r.plant.site});
                }
                if (lost == r.deaths.end() || (r.planted && lost->ms > r.plant.ms)) continue;
                Vec3 middle;
                int n = 0;
                for (int seat = 0; seat < kSeats; seat++)
                    if (const Seen s = play.at(seat, lost->ms); match->fighters[size_t(seat)].team == team && s.there) middle = middle + s.feet, n++;
                const RealPlace* to = n ? plantNear(middle * (1.f / float(n))) : nullptr;
                const bool someLive = play.living(team, play.last()) > 0;
                if (r.planted) chose_[to && to->site != r.plant.site ? Change : r.plant.ms - lost->ms > 14000 ? Wait : GoOn]++;
                else chose_[someLive ? Save : GoOn]++;
            } else {
                for (int seat = 0; seat < kSeats; seat++) {
                    if (match->fighters[size_t(seat)].team != team) continue;
                    const Seen early = play.at(seat, std::min(12000, contact));
                    if (!early.there) continue;
                    const RealPlace* site = plantNear(early.feet);
                    if (!early.inAir && site && flatDistance(site->at, early.feet) < 4500) holds_.push_back({early.feet, early.yaw, site->site});
                    if (!r.planted) continue;
                    // he was far from where it was planted: did he come?
                    const Seen before = play.at(seat, contact), later = play.at(seat, r.plant.ms + 12000);
                    if (!before.there || !later.there || flatDistance(before.feet, r.plant.at) < 2800) continue;
                    came_[1]++;
                    came_[0] += flatDistance(later.feet, r.plant.at) < 2400;
                }
            }
        }
    }
}

const RealTeam* RealRounds::draw(bool attacks, bool pistol, int worth, std::mt19937& rng, const std::vector<Vec3>& avoid) {
    std::vector<size_t> good;
    for (const bool strict : {true, false}) {
        for (size_t k = 0; k < all_.size(); k++)
            if (all_[k].attacks == attacks && (!strict || all_[k].pistol == pistol) && std::find(last_.begin(), last_.end(), k) == last_.end()) good.push_back(k);
        if (good.size() >= 3) break;
        good.clear();
    }
    if (good.empty())
        for (size_t k = 0; k < all_.size(); k++)
            if (all_[k].attacks == attacks) good.push_back(k);
    if (good.empty()) return nullptr;
    const auto off = [&](size_t k) { return std::abs(all_[k].worth - worth); };
    std::stable_sort(good.begin(), good.end(), [&](size_t a, size_t b) { return off(a) < off(b); });
    size_t n = std::min<size_t>(3, good.size());
    while (n < good.size() && off(good[n]) < 700) n++;
    good.resize(n);
    size_t chosen = good[rng() % good.size()];
    if (!avoid.empty()) {
        float least = 1e9f;
        std::shuffle(good.begin(), good.end(), rng);
        for (size_t i = 0; i < std::min<size_t>(good.size(), 12); i++) {
            const RealTeam& t = all_[good[i]];
            Playback play(*t.match);
            play.open(t.round);
            float seconds = 0;
            for (int ms = 0; ms < play.last(); ms += 1000)
                for (int seat = 0; seat < kSeats; seat++)
                    if (t.match->fighters[size_t(seat)].team == t.team)
                        if (const Seen s = play.at(seat, ms); s.there)
                            for (const Vec3& p : avoid) seconds += flatDistance(p, s.feet) < 1500;
            if (seconds < least) least = seconds, chosen = good[i];
        }
    }
    last_.push_back(chosen);
    if (last_.size() > std::min<size_t>(10, size_t(count(attacks)) / 2)) last_.erase(last_.begin());
    return &all_[chosen];
}

std::array<float, RealRounds::kChoices> RealRounds::choices() const {
    // a few rounds of anybody, so that one round alone does not decide
    std::array<float, kChoices> r{6.f, 2, 1.5f, .5f};
    float all = 0;
    for (size_t k = 0; k < r.size(); k++) all += r[k] += float(chose_[k]);
    for (float& x : r) x /= all;
    return r;
}

float RealRounds::comes() const { return (7.f + float(came_[0])) / (10.f + float(came_[1])); }

std::vector<RealPlace> RealRounds::afterPlant(const Vec3& spike) const {
    std::vector<RealPlace> r;
    for (const RealPlace& p : after_)
        if (flatDistance(p.at, spike) < 2600) r.push_back(p);
    return r;
}

std::vector<RealPlace> RealRounds::defends(const Vec3& plant) const {
    std::vector<RealPlace> r;
    const RealPlace* site = plantNear(plant);
    for (const RealPlace& p : holds_)
        if (site && p.site == site->site && flatDistance(p.at, plant) < 4000) r.push_back(p);
    return r;
}

}
