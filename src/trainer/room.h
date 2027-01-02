// The room for what needs no map: an open floor to aim in, and next to it a corner to learn to peek. Made here, with nothing of the game.
#pragma once
#include "engine/physics/collision.h"
#include <vector>

struct Level;

namespace trainer {

inline constexpr const wchar_t* kRoomName = L"Room";
void room(Level& level);

struct RoomBlock { Box box; Vec3 color; };
std::vector<RoomBlock> roomBlocks();
World roomWorld();

// Of the corner: the wall ends at kCorner, and one learns coming from the side where y is smaller.
inline constexpr Vec3 kCorner{620, 12000, 0};
inline constexpr Vec3 kBehind{250, 11620, 0};  // where a lesson starts
// Of the open floor.
inline constexpr Vec3 kAimStart{0, 0, 0};

}
