// Who could see whom in a real match, with the walls and the smokes of the map: what a replay cannot say. Sightline asks for it with --sight, to measure how
// long people take to shoot at who comes into view.
#pragma once
#include "trainer/match_play.h"
#include <atomic>

namespace trainer {

struct See { int round = 0, who = 0, whom = 0, from = 0, until = 0; };  // round: its place in the list; seats; ms
// The world keeps the smokes of each moment while it works.
std::vector<See> sightsOf(const Match& match, World& world, const std::atomic<bool>& stop);
std::string sightText(const Match& match, const std::vector<See>& all);

}
