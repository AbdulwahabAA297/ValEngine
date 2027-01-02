// A song that is only heard: finding its beat while it goes on, and knowing it the next time.
#include "trainer/live_song.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace trainer;

namespace {
    int failures = 0;
    void check(bool ok, const std::string& what) {
        if (ok) return;
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }

    constexpr double kFirstBeat = .8;
    // Drums on each beat, a stronger one every four, some beats without any, and notes in between.
    SoundTrack aSong(double bpm, double lasts) {
        SoundTrack s;
        s.rate = LiveSong::kRate;
        s.middle.resize(size_t(lasts * s.rate));
        s.side.resize(s.middle.size());
        unsigned random = 5;
        const double beat = 60 / bpm;
        for (size_t i = 0; i < s.middle.size(); i++) {
            const double t = double(i) / s.rate, b = (t - kFirstBeat) / beat;
            random = random * 1103515245 + 12345;
            const double noise = double(random >> 16) / 32768 - 1;
            double v = noise * .004;
            if (b >= 0) {
                const long long n = (long long)(std::floor(b));
                const double in = (b - double(n)) * beat;
                const bool rests = n % 16 == 13 || n % 32 == 22;
                if (!rests) v += (n % 4 ? .35 : .55) * std::sin(6.2832 * (n % 4 == 2 ? 180 : 62) * in) * std::exp(-in * 20) + .14 * noise * std::exp(-in * 55);
                // an extra one between two beats, in some places
                if (const double half = in - beat / 2; half > 0 && (n * 7) % 11 == 3) v += .3 * std::sin(6.2832 * 240 * half) * std::exp(-half * 25) + .1 * noise * std::exp(-half * 50);
            }
            s.middle[i] = float(v);
        }
        return s;
    }

    // Plays it in pieces of a tenth of a second, as it is heard; off: how wrong the player is about where it is.
    struct Heard { std::vector<Orb> orbs; double firstAt = -1; std::optional<SoundTrack> whole; bool lined = false; double start = 0; };
    Heard play(const SoundTrack& s, std::optional<LiveSong::Known> known, double off) {
        LiveSong live;
        constexpr double kClock = 1000;  // when the song really began
        live.begins(kClock - off, known, 3);
        Heard r;
        const size_t each = LiveSong::kRate / 10;
        for (size_t at = 0; at + each <= s.middle.size(); at += each) {
            const double clock = kClock + double(at + each) / s.rate;
            live.hears(&s.middle[at], &s.side[at], each, clock);
            if (live.wantsLook(clock)) {
                double from = 0;
                const SoundTrack p = live.piece(from);
                live.looked(listenToSong(p, {}), from);
            }
            for (Orb o : live.orbs(live.time(clock) + 1.2)) {
                if (r.firstAt < 0) r.firstAt = clock - kClock;
                // in the time of the real song
                o.time = o.time - live.time(clock) + (clock - kClock);
                r.orbs.push_back(o);
            }
        }
        r.whole = live.whole();
        r.lined = live.ready();
        return r;
    }

    void firstTime() {
        for (const double bpm : {92., 128., 174.}) {
            const SoundTrack s = aSong(bpm, 60);
            const Heard h = play(s, {}, 0);
            check(h.firstAt > 0 && h.firstAt < 9, "the orbs come after a few seconds: " + std::to_string(h.firstAt));
            int good = 0;
            double before = -1;
            bool inOrder = true;
            for (const Orb& o : h.orbs) {
                const double beat = 60 / bpm;
                good += std::fabs(std::remainder(o.time - kFirstBeat, beat)) < .08;
                inOrder &= o.time > before + .2;
                before = o.time;
            }
            check(inOrder && h.orbs.size() > 50, "one after the other: " + std::to_string(h.orbs.size()));
            check(good * 100 >= int(h.orbs.size()) * 85, "on the beat of " + std::to_string(int(bpm)) + ": " + std::to_string(good) + " of " + std::to_string(h.orbs.size()));
            check(h.whole && std::fabs(double(h.whole->middle.size()) / LiveSong::kRate - 60) < .3, "and all of it was heard");
        }
    }

    void nextTime() {
        const SoundTrack s = aSong(128, 70);
        const AutoMap all = listenToSong(s, {});
        LiveSong::Known known{all.orbs, 70}, back;
        std::string title, e;
        check(all.orbs.size() > 60, "the whole song");
        check(readSong(title, back, songText("Somebody - A song", known), e) && title == "Somebody - A song" && back.orbs.size() == known.orbs.size(), "it can be kept: " + e);
        check(!readSong(title, back, "song 1\ntitle a\ntap 1 .5 .5\nend 4\n", e), "half of one is refused");
        for (const double off : {0., .35, -.6}) {
            const Heard h = play(s, known, off);
            int good = 0, late = 0;
            for (const Orb& o : h.orbs) {
                if (o.time < 8) continue;
                late++;
                good += std::any_of(all.orbs.begin(), all.orbs.end(), [&](const Orb& q) { return std::fabs(q.time - o.time) < .05; });
            }
            check(h.lined && late > 50 && good * 100 >= late * 92, "the same hits as before, with the player " + std::to_string(off) + " s wrong: " + std::to_string(good) + " of " + std::to_string(late));
        }
        std::vector<double> a, b;
        for (int k = 0; k < 30; k++) a.push_back(k * .5 + (k % 7) * .06), b.push_back(a.back() + .4);
        const auto d = lineUp(a, b, 2);
        check(d && std::fabs(*d - .4) < .01, "how much later");
        check(!lineUp(a, {1, 2, 3}, 2), "three are not enough");
    }
}

int main() {
    firstTime();
    nextTime();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures != 0;
}
