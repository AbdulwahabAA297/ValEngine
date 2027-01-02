#include "trainer/rest.h"
#include "game/player/movement.h"

namespace trainer {

std::optional<Vec3> rest(const World& world, const Vec3& feet, float up, float down, float height) {
    static const MovementSettings mov;
    Player p;
    p.pos = feet + Vec3{0, 0, up};
    p.height = height;
    Command c;
    c.crouch = height < 190;
    for (int k = 0; k < 90; k++) {
        stepMovement(p, c, mov, world, 1.f / 128);
        if (p.onGround && k > 2) break;
        if (p.pos.z < feet.z - down) return {};
    }
    // pushed out of a wall, or off an edge
    if (!p.onGround || flatDistance(p.pos, feet) > 12 || p.pos.z > feet.z + up + 1) return {};
    return p.pos;
}

bool inSight(const World& world, const Vec3& eye, const Vec3& feet, float height, float head) {
    return world.sees(eye, feet + Vec3{0, 0, head}) || world.sees(eye, feet + Vec3{0, 0, height * .6f});
}

Off offFrom(const Vec3& eye, float yaw, float pitch, const Vec3& to) {
    // right is +y when looking along +x
    return {std::remainder(yawTo(eye, to) - yaw, 2 * 3.14159265f) / kDegree, (pitchTo(eye, to) - pitch) / kDegree};
}

}
