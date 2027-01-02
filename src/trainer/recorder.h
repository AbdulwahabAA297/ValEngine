// What really happened in a round: who could see whom, where the crosshair was when somebody came into view, how fast the first bullet was and whether it was
// shot standing. It only watches, 128 times a second, and says nothing until the round is over. No video, sound or window.
#pragma once
#include "engine/physics/collision.h"
#include "game/weapons/weapon_stats.h"
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace trainer {

// The highest speed at which the first bullet of a weapon is as accurate as standing, in cm per second, from the numbers of the game.
float accurateSpeed(const WeaponStats& weapon, float maxSpeed = 675);

enum class Peek { None, Slice, Jiggle, Shoulder, Wide, Dash, Updraft, Held };
const char* peekName(Peek p);
enum class FightEnd { Open, Won, Lost, BrokeOff };
enum class Went { Left, Right, Other };
enum Mistake { NoMistake, DidNotClear, OpenToTwo, SamePeekTwice, ShotMoving, ClickedEarly, TooLow, TooHigh, WideOfIt, SlowFirstBullet, Reloading, Crouching, DashUnused, SkippedAngle, kMistakes };
const char* mistakeName(Mistake m);  // as in the results
const char* mistakeText(Mistake m);  // as it is told

// What did not happen, or could not be measured, is empty.
struct Fight {
    int who = -1, number = 0;
    double began = 0, ended = 0;  // seconds of the round
    Vec3 enemy, mine;  // feet, when he first came into view
    bool enemyCrouched = false;
    float distance = 0;  // m
    std::optional<float> height, side, heightCm;  // from his head to the crosshair when he came into view: degrees up and to the right, and cm
    std::optional<float> firstBullet;  // ms
    int bullets = 0, movingBullets = 0;
    std::optional<bool> moving;
    std::optional<float> speed, stop, aimOff, aimSpeed;  // stop: ms after becoming accurate, below 0 before it
    std::optional<Went> strafe;
    std::optional<bool> clickedEarly;
    FightEnd result = FightEnd::Open;
    int openTo = 0;
    bool didNotClear = false, samePeek = false, oneAtATime = false;
    Peek peek = Peek::None;
    int anglesOpen = 1;
    std::optional<float> seenBeforeShot, heSawFirst;  // ms
    bool backToCover = false;
    std::optional<bool> dashReady;
    int enemyGun = -1;
    std::optional<int> bodyShown;  // of 100
    std::optional<bool> crouched;
    bool crouchCost = false;
    std::optional<int> reloadBullets;
    enum Through { Nothing, Wall, Smoke } through = Nothing;
    std::vector<Mistake> mistakes() const;
};

// Of each bullet, for the graph of the error.
struct BulletError { double time = 0; float moving = 0, own = 0; bool fast = false; };  // degrees

struct RoundReport {
    std::vector<Fight> fights;
    double seconds = 0;
    int kills = 0, bullets = 0, movingBullets = 0, bursts = 0, burstsMoving = 0, head = 0, body = 0, leg = 0;
    std::vector<BulletError> errors;
    Mistake mistake() const;  // the one that came up most
};

class Recorder {
public:
    struct Me {
        Vec3 feet, vel;
        float eye = 175, height = 196, yaw = 0, pitch = 0;  // radians
        bool onGround = true, alive = true, reloading = false, dashing = false, updrafting = false;
        int bullets = 0;  // in the magazine
        std::optional<bool> dashReady;
        float accurate = 148;  // accurateSpeed of what is in the hands
        float fov = 103;  // degrees across the screen
        float scope = 1;  // how open the scope is, with a gun that has one
    };
    struct Enemy {
        Vec3 feet;
        float height = 196;
        bool alive = true;
        int gun = -1;
    };
    struct Heads { float standing = 155, crouched = 115; } heads;  // the middle of the head over the feet

    void start(std::vector<Vec3> places);  // a round. places: where somebody could stand, feet
    bool isGoing() const { return going_; }
    void step(const World& world, const Me& me, const std::vector<Enemy>& enemies, float dt);
    // own, moving: how far the bullet may go off by the gun itself and by moving, in degrees
    void shot(float own, float moving);
    void hit(int who, int region, bool killed, bool wall);  // my bullet. region: as in Hit
    void hurt(int who, const Vec3& from, const Vec3& dir, int region, bool killed);  // theirs
    void shotAtMe(int who);  // also the ones that miss
    void died(int who) { end(who, FightEnd::Won); }  // in another way, such as the knife
    RoundReport finish();
    const RoundReport& soFar() const { return report_; }
    double now() const { return now_; }
private:
    struct Seen { double time; Vec3 feet, vel; float yaw, pitch; bool dash, updraft; };
    struct Contact {
        bool mine = false, his = false;  // the line is clear from my eyes to him, and from his to me
        double mineSince = -1, hisSince = -1, last = -99;
        float leastAim = 180;  // degrees from the crosshair to his place, since that line is clear
        int fight = -1;
        std::deque<Vec3> path;  // his last steps
        Enemy now;
    };
    struct Live {  // what is still being measured of a fight
        double hisSince = -1, mineSince = -1, viewedAt = -1, lastBullet = -1, endedAt = -1, coveredAt = -1;
        bool viewed = false, hitMe = false, fought = false, coverDone = false, anglesDone = false;
        Vec3 from;  // where I was when he came into view
        float moved = 0, heMoved = 0, speed = 0, out = 0;
        bool dash = false, updraft = false;
        bool early = false;  // the first bullet came before standing: waits to know how long before
        double shotAt = -1;
        int nearby = 0, most = 0;  // enemies near, and how many had a clear line to me at once
    };
    struct Place { Vec3 head; bool open = false; double since = -99; };
    struct Shot { double time; Vec3 feet; float yaw; bool leftSight; };

    Vec3 eye() const { return me_.feet + Vec3{0, 0, me_.eye}; }
    float headOf(float height) const;
    Vec3 headAt(const Enemy& e) const { return e.feet + Vec3{0, 0, headOf(e.height)}; }
    bool clear(const World& w, const Vec3& from, const Vec3& feet, float height) const;
    float offAim(const Vec3& at) const;  // degrees from the crosshair
    bool onScreen(const Vec3& at) const;
    int begin(int who);
    void view(int fight, int who);
    void end(int who, FightEnd how);
    void settle(size_t k, bool now);
    std::vector<Contact> contacts_;
    std::vector<Live> live_;
    std::vector<Place> places_;
    std::deque<Seen> path_;
    std::vector<Shot> shots_;  // from where I shot, for the same peek twice
    RoundReport report_;
    Me me_;
    const World* world_ = nullptr;
    double now_ = 0, accurateSince_ = -1, lastShot_ = -99;
    size_t turn_ = 0;
    bool going_ = false;
};

}
