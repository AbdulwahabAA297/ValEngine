// What the drills of this version can do besides: the places I do badly at come more often, and the bots go up and down a rank by themselves. Both come from
// the results, so there is nothing else to keep.
#pragma once
#include "game/drills/drill_plan.h"
#include "trainer/history.h"
#include "trainer/words.h"

namespace trainer {

// How often each place comes, up to four times as often where I lose, and never less than before.
void favourWeak(DrillPlan& plan, const History& all, std::string_view source);
// The rank this drill is at now, from the one it starts with: up after 8 of 10 won, down after 8 of 10 lost, and then it counts again.
struct Ladder { int rank = 0, won = 0, lost = 0; };  // won, lost: of the last ten since the rank changed
Ladder ladderOf(const History& all, std::string_view source, int first);
Advice adviceOf(const DrillPlan& plan, Advice otherwise);  // what its file says goes before

}
