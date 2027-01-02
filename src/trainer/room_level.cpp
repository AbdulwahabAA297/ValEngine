#include "game/maps/level.h"
#include "trainer/room.h"

namespace trainer {

void room(Level& level) {
    for (const RoomBlock& b : roomBlocks()) level.blocks.push_back({b.box, b.color, 0, 5});
    level.start.pos = kAimStart + Vec3{0, 0, 1};
    level.skyColor = Vec3{.06f, .075f, .1f};
}

}
