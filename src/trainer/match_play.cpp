#include "trainer/match_play.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    constexpr float kRadians = 3.14159265f / 180;
    constexpr double kLate = 250;  // ms without news of somebody who is alive, at the ends of a track
}

float turned(float from, float to, float k) { return from + std::remainder(to - from, 360.f) * k; }

void Playback::open(int index) {
    round_ = std::clamp(index, 0, int(match_->rounds.size()) - 1);
    const Round& r = round();
    double first = 0, last = r.length;
    bool any = false;
    for (const auto& t : r.tracks)
        if (!t.empty()) {
            first = any ? std::min(first, double(t.front().ms)) : t.front().ms;
            any = true;
            if (r.length <= 0) last = std::max(last, double(t.back().ms));
        }
    first_ = std::max(first, kBefore);
    last_ = std::max(last, first_);
}

bool Playback::alive(int seat, double ms) const {
    const Round& r = round();
    bool is = !r.tracks[size_t(seat)].empty();
    for (const Death& d : r.deaths) {
        if (d.ms > ms) break;
        if (d.victim != seat) continue;
        is = false;
        for (const Mark& back : r.revives)
            if (back.who == seat && back.ms >= d.ms && back.ms <= ms) is = true;
    }
    return is;
}

const Death* Playback::lastDeath(int seat, double ms) const {
    const Death* last = nullptr;
    for (const Death& d : round().deaths)
        if (d.ms <= ms && d.victim == seat) last = &d;
    return last;
}

int Playback::living(int team, double ms) const {
    int n = 0;
    for (int k = 0; k < kSeats; k++) n += match_->fighters[size_t(k)].team == team && alive(k, ms);
    return n;
}

std::array<float, 2> Playback::life(int seat, double ms) const {
    std::array<float, 2> r{100, 0};
    for (const Health& h : round().health) {
        if (h.ms > ms) break;
        if (h.who == seat) r = {h.health, h.armour};
    }
    return r;
}

int Playback::holds(int seat, double ms) const {
    int r = kNothing;
    for (const Held& h : round().held) {
        if (h.ms > ms) break;
        if (h.who == seat) r = h.thing;
    }
    return r;
}

Seen Playback::at(int seat, double ms) const {
    Seen s;
    const auto& track = round().tracks[size_t(seat)];
    if (track.empty() || !alive(seat, ms)) return s;
    const size_t next = firstAfter(track, ms);
    // before the first place, or after the last one: somebody who left the match
    if (next == 0 && track.front().ms - ms > kLate) return s;
    if (next == track.size() && ms - track.back().ms > kLate) return s;
    const Sample& a = track[next ? next - 1 : 0];
    const Sample& b = track[std::min(next, track.size() - 1)];
    const float k = &a == &b || (b.flags & Leapt) ? 0.f : std::clamp(float((ms - a.ms) / (b.ms - a.ms)), 0.f, 1.f);
    s.there = true;
    s.feet = a.feet + (b.feet - a.feet) * k;
    s.yaw = turned(a.yaw, b.yaw, k) * kRadians;
    s.pitch = turned(a.pitch, b.pitch, k) * kRadians;
    s.height = a.height + (b.height - a.height) * k;
    s.scoped = a.flags & Scoped;
    s.inAir = a.flags & InAir;
    s.crouched = a.flags & Crouched;
    // the speed between the places around this one: two to each side, unless it leapt there
    size_t from = next ? next - 1 : 0, until = std::min(next, track.size() - 1);
    for (int n = 0; n < 1 && from > 0 && !(track[from].flags & Leapt); n++) from--;
    for (int n = 0; n < 1 && until + 1 < track.size() && !(track[until + 1].flags & Leapt); n++) until++;
    for (size_t i = from + 1; i <= until; i++)
        if (track[i].flags & Leapt) from = until;
    if (track[until].ms > track[from].ms) s.vel = (track[until].feet - track[from].feet) * (1000.f / float(track[until].ms - track[from].ms));
    s.thing = holds(seat, ms);
    const auto [health, armour] = life(seat, ms);
    s.health = health;
    s.armour = armour;
    return s;
}

SpikeNow Playback::spike(double ms) const {
    const Round& r = round();
    SpikeNow s;
    if (r.planted && ms >= r.plant.ms) {
        s.at = r.plant.at;
        s.state = SpikeNow::Planted;
        s.since = float(ms - r.plant.ms) / 1000;
        for (const Defuse& d : r.defuses) {
            if (d.ms > ms) break;
            if (d.what == Defuse::Done) return s.state = SpikeNow::Defused, s.who = d.who, s.since = float(ms - d.ms) / 1000, s;
            if (d.what == Defuse::Starts) s.who = d.who;
            else if (d.who == s.who) s.who = kNobody;
        }
        if (r.exploded >= 0 && ms >= r.exploded) return s.state = SpikeNow::Exploded, s.who = kNobody, s.since = float(ms - r.exploded) / 1000, s;
        if (s.who != kNobody && !alive(s.who, ms)) s.who = kNobody;
        return s;
    }
    int last = kNobody;
    for (const Mark& c : r.carries) {
        if (c.ms > ms) break;
        if (c.who != kNobody) {
            last = c.who;
            s.state = SpikeNow::Carried;
            s.who = c.who;
            continue;
        }
        s.state = SpikeNow::Dropped;
        s.who = kNobody;
        // it falls where whoever had it was
        const auto& t = last == kNobody ? r.tracks[0] : r.tracks[size_t(last)];
        if (last == kNobody || t.empty()) s.state = SpikeNow::Unknown;
        else {
            const size_t i = firstAfter(t, c.ms);
            s.at = t[i ? i - 1 : 0].feet;
        }
    }
    // four seconds on the key at most; one that was given up has no end in the file
    constexpr float kPlants = 4.2f;
    for (const Mark& p : r.plantings) {
        if (p.ms > ms) break;
        const float since = float(ms - p.ms) / 1000;
        if (since > kPlants || s.state != SpikeNow::Carried || s.who != p.who || holds(p.who, ms) != kSpikeThing) continue;
        s.state = SpikeNow::Planting;
        s.since = since;
    }
    return s;
}

}
