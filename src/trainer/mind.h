// The head of an enemy, or of a teammate, that plays like a real person: it sees only what is in front of its eyes, hears steps and shots, is told things by its
// team a moment later, and keeps them in mind for a while. Nobody tells it where somebody is. How fast and how well it shoots, how it strafes and what it does
// next comes from one Person of habits.h.
#pragma once
#include "game/drills/walker.h"
#include "game/maps/ways.h"
#include "trainer/habits.h"
#include "trainer/rest.h"
#include <optional>

namespace trainer {

inline constexpr float kHeadStanding = 155, kHeadCrouched = 115;  // the middle of the head over the feet

// Anybody in a fight, the player too.
struct Actor {
    int team = 0;
    bool alive = false;
    Vec3 feet, vel;
    float height = kStandingHeight, yaw = 0, pitch = 0;  // radians
    int thing = 13;
    float eye() const { return 135 + (height - kCrouchedHeight); }
    Vec3 eyes() const { return feet + Vec3{0, 0, eye()}; }
    Vec3 head() const { return feet + Vec3{0, 0, kHeadCrouched + (height - kCrouchedHeight)}; }
    Vec3 chest() const { return feet + Vec3{0, 0, height * .62f}; }
};

struct Noise {
    enum Kind { Steps, Shot, Spike, Utility } kind = Steps;
    Vec3 at;
    int who = 0;
    float reach = 2200;  // cm
};

// What everybody shares: the place, who is there and what can be seen from where. clear: bit 1, his head; bit 2, his chest.
struct Scene {
    const World* world = nullptr;
    const Ways* ways = nullptr;
    std::vector<Actor> actors;
    std::vector<unsigned char> clear;  // of each pair: from * actors + to
    std::vector<Noise> noises;  // of this step
    double now = 0;
    int clearTo(int from, int to) const { return clear[size_t(from) * actors.size() + size_t(to)]; }
    bool enemies(int a, int b) const { return actors[size_t(a)].team != actors[size_t(b)].team; }
};

// What it is there for, when nothing happens.
struct Goal {
    enum Kind { Hold, Go, Hunt, Spike } kind = Hold;  // Hunt: goes around looking for somebody; Spike: goes there to plant it or to defuse it
    Vec3 at;
    float yaw = 0;  // where it looks when it is there
    std::vector<Vec3> watch;  // heads of who could come: it looks from one to the other
    bool crouched = false, walks = false;
    float leash = 1400;  // cm it goes away from there for somebody, in Hold and Go
    bool stays = false;  // it never leaves its place
    std::vector<Vec3> path;  // the way to go there; empty: the shortest one
    float starts = 0;  // seconds until it goes
    std::optional<Vec3> opens;  // it hides at its place, and comes out to here every so often, or when it heard somebody near
    float hides = 4, shows = 1.4f;  // seconds, more or less
};

class Mind {
public:
    Mind(Person person, unsigned seed) : person_(std::move(person)), rng_(seed) {}
    Goal goal;
    bool sniper = false;
    float blind = 0;  // seconds it sees nothing: a flash

    struct Contact {
        bool seen = false;  // now
        float since = 0;  // seconds it has been seen
        Vec3 at, vel;
        double known = -1e9;  // when it was last known where it was
        float off = 0;  // cm it could be away from there
        int parts = 0;  // what of him can be seen
    };
    // What it wants to do in this step. The one who has the body does it.
    struct Does {
        Command moves;
        float yaw = 0, pitch = 0;
        bool shoots = false, scopes = false, reloads = false;
        bool uses = false;  // it is at the spike, with its hands on it
        Vec3 dir;  // of the bullet, when it shoots
        int at = -1;
    };
    // gun: the numbers of what is in its hands
    Does think(const Scene& scene, int me, const Bot& body, const WeaponStats& gun, float dt);

    void told(int who, const Vec3& at, float off, double when);  // by its team
    void hurtBy(int who, const Vec3& from, double when);  // it turns to where it came from
    void avenge(int who, const Vec3& at, double when);  // a teammate near it was killed from there
    void forget();  // another life
    void become(Person person, Goal what, bool withSniper) { person_ = std::move(person), goal = std::move(what), sniper = withSniper; }
    const std::vector<Contact>& contacts() const { return contacts_; }
    std::optional<int> target() const { return target_ < 0 ? std::nullopt : std::optional(target_); }
    std::optional<int> spots() const;  // who it has seen for long enough to say it
    bool busy() const { return target_ >= 0 || after_.has_value(); }
    const Person& person() const { return person_; }
    bool knows(double now, double since = 6) const;  // about anybody, for less than that
private:
    struct Aim { float yaw = 0, pitch = 0; };
    void perceive(const Scene& s, int me, const Bot& b, float dt);
    void choose(const Scene& s, int me, const Bot& b);
    void fight(const Scene& s, int me, const Bot& b, const WeaponStats& gun, float dt, Does& d);
    void wander(const Scene& s, int me, const Bot& b, float dt, Does& d);
    void lost(const Scene& s, int me, const Bot& b);
    void turn(Aim to, float speed, float dt);  // degrees per second, at most
    bool go(const Scene& s, const Bot& b, const Vec3& to, float yaw);
    Aim lookAt(const Vec3& from, const Vec3& to) const;
    float roll(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }
    template <class T> const T& pick(const std::vector<T>& all) { return all[rng_() % all.size()]; }

    Person person_;
    std::mt19937 rng_;
    std::vector<Contact> contacts_;
    int target_ = -1;
    // the fight with the target
    Person::Fight first_;
    float reaction_ = 0, began_ = 0;  // seconds since it saw him
    Aim from_, aim_;
    Aim offset_;  // from where it has to aim, in radians
    int burst_ = 0, shots_ = 0;  // bullets left in this burst, and shot in it
    float next_ = 0;  // seconds until the next bullet
    float pulls_ = 1;
    bool fired_ = false, ducks_ = false;
    Person::Long long_;
    // the steps between two bursts
    float side_ = 1, strafes_ = 0, rests_ = 0;
    double hurtAt_ = -1e9, foughtAt_ = -1e9;
    // after losing sight of him
    std::optional<Person::Next> after_;
    float wait_ = 0;
    int lost_ = -1;
    // on the way somewhere
    std::optional<SpikeRun> run_;
    Vec3 to_;
    float holds_ = 0;
    size_t watched_ = 0;
    double looked_ = -1e9;
    float level_ = 0;
    std::optional<Vec3> comes_;  // where the one it knows about would come into sight
    double cameFrom_ = -1e9;
    int comesOf_ = -1;
    bool aimed_ = false;  // aim_ was set from the body
    bool out_ = false, went_ = false;  // came out of its cover; took the way it was told
    float waits_ = -1;
};

}
