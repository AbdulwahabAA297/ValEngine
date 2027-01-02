// A match at any of its moments: who is where, looks where and holds what, and what happened since the last look. Time goes forwards,
// backwards, slowly or not at all: everything is worked out again from the file, so going back is as exact as going on.
#pragma once
#include "trainer/match_file.h"
#include <array>

namespace trainer {

struct Seen {
    bool there = false;  // alive, and the file knows where
    Vec3 feet, vel;  // vel: uu/s
    float yaw = 0, pitch = 0;  // radians; pitch up is positive, as in the rest of the program
    float height = kStandingHeight;
    bool scoped = false, inAir = false, crouched = false;
    int thing = kNothing;
    float health = 100, armour = 0;
    float eye() const { return 135 + (height - kCrouchedHeight); }  // over the feet, as the one of the player
};

struct SpikeNow {
    enum State { Unknown, Carried, Dropped, Planting, Planted, Defused, Exploded } state = Unknown;
    int who = kNobody;  // who has it, plants it or is defusing it
    Vec3 at;  // dropped or planted
    float since = 0;  // seconds since that began, for Planting, Planted, Defused and Exploded
};

class Playback {
public:
    explicit Playback(const Match& match) : match_(&match) {}
    const Match& match() const { return *match_; }
    const Round& round() const { return match_->rounds[size_t(round_)]; }
    int index() const { return round_; }
    void open(int index);  // any number: the nearest round there is
    static constexpr double kBefore = -4000;  // where a round starts to be shown: a little before the barriers drop
    double first() const { return first_; }  // ms
    double last() const { return last_; }

    Seen at(int seat, double ms) const;
    bool alive(int seat, double ms) const;
    int living(int team, double ms) const;
    std::array<float, 2> life(int seat, double ms) const;  // health and armour
    int holds(int seat, double ms) const;  // a Thing; the last one known
    SpikeNow spike(double ms) const;
    const Death* lastDeath(int seat, double ms) const;  // of who is dead at that moment
    bool won(double ms) const { return round().winner && ms >= last_; }

    // What happened after one moment and until the other.
    template <class T, class Each> static void between(const std::vector<T>& events, double after, double until, Each each) {
        for (size_t i = firstAfter(events, after); i < events.size() && events[i].ms <= until; i++) each(events[i]);
    }
    template <class T> static size_t firstAfter(const std::vector<T>& events, double ms) {
        size_t a = 0, b = events.size();
        while (a < b) {
            const size_t m = (a + b) / 2;
            if (events[m].ms <= ms) a = m + 1;
            else b = m;
        }
        return a;
    }
private:
    const Match* match_;
    int round_ = 0;
    double first_ = 0, last_ = 0;
};

// The other way round the circle when it is shorter. Degrees.
float turned(float from, float to, float k);

}
