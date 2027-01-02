// The angles of a place: which one comes next, and how the crosshair was when each of them came into view. It only looks at where one is and aims.
#pragma once
#include "trainer/recorder.h"
#include "trainer/rest.h"
#include <optional>
#include <string>
#include <vector>

namespace trainer {

struct AnglePlace {
    std::string id, callout;
    Vec3 feet;
    bool crouched = false, bot = false;  // bot: somebody is there this time
    float head(const Recorder::Heads& h) const { return crouched ? h.crouched : h.standing; }
};

enum class Aimed { Before, After, Skipped };
inline constexpr const char* kAimedNames[]{"before", "after", "skipped"};

struct AngleTry {
    size_t which = 0;
    bool opened = false, done = false;
    double at = 0;  // seconds since the start, when it came into view
    float distance = 0, height = 0, side = 0, heightCm = 0;  // m, degrees from the head to the crosshair, cm: up and right are positive
    Aimed aimed = Aimed::Skipped;
    std::optional<float> late;  // ms
    bool good = false;
    Peek peek = Peek::None;
    int together = 1;  // how many came into view at the same moment
};

class AngleWatch {
public:
    static constexpr float kAim = 5;  // degrees from the head: aiming at it
    static constexpr float kHeight = 15, kSide = 5;  // cm and degrees: a good one
    static constexpr float kLate = 200;  // ms it may still come after
    Recorder::Heads heads;
    void start(std::vector<AnglePlace> places);
    void step(const World& world, const Recorder::Me& me, float dt);
    const std::vector<AnglePlace>& places() const { return places_; }
    const std::vector<AngleTry>& tries() const { return tries_; }
    bool allDone() const;
    bool done(size_t i) const { return tries_[i].done; }
    void skip(size_t i);  // one left it behind without ever seeing it
    std::optional<size_t> next() const;  // the first one that was not in view yet
    std::vector<size_t> takeDone();  // the ones that ended since the last time
    Vec3 head(size_t i) const { return places_[i].feet + Vec3{0, 0, places_[i].head(heads)}; }
private:
    void finish(size_t i);
    struct Open { bool clear = false; double since = -1, hidden = -1; Vec3 from; float speed = 0, out = 0; bool fast = false, up = false; };
    std::vector<AnglePlace> places_;
    std::vector<AngleTry> tries_;
    std::vector<Open> open_;
    std::vector<size_t> fresh_;
    double now_ = 0;
};

// Where there is no route: of the places where somebody could stand, the one that comes into view next if one goes on like this.
class NextAngle {
public:
    std::optional<size_t> step(const World& world, const Vec3& feet, float eye, const Vec3& vel, float yaw, const std::vector<Vec3>& heads, float dt);
    std::optional<size_t> now() const { return now_; }
private:
    std::optional<size_t> now_, wanted_;
    float since_ = 0, wait_ = 0;
    Vec3 way_;
};

}
