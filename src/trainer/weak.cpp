#include "trainer/weak.h"
#include "trainer/mind.h"
#include "trainer/rest.h"
#include <algorithm>
#include <cmath>

namespace trainer {

void MyMatches::add(const Match& m) {
    const int me = m.me();
    if (me == kNobody) return;
    matches++;
    const int team = m.fighters[size_t(me)].team;
    std::vector<std::pair<Vec3, std::string>> plants;
    for (const Round& r : m.rounds)
        if (r.planted) plants.push_back({r.plant.at, r.plant.site});
    const auto siteOf = [&](const Vec3& p) {
        std::string best;
        float least = 1e9f;
        for (const auto& [at, site] : plants)
            if (const float d = flatDistance(at, p); d < least) least = d, best = site;
        return best;
    };
    Playback play(m);
    for (size_t k = 0; k < m.rounds.size(); k++) {
        const Round& r = m.rounds[k];
        play.open(int(k));
        const bool attack = r.attackers == team, lost = r.winner && r.winner != team;
        SideRounds& s = rounds[m.map][attack];
        s.played++;
        s.lost += lost;
        const auto site = r.planted ? r.plant.site.find_first_of("ABC") == 0 ? r.plant.site[0] - 'A' : -1 : -1;
        if (site >= 0) sites[m.map][attack][size_t(site)].played++, sites[m.map][attack][size_t(site)].lost += lost;
        for (const Death& d : r.deaths) {
            if ((d.victim == me || d.killer == me) && d.victim != kNobody && d.killer != kNobody && d.victim != d.killer && d.ms >= 0) {
                const int other = d.victim == me ? d.killer : d.victim;
                const Seen mine = play.at(me, d.ms - 1), his = play.at(other, d.ms - 1);
                if (mine.there && his.there) fights.push_back({m.map, attack, d.killer == me, mine.feet, his.feet});
            }
            if (d.victim != me || d.killer == kNobody || d.killer == me || d.ms < 0) continue;
            s.died++;
            if (site >= 0) sites[m.map][attack][size_t(site)].died++;
            MyDeath q;
            q.match = m.id, q.map = m.map, q.date = m.date, q.round = r.number, q.attack = attack, q.lost = lost, q.ms = d.ms;
            const Seen mine = play.at(me, d.ms - 1), his = play.at(d.killer, d.ms);
            q.me = mine.feet, q.him = his.feet;
            q.away = flatDistance(q.me, q.him) / 100;
            q.site = siteOf(q.me);
            // where the crosshair was when it began: at the first bullet that hit me, or a moment before
            double began = d.ms - 250;
            for (const Blow& b : r.blows)
                if (b.to == me && b.from == d.killer && b.ms > d.ms - 1500 && b.ms <= d.ms) {
                    began = std::min(began, double(b.ms) - 60);
                    break;
                }
            const Seen then = play.at(me, began), him = play.at(d.killer, began);
            if (then.there && him.there) {
                const Off o = offFrom(then.feet + Vec3{0, 0, then.eye()}, then.yaw, then.pitch, him.feet + Vec3{0, 0, kHeadCrouched + (him.height - kCrouchedHeight)});
                q.side = -o.side;
                if (std::fabs(o.side) < 25) q.height = -o.height;
            }
            int last = -9999;
            for (const Shot& x : r.shots) {
                if (x.who != me || !isGun(x.thing) || x.ms > d.ms) continue;
                if (x.ms > d.ms - 2000 && x.ms - last > 200) {
                    // the first bullet of each burst of that fight
                    const Seen at = play.at(me, x.ms);
                    q.shot = true;
                    q.moving |= std::hypot(at.vel.x, at.vel.y) > 150;
                }
                last = x.ms;
            }
            deaths.push_back(std::move(q));
        }
    }
}

std::vector<Weak> weakPlaces(const MyMatches& all) {
    constexpr float kTogether = 950;
    std::vector<const MyDeath*> left;
    for (const MyDeath& d : all.deaths) left.push_back(&d);
    std::stable_sort(left.begin(), left.end(), [](const MyDeath* a, const MyDeath* b) { return a->date > b->date; });
    std::vector<Weak> r;
    while (!left.empty()) {
        // the place with the most of them around it
        const MyDeath* middle = left.front();
        size_t most = 0;
        for (const MyDeath* c : left) {
            const size_t n = size_t(std::count_if(left.begin(), left.end(), [&](const MyDeath* d) { return d->map == c->map && d->attack == c->attack && flatDistance(d->me, c->me) < kTogether && std::fabs(d->me.z - c->me.z) < 300; }));
            if (n > most) most = n, middle = c;
        }
        Weak w;
        w.map = middle->map, w.attack = middle->attack, w.site = middle->site;
        std::vector<const MyDeath*> others;
        Vec3 sum;
        for (const MyDeath* d : left) {
            if (d->map != middle->map || d->attack != middle->attack || flatDistance(d->me, middle->me) >= kTogether || std::fabs(d->me.z - middle->me.z) >= 300) {
                others.push_back(d);
                continue;
            }
            w.deaths.push_back(d);
            sum = sum + d->me;
            w.lost += d->lost;
            if (d->height) w.low += *d->height < -1.2f, w.high += *d->height > 1.2f;
            if (d->side) w.wide += std::fabs(*d->side) > 8 && std::fabs(*d->side) <= 60, w.behind += std::fabs(*d->side) > 60;
            w.moving += d->moving;
        }
        w.at = sum * (1.f / float(w.deaths.size()));
        r.push_back(std::move(w));
        left = std::move(others);
    }
    std::stable_sort(r.begin(), r.end(), [](const Weak& a, const Weak& b) { return a.cost() > b.cost(); });
    return r;
}

Route routeOf(const Weak& w) {
    Route r;
    r.title = "Where you die";
    r.map = w.map;
    r.site = w.site;
    r.side = w.attack ? "attack" : "defense";
    r.source = "drill";
    r.advice.goal = "These are the angles you died to, " + std::to_string(w.deaths.size()) + " of them";
    r.advice.todo = {"Crosshair on the head before you step out", "One angle at a time"};
    r.advice.avoid = w.low * 2 > int(w.deaths.size()) ? "Your crosshair was too low in " + std::to_string(w.low) + " of them" : w.behind * 2 > int(w.deaths.size()) ? "You were looking another way in " + std::to_string(w.behind) + " of them" : "Opening two of them at once";
    for (const MyDeath* d : w.deaths) {
        if (r.angles.size() >= 10) break;
        // the same enemy place only once
        if (std::any_of(r.angles.begin(), r.angles.end(), [&](const Angle& a) { return flatDistance(a.enemy, d->him) < 200; })) continue;
        Angle a;
        a.id = d->match.substr(0, 12) + "r" + std::to_string(d->round);
        a.stand = d->me;
        a.enemy = d->him;
        a.chance = 65;
        const int same = int(std::count_if(w.deaths.begin(), w.deaths.end(), [&](const MyDeath* q) { return flatDistance(q->him, d->him) < 200; }));
        a.why = same > 1 ? "You died to somebody here " + std::to_string(same) + " times" : "You died to this one in round " + std::to_string(d->round) + (d->date.size() >= 10 ? " on " + d->date.substr(0, 10) : "");
        if (d->height && std::fabs(*d->height) > 1.2f) a.why += *d->height < 0 ? ", with the crosshair too low" : ", with the crosshair too high";
        r.angles.push_back(std::move(a));
    }
    // the nearest one first, from where the first one is
    for (size_t k = 1; k < r.angles.size(); k++) {
        const auto next = std::min_element(r.angles.begin() + std::ptrdiff_t(k), r.angles.end(), [&](const Angle& a, const Angle& b) { return flatDistance(a.stand, r.angles[k - 1].stand) < flatDistance(b.stand, r.angles[k - 1].stand); });
        std::iter_swap(r.angles.begin() + std::ptrdiff_t(k), next);
    }
    return r;
}

Hold holdOf(const Weak& w) {
    Hold h;
    h.id = "mine";
    h.title = "Where you die";
    h.site = w.site;
    h.side = "defense";
    h.source = "sightline";
    // where I stood in the one that is nearest to the middle of them
    const MyDeath* best = w.deaths.front();
    for (const MyDeath* d : w.deaths)
        if (flatDistance(d->me, w.at) < flatDistance(best->me, w.at)) best = d;
    h.stand = best->me;
    h.yaw = yawTo(best->me, best->him) / kDegree;
    for (const MyDeath* d : w.deaths)
        if (h.watch.size() < 5 && std::none_of(h.watch.begin(), h.watch.end(), [&](const Vec3& p) { return flatDistance(p, d->him) < 250; })) h.watch.push_back(d->him);
    h.why = "You died here " + std::to_string(w.deaths.size()) + " times. They come from where they came.";
    return h;
}

std::vector<MyHabit> habitsOf(const MyMatches& all) {
    MyHabit low{"too_low", "The crosshair was too low"}, high{"too_high", "The crosshair was too high"}, wide{"did_not_clear", "You were looking at another place"}, moving{"shot_moving", "You shot while you were moving"};
    for (const MyDeath& d : all.deaths) {
        if (d.height) low.of++, high.of++, low.times += *d.height < -1.2f, high.times += *d.height > 1.2f;
        if (d.side) wide.of++, wide.times += std::fabs(*d.side) > 8;
        if (d.shot) moving.of++, moving.times += d.moving;
    }
    std::vector<MyHabit> r{low, high, wide, moving};
    std::stable_sort(r.begin(), r.end(), [](const MyHabit& a, const MyHabit& b) { return a.share() > b.share(); });
    return r;
}

}
