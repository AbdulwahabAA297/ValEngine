// Watching a match: the time that runs, stops or jumps, whose eyes are borrowed, and the camera that flies. What is drawn and heard of it is in
// show_match.cpp; here there is no video, sound or window.
#pragma once
#include "trainer/match_check.h"
#include "game/spike/spike.h"
#include <optional>

namespace trainer {

class Viewer {
public:
    Viewer(Match match, std::string file);  // file: its name, without the folder
    Viewer(const Viewer&) = delete;
    const Match match;
    const std::string file;
    Playback play;

    static constexpr float kSpeeds[]{.1f, .25f, .5f, 1, 2, 4};
    static constexpr int kNormal = 3;
    static constexpr double kSkip = 5000;  // ms

    struct Input {
        float dt = 0, yaw = 0, pitch = 0;  // where the mouse looks, in radians
        float forward = 0, side = 0, up = 0;  // of the free camera, from -1 to 1
        bool fast = false;
        bool pause = false, back = false, on = false, slower = false, faster = false;
        bool nextSeat = false, previousSeat = false, free = false, nextRound = false, previousRound = false;
        int seat = kNobody;  // the one asked for
    };
    void update(const Input& in, const World& world);

    void open(int round);  // from its start
    void seek(double ms);
    void look(int seat);  // through the eyes of somebody
    void fly(const Vec3& eye, float yaw, float pitch);
    void show(const Moment& m, const World& world);  // a little before it, until it stops there by itself
    void again(const World& world) { if (moment) show(*moment, world); }

    double ms = 0;  // of the round
    int speed = kNormal;
    bool paused = false;
    int seat = 0;
    bool flies = false;
    Vec3 eye;  // of the free camera
    float yaw = 0, pitch = 0;  // the same
    std::optional<Moment> moment;  // being shown
    bool stopped = false;  // it got to the moment, and waits there
    bool seen = false;  // it got there at least once
    bool jumped = true;  // the time did not just go on: everything has to be put in its place again. Whoever draws it clears it
    float pace() const { return paused ? 0 : kSpeeds[speed]; }
    Vec3 eyeOf(int who) const;  // of the last place known, when it is dead
private:
    int nextAlive(int from, int way, bool sameTeam) const;
    float gone_ = 0;  // seconds since the one being looked through died
    double until_ = -1;  // where a moment stops
};

// The spike as the program knows it, taken to any moment of a round: it ticks, is defused and explodes as in the file.
class SpikeReplay {
public:
    void set(const Playback& play, double ms);  // from the start of the round
    void step(const Playback& play, double ms);  // one step of 1/128 s more, until there
    const Spike* spike() const { return spike_ ? &*spike_ : nullptr; }
private:
    void advance(const Playback& play, double ms);
    std::optional<Spike> spike_;
    double at_ = 0;
};

// A place near somebody from where nothing hides it, and looking at it.
struct Lookout { Vec3 eye; float yaw = 0, pitch = 0; };
Lookout lookout(const World& world, const Vec3& target, float away, float yaw);

// Agents have the name of the game in one place and the one of their file in another: only letters and digits count.
bool sameName(std::string_view a, std::string_view b);
std::string clockText(double ms);  // "1:07"

}
