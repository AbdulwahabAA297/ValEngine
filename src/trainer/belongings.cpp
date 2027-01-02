#include "trainer/belongings.h"
#include <algorithm>

namespace trainer {

namespace {
    constexpr std::string_view kKeys = "CQEX";
    constexpr int kCalm = 320;  // ms from the last shot until the hand goes to the magazine
}

bool isPistol(int thing) { return thing >= thingOf("Classic") && thing <= thingOf("Sheriff"); }

void Belongings::work(const Playback& play, int seat, const Magazines& magazines) {
    round_ = play.index();
    seat_ = seat;
    steps_.clear();
    held_.clear();
    const Round& r = play.round();
    for (const Held& h : r.held)
        if (h.who == seat) held_.push_back(h);
    int end = r.length > 0 ? r.length : int(play.last());
    for (const Death& d : r.deaths)
        if (d.victim == seat) end = std::min(end, d.ms);
    for (int thing = 0; thing < 20; thing++) {
        const Magazine m = magazines(thing);
        if (m.size <= 0) continue;
        std::vector<int> shots;
        for (const Shot& s : r.shots)
            if (s.who == seat && s.thing == thing) shots.push_back(s.ms);
        // from when until when it was in the hands
        std::vector<std::pair<int, int>> spans;
        for (size_t i = 0; i < held_.size(); i++)
            if (held_[i].thing == thing) spans.push_back({held_[i].ms, i + 1 < held_.size() ? held_[i + 1].ms : end});
        if (spans.empty()) continue;
        const int need = int(m.reload * 1000) + kCalm;
        // the moments there was time for a reload after a shot: until the next one, or until another thing came to the hands
        const auto room = [&](int shot, int next) {
            for (const auto& [from, until] : spans) {
                const int a = std::max(shot + kCalm, from), b = std::min(next, until);
                if (b - a >= need - kCalm) return a;
            }
            return -1;
        };
        steps_.push_back({spans.front().first, thing, m.size, m.size});
        int bullets = m.size;
        for (size_t i = 0; i < shots.size(); i++) {
            bullets = std::max(0, bullets - 1);
            steps_.push_back({shots[i], thing, bullets, m.size});
            const int next = i + 1 < shots.size() ? shots[i + 1] : end;
            int at = room(shots[i], next);
            if (at < 0 && bullets == 0 && i + 1 < shots.size()) {
                // it shot again, so there was a reload, even if it does not fit
                steps_.push_back({std::min(shots[i] + kCalm / 2, next - 1), thing, 0, m.size, true});
                bullets = m.size;
                steps_.push_back({next - 1, thing, bullets, m.size});
            }
            if (at < 0) continue;
            // the shots until there is time again: with fewer bullets than that, it reloaded here
            int until = 0;
            for (size_t k = i + 1; k < shots.size(); k++) {
                until++;
                if (room(shots[k], k + 1 < shots.size() ? shots[k + 1] : end) >= 0) break;
            }
            if (until <= bullets && float(m.size - bullets) < .2f * float(m.size)) continue;
            steps_.push_back({at, thing, bullets, m.size, true});
            bullets = m.size;
            steps_.push_back({at + int(m.reload * 1000), thing, bullets, m.size});
        }
    }
    std::stable_sort(steps_.begin(), steps_.end(), [](const Step& a, const Step& b) { return a.ms < b.ms; });
}

Ammo Belongings::ammo(double ms) const {
    Ammo a;
    for (const Held& h : held_)
        if (h.ms <= ms) a.thing = h.thing;
    if (a.thing == kNothing && !held_.empty()) a.thing = held_.front().thing;
    if (!isGun(a.thing)) return a;
    const Step* last = nullptr;
    for (const Step& s : steps_) {
        if (s.thing != a.thing) continue;
        if (s.ms > ms) {
            if (!last) last = &s;
            break;
        }
        last = &s;
    }
    if (!last) return a;
    a.bullets = last->bullets;
    a.size = last->size;
    if (last->reloads && last->ms <= ms) a.reloading = float(ms - last->ms) / 1000;
    return a;
}

Belongings::Guns Belongings::guns(double ms) const {
    Guns g;
    // the last one of each kind until now, or the first one later
    const auto note = [&](int thing, bool already) {
        if (!isGun(thing)) return;
        int& place = isPistol(thing) ? g.pistol : g.rifle;
        if (already || place == kNothing) place = thing;
    };
    int now = kNothing;
    for (const Held& h : held_) {
        if (h.ms <= ms) now = h.thing;
        note(h.thing, h.ms <= ms);
    }
    if (g.pistol == kNothing) g.pistol = thingOf("Classic");
    g.inHand = isGun(now) ? isPistol(now) ? 1 : 0 : 2;
    return g;
}

Charges::Charges(const Match& match) {
    for (auto& m : most_) m = {1, 1, 1, 1};
    for (const Round& r : match.rounds) {
        std::array<std::array<int, 4>, kSeats> used{};
        for (const Cast& c : r.casts) used[size_t(c.who)][kKeys.find(c.key)]++;
        for (size_t k = 0; k < used.size(); k++)
            for (size_t j = 0; j < kSeats; j++)
                if (match.fighters[j].agent == match.fighters[k].agent)
                    for (size_t a = 0; a < 3; a++) most_[j][a] = std::max(most_[j][a], std::min(used[k][a], 4));
    }
}

std::array<Charges::One, 4> Charges::at(const Playback& play, int seat, double ms) const {
    std::array<One, 4> r;
    bool later = false;
    for (size_t a = 0; a < 4; a++) r[a] = {most_[size_t(seat)][a], most_[size_t(seat)][a], false};
    for (const Cast& c : play.round().casts) {
        if (c.who != seat) continue;
        One& o = r[kKeys.find(c.key)];
        if (c.ms <= ms) {
            o.left = std::max(0, o.left - 1);
            o.inUse = ms - c.ms < 900;
        } else if (c.key == 'X') later = true;
    }
    // nobody knows the points of an ultimate: it is ready when it is used later in the round
    if (!later) r[3].left = 0;
    return r;
}

}
