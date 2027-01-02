// Is the match right on this map? What the program can measure by itself, and the ten moments to look at with one's own eyes.
#pragma once
#include "trainer/match_play.h"
#include <atomic>
#include <string>
#include <vector>

namespace trainer {

struct Measures {
    static constexpr float kFloor = 5, kAim = 5;  // cm and degrees
    int standing = 0, onFloor = 0;  // places of somebody standing still, and the ones with the feet within kFloor of it
    float floorMiddle = 0, floorWorst = 0;  // how far over the floor: half of them less than this; nine in ten no farther than that
    int inWalls = 0;  // of standing: the body more than a hand inside one
    int steps = 0, throughWalls = 0;  // from one place to the next
    int gunKills = 0, aimed = 0, lines = 0, clear = 0;  // aimed: at the one who dies; lines: the ones with no wall in the file, and how many have none here
    int plants = 0, plantsOnFloor = 0, plantsNear = 0;  // near: to whoever plants it
    int defuses = 0, defusesNear = 0;
    bool done = false;
};
// stop: another thread asks it to give up
Measures measure(const Match& match, const World& world, const std::atomic<bool>& stop);
std::vector<std::string> linesOf(const Measures& m);  // for the screen and the file
std::vector<std::string> wrongIn(const Measures& m);  // what is under what was asked for; empty when all is well

struct Moment {
    int round = 0;  // from 0
    double ms = 0;
    int seat = 0;  // who it is about
    bool outside = false;  // looked at from near, and not through the eyes
    std::string title, question;
};
inline constexpr int kMoments = 10;
std::vector<Moment> momentsOf(const Match& match);

// What was answered to each moment and what was measured, as text: it is the file in "shared", and what is copied to be sent.
enum Said : int { NotYet, Yes, No };
std::string reportOf(const Match& match, const std::string& file, const std::string& version, const std::vector<Moment>& moments, const std::vector<int>& said,
    const Measures& measures);
std::vector<int> saidIn(std::string_view report, const std::vector<Moment>& moments);  // what a file from before says of the same moments

}
