// A whole real match, as it happened: where everybody was, what they aimed at, every shot, hit and kill, and the spike. It comes from a text
// file made from a replay of the game by another program (docs/TRAINER.md says how it is written). Only data: no video, sound or window.
#pragma once
#include "trainer/words.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace trainer {

inline constexpr int kSeats = 10;  // five against five
inline constexpr int kNobody = -1;

// What is in the hands, or what kills: the 20 weapons, in the order of BotGun, and the rest.
enum Thing { kKnifeThing = 20, kAbilityThing, kSpikeThing, kFallThing, kNothing, kThings };
const char* thingName(int thing);
int thingOf(std::string_view name);  // kAbilityThing when nobody knows it
inline bool isGun(int thing) { return thing >= 0 && thing < 20; }

// The middle of a body is this high over the floor, in the replays. The feet are what everything here uses.
inline constexpr float kStandingMiddle = 100.3f, kCrouchedMiddle = 80.3f;
inline constexpr float kStandingHeight = 196, kCrouchedHeight = 156, kCrouchTime = .275f;  // the ones of the player

enum SampleFlag : unsigned char { Crouched = 1, Scoped = 2, InAir = 4, Silent = 8, Leapt = 16 };

struct Sample {
    int ms = 0;  // since the barriers dropped; before that, below 0
    Vec3 feet;
    float yaw = 0, pitch = 0;  // degrees, as in the file
    float height = kStandingHeight;  // of the body: it goes down little by little, as in the game
    unsigned char flags = 0;
};

// The seats go from 0 to 9. In the file they are from 1 to 10.
struct Fighter {
    int team = 1;  // 1 or 2
    std::string agent, label;  // label: "Jett 1"
    bool me = false;
};

struct Shot { int ms = 0, who = 0, thing = 0; bool known = false; float yaw = 0, pitch = 0; };  // known: the file says where the bullet went
struct Blow { int ms = 0, from = 0, to = 0, thing = 0, region = 0; float damage = 0; bool wall = false; };  // region: 0 body, 1 head, 2 leg
struct Death { int ms = 0, killer = kNobody, victim = 0, thing = 0; bool head = false, wall = false; };
struct Held { int ms = 0, who = 0, thing = 0; };
struct Health { int ms = 0, who = 0; float health = 100, armour = 0; };
struct Mark { int ms = 0, who = 0; };  // something somebody does: coming back to life, taking the spike, starting to plant
struct Defuse { int ms = 0, who = 0; enum { Starts, Stops, Done } what = Starts; };
struct Plant { int ms = -1, who = 0; Vec3 at; float yaw = 0; std::string site; };  // ms below 0 and no site: there was none

// An ability used: which key, and its name.
struct Cast { int ms = 0, who = 0; char key = 'C'; std::string name; };

// What an ability leaves in the world: a smoke, a wall, something thrown. It works from one moment until another, and its path says where it was: also
// before it worked, while it flew.
struct Waypoint { int ms = 0; Vec3 at; };
struct Object {
    enum Kind { Smoke, Flash, Molly, Slow, Recon, Barrier, Trap, Heal, Other, kKinds };
    int id = 0, from = 0, until = 0, who = 0;
    Kind kind = Other;
    float radius = 0;  // 0: the file does not say it
    Vec3 at;
    std::string name;
    std::vector<Waypoint> path;
    int begins() const { return path.empty() ? from : std::min(from, path.front().ms); }
    Vec3 place(double ms) const;
};
const char* kindName(Object::Kind kind);

// A fight worth playing again: marked by Sightline in the file, or by me while watching.
struct Situation {
    std::string id;  // S1, or M1 when it is mine
    int from = 0, until = 0, who = 0;  // who: whose place I take
    bool mine = false;
    std::string title;
};

struct Round {
    int number = 1, attackers = 1, length = 0;  // length in ms
    std::array<int, 2> before{};  // rounds won by each team before this one
    int winner = 0;
    std::string how;  // elimination, detonate, defuse, time or surrender
    std::array<std::vector<Sample>, kSeats> tracks;
    std::vector<Shot> shots;
    std::vector<Blow> blows;
    std::vector<Death> deaths;
    std::vector<Mark> revives, carries, plantings;  // carries: kNobody when it falls to the ground
    std::vector<Held> held;
    std::vector<Health> health;
    std::vector<Defuse> defuses;
    std::vector<Cast> casts;
    std::vector<Object> objects;  // in the order they begin
    std::vector<Situation> situations;
    Plant plant;
    bool planted = false;
    int exploded = -1;  // ms, or below 0
};

struct Match {
    std::string id, map, mode, date;  // map: the name of its file in the game
    std::array<Fighter, kSeats> fighters;
    std::vector<Round> rounds;
    size_t samples = 0;
    int me() const;  // the seat of whoever owns the program; kNobody in the match of somebody else
};

// False: it is not whole or not right, and error says why, with the line. Nothing half read is ever used.
bool loadMatch(Match& match, const std::filesystem::path& file, std::string& error);
// every: all that is wrong, up to some hundreds, and not only the first thing.
bool readMatch(Match& match, std::string_view text, std::string& error, std::vector<std::string>* every = nullptr);

// The same as a file. What was read and is written again says the same.
std::string matchText(const Match& match);

// The fights I marked, in a file next to the one of the match, which is never changed.
struct Marks {
    struct One { int round = 1; Situation what; };
    std::string match;  // its id
    std::vector<One> all;
    std::string nextId() const;
};
bool readMarks(Marks& marks, std::string_view text, std::string& error);
std::string marksText(const Marks& marks);
void addMarks(Match& match, const Marks& marks);  // to its situations; those of another match are left alone

// What a list shows of a match, without keeping all of it.
struct MatchHead {
    std::string id, map, mode, date, agent;  // agent: of whoever owns the program
    std::array<int, 2> score{};
    int rounds = 0;
    bool whole = false;  // its last line is there
    std::string error;
};
MatchHead matchHead(const std::filesystem::path& file);
MatchHead headOf(std::string_view text);

}
