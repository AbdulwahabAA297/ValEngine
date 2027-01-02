#include "trainer/match_check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trainer {

namespace {
    constexpr float kDegrees = 180 / 3.14159265f;
    constexpr float kDefuseReach = 260;  // a little more than the game lets

    float flat(const Vec3& d) { return std::hypot(d.x, d.y); }

    // Somebody who has not moved for a fifth of a second before or after.
    bool still(const std::vector<Sample>& t, size_t i) {
        const Sample& s = t[i];
        if (s.flags & (InAir | Leapt)) return false;
        for (const int way : {-1, 1})
            for (size_t k = i; k + size_t(way) < t.size() && std::abs(t[k].ms - s.ms) < 200; k += size_t(way)) {
                const Vec3 d = t[k].feet - s.feet;
                if (flat(d) > 1 || std::fabs(d.z) > 1 || (t[k].flags & (InAir | Leapt))) return false;
            }
        return true;
    }

    // How far over what is under it: of everything under the body, what comes closest to the feet. 1000: nothing is there.
    float overFloor(const World& w, const Vec3& feet, float radius = 36) {
        float best = 1000;
        for (int k = 0; k < 17; k++) {
            const float r = k == 0 ? 0 : k < 9 ? radius : radius / 2, a = float(k) * 3.14159265f / 4;
            const Vec3 from = feet + Vec3{r * std::cos(a), r * std::sin(a), 40}, until = from - Vec3{0, 0, 240};
            const RayHit h = w.raycast(from, until, true);
            if (!h.found) continue;
            const float off = 240 * h.t - 40;
            if (std::fabs(off) < std::fabs(best)) best = off;
        }
        return best;
    }

    bool inWall(const World& w, const Vec3& feet) {
        const Vec3 middle = feet + Vec3{0, 0, 100};
        for (int k = 0; k < 8; k++) {
            const float a = float(k) * 3.14159265f / 4;
            if (w.raycast(middle, middle + Vec3{std::cos(a), std::sin(a), 0} * 30).found) return true;
        }
        return false;
    }

    float middleOf(std::vector<float>& v, float part) {
        if (v.empty()) return 0;
        const auto at = v.begin() + std::ptrdiff_t(float(v.size() - 1) * part);
        std::nth_element(v.begin(), at, v.end());
        return *at;
    }

    std::string percent(int part, int all) { return all ? std::to_string(int(100.f * float(part) / float(all) + .5f)) + "%" : "-"; }
}

Measures measure(const Match& match, const World& world, const std::atomic<bool>& stop) {
    Measures m;
    std::vector<float> floors, far;
    Playback play(match);
    for (int r = 0; r < int(match.rounds.size()); r++) {
        play.open(r);
        const Round& q = play.round();
        for (const auto& t : q.tracks)
            for (size_t i = 0; i < t.size(); i++) {
                if (stop) return m;
                // one in four is plenty, and the doors of the start of a round are not for this
                if (i % 4 == 0 && i + 4 < t.size()) {
                    bool leapt = false;
                    for (size_t k = i + 1; k <= i + 4; k++) leapt |= (t[k].flags & Leapt) != 0;
                    if (!leapt) {
                        const Vec3 up{0, 0, 110};
                        m.steps++;
                        const RayHit h = world.raycast(t[i].feet + up, t[i + 4].feet + up);
                        m.throughWalls += h.found && h.part < 0;
                    }
                }
                if (i % 32 != 0 || !still(t, i)) continue;
                const float over = overFloor(world, t[i].feet);
                m.standing++;
                m.onFloor += std::fabs(over) <= Measures::kFloor;
                m.inWalls += inWall(world, t[i].feet);
                floors.push_back(over);
                far.push_back(std::fabs(over));
            }
        for (const Death& d : q.deaths) {
            if (d.killer == kNobody || d.killer == d.victim || !isGun(d.thing)) continue;
            const Seen a = play.at(d.killer, d.ms), b = play.at(d.victim, d.ms - 20);
            if (!a.there || !b.there) continue;
            m.gunKills++;
            const Vec3 way = b.feet - a.feet;
            const float off = std::remainder(std::atan2(way.y, way.x) - a.yaw, 2 * 3.14159265f) * kDegrees;
            // the width of a body counts when it is close
            const float body = std::atan2(35.f, std::max(1.f, flat(way))) * kDegrees;
            m.aimed += std::fabs(off) <= std::max(Measures::kAim, body);
            if (d.wall) continue;
            m.lines++;
            const Vec3 eye = a.feet + Vec3{0, 0, a.eye()};
            bool sees = false;
            for (const float high : {b.height - 30, b.height * .6f, b.height * .25f})
                for (const float side : {0.f, 25.f, -25.f}) {
                    const float n = std::max(1.f, flat(way));
                    const Vec3 to = b.feet + Vec3{-way.y / n * side, way.x / n * side, high};
                    const RayHit h = world.raycast(eye, to);
                    sees |= !h.found || h.part >= 0;
                }
            m.clear += sees;
        }
        if (q.planted) {
            m.plants++;
            m.plantsOnFloor += std::fabs(overFloor(world, q.plant.at, 20)) <= 15;
            const Seen who = play.at(q.plant.who, q.plant.ms);
            m.plantsNear += who.there && flat(who.feet - q.plant.at) < 150 && std::fabs(who.feet.z - q.plant.at.z) < 60;
            for (const Defuse& d : q.defuses) {
                if (d.what != Defuse::Starts) continue;
                const Seen by = play.at(d.who, d.ms);
                m.defuses++;
                m.defusesNear += by.there && flat(by.feet - q.plant.at) < kDefuseReach;
            }
        }
    }
    m.floorMiddle = middleOf(floors, .5f);
    m.floorWorst = middleOf(far, .9f);
    m.done = true;
    return m;
}

std::vector<std::string> linesOf(const Measures& m) {
    char t[200];
    std::vector<std::string> r;
    const auto say = [&](const char* f, auto... v) {
        std::snprintf(t, sizeof t, f, v...);
        r.emplace_back(t);
    };
    say("Feet within 5 cm of the floor, standing still: %s (%d of %d)", percent(m.onFloor, m.standing).c_str(), m.onFloor, m.standing);
    say("Half of them are %+.1f cm from it, 9 in 10 no more than %.1f cm", double(m.floorMiddle), double(m.floorWorst));
    say("Standing inside a wall: %d of %d", m.inWalls, m.standing);
    say("Moves that go through a wall: %d of %d", m.throughWalls, m.steps);
    say("Aimed at the one they kill: %s (%d of %d)", percent(m.aimed, m.gunKills).c_str(), m.aimed, m.gunKills);
    say("No wall between them: %s (%d of %d)", percent(m.clear, m.lines).c_str(), m.clear, m.lines);
    say("Spikes on the floor: %d of %d, next to who planted: %d of %d", m.plantsOnFloor, m.plants, m.plantsNear, m.plants);
    say("Defuses next to the spike: %d of %d", m.defusesNear, m.defuses);
    return r;
}

std::vector<std::string> wrongIn(const Measures& m) {
    std::vector<std::string> r;
    const auto under = [](int part, int all, float wanted) { return all && float(part) < wanted * float(all); };
    if (under(m.onFloor, m.standing, .9f)) r.push_back("the feet are not on the floor");
    if (float(m.inWalls) > .02f * float(m.standing)) r.push_back("people stand inside walls");
    if (float(m.throughWalls) > .005f * float(m.steps)) r.push_back("people go through walls");
    if (under(m.aimed, m.gunKills, .9f)) r.push_back("the aim is not on who they kill");
    if (under(m.clear, m.lines, .9f)) r.push_back("there are walls between them");
    if (under(m.plantsOnFloor, m.plants, .9f) || under(m.plantsNear, m.plants, .9f)) r.push_back("the spike is not where it was planted");
    if (under(m.defusesNear, m.defuses, .8f)) r.push_back("the defuses are far from the spike");
    return r;
}

namespace {
    // The last instant in which who dies is still there, with the step of 1/128 s that whoever draws it is ahead.
    constexpr double kBeforeDeath = 9;
    struct Fight { int round = 0; const Death* death = nullptr; float away = 0; };

    // Everybody who was killed with a gun, seen and through no wall, by somebody who had been there for a while.
    std::vector<Fight> fights(const Match& match) {
        std::vector<Fight> r;
        Playback play(match);
        for (int i = 0; i < int(match.rounds.size()); i++) {
            play.open(i);
            for (const Death& d : play.round().deaths) {
                if (d.killer == kNobody || !isGun(d.thing) || d.wall || d.ms < 3000) continue;
                const Seen a = play.at(d.killer, d.ms), b = play.at(d.victim, d.ms - 20);
                if (!a.there || !b.there || !play.at(d.killer, d.ms - 2500).there) continue;
                r.push_back({i, &d, flat(b.feet - a.feet)});
            }
        }
        return r;
    }
}

std::vector<Moment> momentsOf(const Match& match) {
    std::vector<Moment> r;
    const int me = match.me();
    const auto label = [&](int seat) { return seat == me ? std::string("You") : match.fighters[size_t(seat)].label; };
    const auto does = [&](int seat, const char* what) { return label(seat) + " " + what + (seat == me ? "" : "s"); };
    std::vector<Fight> all = fights(match);
    std::stable_sort(all.begin(), all.end(), [](const Fight& a, const Fight& b) { return a.away < b.away; });
    std::vector<int> killers, rounds;
    const auto take = [&](size_t at) {
        const Fight f = all[at];
        all.erase(all.begin() + std::ptrdiff_t(at));
        killers.push_back(f.death->killer);
        rounds.push_back(f.round);
        return f;
    };
    // his own eyes in one fight: of his kills, the one from the middle distance
    Moment own;
    bool hasOwn = false;
    if (me != kNobody) {
        std::vector<size_t> mine;
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].death->killer == me) mine.push_back(i);
        if (!mine.empty()) {
            const Fight f = take(mine[mine.size() / 2]);
            own = {f.round, f.death->ms - kBeforeDeath, me, false, "Your own eyes", "Is this how it looked from your eyes: the place, the height and where the crosshair is?"};
            hasOwn = true;
        }
    }
    // five kills from near to far, each by somebody else when there are enough
    const size_t many = all.size();
    for (int k = 0; k < 5 && !all.empty(); k++) {
        const float wanted = many > 1 ? .08f + .21f * float(k) : 0;
        size_t best = 0;
        float least = 1e9f;
        for (size_t i = 0; i < all.size(); i++) {
            float off = std::fabs(float(i) / float(all.size()) - wanted);
            off += std::find(killers.begin(), killers.end(), all[i].death->killer) != killers.end() ? 1.f : 0.f;
            off += std::find(rounds.begin(), rounds.end(), all[i].round) != rounds.end() ? .5f : 0.f;
            if (off < least) least = off, best = i;
        }
        const Fight f = take(best);
        char far[16];
        std::snprintf(far, sizeof far, "%.0f m", double(f.away / 100));
        r.push_back({f.round, f.death->ms - kBeforeDeath, f.death->killer, false, does(f.death->killer, "kill") + " " + label(f.death->victim) + " from " + far,
            "Is the crosshair on the enemy, with no wall between them?"});
    }
    if (hasOwn) r.push_back(own);

    // stairs or a slope: the one that goes up the most in half a second with the feet on the floor; and a crouch that lasts
    Moment stairs, crouch, plant, defuse;
    float highest = 60;
    int longest = 400;
    for (int i = 0; i < int(match.rounds.size()); i++) {
        const Round& q = match.rounds[size_t(i)];
        for (int k = 0; k < kSeats; k++) {
            const auto& t = q.tracks[size_t(k)];
            size_t back = 0, began = 0;
            int walks = 0;  // places since the last one in the air
            for (size_t n = 1; n < t.size(); n++) {
                const Sample& s = t[n];
                if (s.flags & (InAir | Leapt)) {
                    walks = 0;
                    began = n;
                    continue;
                }
                walks++;
                while (s.ms - t[back].ms > 500) back++;
                const float up = s.feet.z - t[back].feet.z, along = flat(s.feet - t[back].feet);
                // steeper than that is a rope or a lift
                if (size_t(walks) > n - back && s.ms > 2000 && up > highest && along > up * 1.2f && along < 340) {
                    highest = up;
                    stairs = {i, double(s.ms - 150), k, true, label(k) + (k == me ? " go up" : " goes up"), "Are the feet on the stairs or the slope, not floating and not inside it?"};
                }
                if (!(s.flags & Crouched) || flat(s.feet - t[began].feet) > 15) began = n;
                else if (s.ms > 2000 && s.ms - t[began].ms > longest && s.ms - t[began].ms < 2500) {
                    longest = s.ms - t[began].ms;
                    crouch = {i, double(s.ms - 150), k, true, label(k) + (k == me ? " crouch" : " crouches"), "Is the body crouched, with the feet on the floor?"};
                }
            }
        }
        if (q.planted && (plant.title.empty() || q.plant.who == me))
            plant = {i, double(q.plant.ms + 300), q.plant.who, true, does(q.plant.who, "plant") + " on " + q.plant.site, "Is the spike on the floor, inside the site, next to who planted it?"};
        for (const Defuse& d : q.defuses)
            if (d.what == Defuse::Done || (defuse.title.empty() && d.what == Defuse::Stops))
                defuse = {i, double(d.ms - 200), d.who, true, does(d.who, "defuse"), "Is the one who defuses next to the spike?"};
    }
    for (const Moment& m : {stairs, crouch, plant, defuse})
        if (!m.title.empty()) r.push_back(m);
    // a match with no plants or few kills still gives all ten, while it has fights
    while (int(r.size()) < kMoments && !all.empty()) {
        const Fight f = take(all.size() / 2);
        r.push_back({f.round, f.death->ms - kBeforeDeath, f.death->killer, false, does(f.death->killer, "kill") + " " + label(f.death->victim),
            "Is the crosshair on the enemy, with no wall between them?"});
    }
    return r;
}

std::string reportOf(const Match& match, const std::string& file, const std::string& version, const std::vector<Moment>& moments, const std::vector<int>& said,
    const Measures& measures) {
    static constexpr const char* kWords[]{"-", "yes", "NO"};
    std::string r = "check 1\nmatch " + file + "\nmap " + match.map + "\nversion " + version + "\n\n";
    for (size_t i = 0; i < moments.size(); i++) {
        const Moment& m = moments[i];
        char t[64];
        std::snprintf(t, sizeof t, "%zu %s | round %d, %.1f s | ", i + 1, kWords[i < said.size() ? std::clamp(said[i], 0, 2) : 0], m.round + 1, m.ms / 1000);
        r += t + m.title + "\n";
    }
    r += "\n";
    if (!measures.done) return r + "# Measured by the program: not yet\n";
    r += "# Measured by the program\n";
    for (const std::string& l : linesOf(measures)) r += l + "\n";
    const std::vector<std::string> wrong = wrongIn(measures);
    r += wrong.empty() ? "All of it is as it should be.\n" : "";
    for (const std::string& w : wrong) r += "WRONG: " + w + "\n";
    return r;
}

std::vector<int> saidIn(std::string_view report, const std::vector<Moment>& moments) {
    std::vector<int> r(moments.size(), NotYet);
    for (size_t i = 0; i < moments.size(); i++) {
        const std::string start = "\n" + std::to_string(i + 1) + " ";
        const size_t at = report.find(start);
        if (at == report.npos) continue;
        const std::string_view line = report.substr(at + start.size(), report.find('\n', at + 1) - at - start.size());
        // another version may have chosen other moments
        if (!line.ends_with("| " + moments[i].title)) continue;
        r[i] = line.starts_with("yes ") ? Yes : line.starts_with("NO ") ? No : NotYet;
    }
    return r;
}

}
