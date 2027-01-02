// The room for what needs no map: an open floor to aim in, and next to it a corner to learn to peek. Made here, with nothing of the game.
#pragma once
#include "engine/physics/collision.h"
#include <array>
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

// Of the aim scenarios, each one far to the side of the others.
inline constexpr float kStandY = 24000, kGapsY = 40000, kBoxesY = 56000, kYardY = 72000;
// Rows of steps that go up as they go away, from 14 m to 49 m: heads at every height.
inline constexpr int kRows = 22;
inline Vec3 standRow(int k) { return {1480 + 160.f * float(k), kStandY, 35.f * float(k)}; }
// A long wall with five gaps, each one narrower. One stands in front of one of them.
inline constexpr float kWallX = 4200;
inline constexpr std::array<float, 5> kGapWide{400, 330, 260, 200, 150};
inline float gapY(int k) { return kGapsY + float(k - 2) * 1500; }
// Boxes to look over, each one farther, with a tall one at its side from behind which somebody comes.
inline constexpr std::array<float, 5> kBoxX{3000, 3750, 4500, 5250, 6000};
inline constexpr float kBoxWide = 500, kBoxTall = 125;
inline float boxY(int k) { return kBoxesY + float(k - 2) * 760; }
// Three walls to hide behind, and pillars from behind which the others come out.
inline constexpr float kCoverWide = 260;
inline float coverY(int k) { return kYardY + float(k - 1) * 900; }
struct YardPlace { Vec3 hidden, out; bool high = false; };  // feet
const std::vector<YardPlace>& yardPlaces();

}
