#include "trainer/live_song.h"
#include "trainer/words.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>

namespace trainer {

std::optional<double> lineUp(const std::vector<double>& saved, const std::vector<double>& live, double reach, double likely) {
    constexpr double kBin = .01, kClose = .025;
    if (live.size() < 5) return {};
    std::map<int, int> bins;
    for (const double l : live)
        for (auto s = std::lower_bound(saved.begin(), saved.end(), l - reach); s != saved.end() && *s <= l + reach; ++s) bins[int(std::lround((l - *s) / kBin))]++;
    const auto fits = [&](double d) {
        int n = 0;
        for (const double l : live) {
            const auto s = std::lower_bound(saved.begin(), saved.end(), l - d - kClose);
            n += s != saved.end() && *s <= l - d + kClose;
        }
        return n;
    };
    double best = 0, most = -1e9;
    int count = 0;
    for (const auto& [bin, n] : bins) {
        if (n < 2) continue;
        const double d = bin * kBin;
        const int here = fits(d);
        // the player says more or less where it is: a far one has to be clearly better
        if (const double worth = here - std::fabs(d - likely) * .12 * double(live.size()); worth > most) most = worth, best = d, count = here;
    }
    if (count < 5 || count * 20 < int(live.size()) * 11) return {};
    // in the middle of the ones that fit
    double sum = 0;
    int n = 0;
    for (const double l : live) {
        const auto s = std::lower_bound(saved.begin(), saved.end(), l - best - kClose);
        if (s != saved.end() && *s <= l - best + kClose) sum += l - *s, n++;
    }
    return n ? sum / n : best;
}

void LiveSong::begins(double at, std::optional<Known> known, unsigned seed) {
    *this = {};
    going_ = true;
    start_ = at;
    known_ = std::move(known);
    rng_.seed(seed);
    sound_.rate = kRate;
    heardFrom_ = 0;
}

void LiveSong::hears(const float* middle, const float* side, size_t count, double until) {
    if (!going_ || !count) return;
    const double from = time(until) - double(count) / kRate;
    if (sound_.middle.empty()) heardFrom_ = from, lookedAt_ = until;
    else {
        // when nothing sounds, nothing comes
        const double end = heardFrom_ + double(sound_.middle.size()) / kRate, gap = from - end;
        if (gap > .05 && gap < 600) {
            const size_t more = size_t(gap * kRate);
            sound_.middle.resize(sound_.middle.size() + more), sound_.side.resize(sound_.side.size() + more);
        }
    }
    sound_.middle.insert(sound_.middle.end(), middle, middle + count);
    sound_.side.insert(sound_.side.end(), side, side + count);
    // ten minutes are enough of any song
    constexpr size_t kMost = size_t(kRate) * 600;
    if (sound_.middle.size() > kMost) {
        const size_t less = sound_.middle.size() - kMost;
        sound_.middle.erase(sound_.middle.begin(), sound_.middle.begin() + std::ptrdiff_t(less)), sound_.side.erase(sound_.side.begin(), sound_.side.begin() + std::ptrdiff_t(less));
        heardFrom_ += double(less) / kRate;
    }
}

bool LiveSong::wantsLook(double clock) const {
    const double heard = double(sound_.middle.size()) / kRate;
    return going_ && heard >= (known_ ? 4 : kFirst) && clock - lookedAt_ >= kEach;
}

SoundTrack LiveSong::piece(double& from) {
    const size_t n = std::min(sound_.middle.size(), size_t(kPiece * kRate));
    const size_t at = sound_.middle.size() - n;
    SoundTrack s;
    s.rate = kRate;
    s.middle.assign(sound_.middle.begin() + std::ptrdiff_t(at), sound_.middle.end());
    s.side.assign(sound_.side.begin() + std::ptrdiff_t(at), sound_.side.end());
    from = heardFrom_ + double(at) / kRate;
    lookedAt_ = start_ + from + double(n) / kRate;
    return s;
}

void LiveSong::adopt(double bpm, double beat) { bpm_ = bpm, beat_ = beat, otherBpm_ = 0; }

void LiveSong::looked(const AutoMap& m, double from) {
    if (!going_) return;
    if (known_) {
        std::vector<double> saved, live;
        for (const Orb& o : known_->orbs) saved.push_back(o.time);
        for (const Orb& o : m.orbs) live.push_back(from + o.time);
        // a song with the same beat all the time fits in several ways: with more of it heard, only the right one is left
        const bool sure = looks_++ > 7;
        if (const auto d = lineUp(saved, live, sure ? .25 : 2, sure ? 0 : -moved_)) {
            // the song is that much behind what the player said
            const double by = sure ? *d * .5 : *d;
            start_ += by, heardFrom_ -= by, moved_ += by;
            lined_ = true;
        }
    }
    if (m.bpm <= 0) return;
    const double beat = from + m.firstBeat, now = heardFrom_ + double(sound_.middle.size()) / kRate;
    const auto same = [&](double bpm, double at) {
        if (bpm <= 0 || std::fabs(bpm - m.bpm) > bpm * .015) return false;
        const double period = 60 / m.bpm, a = std::remainder(now - at, 60 / bpm), b = std::remainder(now - beat, period);
        return std::fabs(std::remainder(a - b, period)) < .07;
    };
    if (bpm_ <= 0 || same(bpm_, beat_)) return adopt(m.bpm, beat);
    // another beat has to be found twice before it is believed
    if (same(otherBpm_, otherBeat_)) return adopt(m.bpm, beat);
    otherBpm_ = m.bpm, otherBeat_ = beat;
}

Orb LiveSong::next(double time) {
    Orb o;
    o.time = time;
    // a hand away from the one before, and inside
    std::uniform_real_distribution<float> turn(0, 6.2831853f), far_(.13f, .3f);
    for (int k = 0; k < 20; k++) {
        const float a = turn(rng_), d = far_(rng_), x = x_ + std::cos(a) * d * .7f, y = y_ + std::sin(a) * d;
        if (x < .14f || x > .86f || y < .2f || y > .8f) continue;
        x_ = x, y_ = y;
        break;
    }
    o.x = x_, o.y = y_;
    return o;
}

std::vector<Orb> LiveSong::orbs(double until) {
    std::vector<Orb> r;
    if (!going_ || until <= given_) return r;
    if (known_ && lined_) {
        for (const Orb& o : known_->orbs)
            if (o.time > given_ && o.time <= until) r.push_back(o);
        given_ = until;
        return r;
    }
    if (bpm_ <= 0) return given_ = until, r;
    double slot = 60 / bpm_;
    while (slot < .42) slot *= 2;
    while (slot >= .84) slot /= 2;
    const double first = std::max(given_, -1e6);
    for (double t = beat_ + std::ceil((first - beat_) / slot + .35) * slot; t <= until; t += slot) {
        if (t <= given_) continue;
        r.push_back(next(t));
        given_ = t;
    }
    return r;
}

std::optional<SoundTrack> LiveSong::whole() const {
    const double heard = double(sound_.middle.size()) / kRate;
    if (known_ || heardFrom_ > 4 || heardFrom_ < -2 || heard < 45) return {};
    SoundTrack s = sound_;
    // from the very beginning, so that its times are the ones of the song
    if (heardFrom_ < 0) {
        const auto less = std::ptrdiff_t(-heardFrom_ * kRate);
        s.middle.erase(s.middle.begin(), s.middle.begin() + less), s.side.erase(s.side.begin(), s.side.begin() + less);
        return s;
    }
    const size_t before = size_t(heardFrom_ * kRate);
    s.middle.insert(s.middle.begin(), before, 0.f), s.side.insert(s.side.begin(), before, 0.f);
    return s;
}

std::string songText(const std::string& title, const LiveSong::Known& k) {
    std::ostringstream t;
    t << "song 1\ntitle " << title << "\nlasts " << k.lasts << '\n';
    t << std::fixed;
    for (const Orb& o : k.orbs) {
        t.precision(3);
        t << (o.type == OrbType::Hold ? "hold " : "tap ") << o.time << ' ' << o.x << ' ' << o.y;
        if (o.type == OrbType::Hold) t << ' ' << o.hold;
        t << '\n';
    }
    t << "end " << k.orbs.size() << '\n';
    return t.str();
}

bool readSong(std::string& title, LiveSong::Known& into, std::string_view text, std::string& error) {
    LiveSong::Known k;
    std::string name;
    long long ended = -1;
    error.clear();
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "song");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        Words w(l);
        const std::string what = w.word();
        if (what == "title") name = w.rest();
        else if (what == "lasts") k.lasts = w.number<double>();
        else if (what == "end") ended = w.number<long long>();
        else if (what == "tap" || what == "hold") {
            Orb o;
            o.type = what == "hold" ? OrbType::Hold : OrbType::Tap;
            o.time = w.number<double>(), o.x = std::clamp(w.number<float>(), 0.f, 1.f), o.y = std::clamp(w.number<float>(), 0.f, 1.f);
            if (o.type == OrbType::Hold) o.hold = std::clamp(w.number<float>(), 100.f, 10000.f);
            if (k.orbs.size() >= 6000) return fail("it has too many");
            k.orbs.push_back(o);
        }
        return w.good() || fail("a value is missing or is not a number");
    });
    if (!error.empty()) return false;
    if (ended != (long long)(k.orbs.size()) || k.orbs.empty()) return error = "the file is not whole", false;
    std::sort(k.orbs.begin(), k.orbs.end(), [](const Orb& a, const Orb& b) { return a.time < b.time; });
    into = std::move(k);
    title = name;
    return true;
}

}
