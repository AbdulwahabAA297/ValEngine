// What the horde arena looks like: it opens a round clearing in the middle of Ascent, lays the ground and the wall there with the
// materials of the map, and puts its models where buildPlaza says. Everything comes from the .map file already on this computer.
#pragma once
#include "engine/assets/map_file.h"
#include "game/horde/arena.h"

// ascent becomes the arena, with its center at the origin.
void dressArena(MapCpu& ascent, const HordeArena& arena);
