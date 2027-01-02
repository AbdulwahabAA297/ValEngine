// Real players who came past an angle, in the matches of the folder: where the crosshair was when it opened says whom it is worth looking at.
#pragma once
#include "trainer/match_play.h"
#include <functional>

namespace trainer {

struct Pass {
    int round = 0, seat = 0;  // round: its place in the list
    double ms = 0;  // when the angle opened
    float off = 0;  // degrees from the crosshair to where the head would be
    float away = 0;  // cm from where the route stands
    bool me = false;
};

// stand and enemy: feet. view: nothing between an eye and a head; without it every place counts as open. The best ones first.
std::vector<Pass> passesOf(const Match& match, const Vec3& stand, const Vec3& enemy, const std::function<bool(const Vec3& eye, const Vec3& head)>& view);

}
