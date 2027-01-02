// What my own matches say that I need: where I die and lose the round, on each map, side and place, and what went wrong there. From it come a route through
// the same angles, or the same place to hold with the enemies coming from where they came.
#pragma once
#include "trainer/holds.h"
#include "trainer/match_play.h"
#include "trainer/route.h"

namespace trainer {

struct MyDeath {  // one of mine
    std::string match, map, date;
    int round = 1;
    bool attack = false, lost = false;
    double ms = 0;
    Vec3 me, him;  // feet
    float away = 0;  // m
    std::optional<float> height, side;  // degrees from his head to my crosshair, a moment before: below 0, too low
    bool moving = false, shot = false, reloading = false;
    std::string site;  // the nearest one
};
struct MyFight { std::string map; bool attack = false, won = false; Vec3 me, him; };  // ended with one of us dead
struct SideRounds { int played = 0, lost = 0, died = 0; };
struct MyMatches {
    std::vector<MyDeath> deaths;
    std::vector<MyFight> fights;
    std::map<std::string, std::array<SideRounds, 2>> rounds;  // by map: defense and attack
    std::map<std::string, std::array<std::array<SideRounds, 3>, 2>> sites;  // and by the site where it was planted: A, B and C
    int matches = 0;
    void add(const Match& m);  // nothing when I was not in it
};

struct Weak {
    std::string map, site;
    bool attack = false;
    Vec3 at;  // the middle of where I died
    std::vector<const MyDeath*> deaths;  // the newest first
    int lost = 0, low = 0, high = 0, wide = 0, behind = 0, moving = 0;
    float cost() const { return float(deaths.size()) + float(lost); }
};
std::vector<Weak> weakPlaces(const MyMatches& all);  // the one that costs the most first
Route routeOf(const Weak& w);  // through the angles I died to
Hold holdOf(const Weak& w);

// The same over all the maps, by habit, with the names of the formats.
struct MyHabit { std::string id, text; int times = 0, of = 0; float share() const { return of ? float(times) / float(of) : 0; } };
std::vector<MyHabit> habitsOf(const MyMatches& all);  // the worst first

}
