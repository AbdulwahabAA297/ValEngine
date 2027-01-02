// Where a body rests: the same collision the players use, and not a line to the floor. On stairs it stands on the edge of the next step.
#pragma once
#include "engine/physics/collision.h"
#include <optional>

namespace trainer {

// up: how far over the place it may start; down: how far under it the floor may be. Empty: no floor there, or something in the way.
std::optional<Vec3> rest(const World& world, const Vec3& feet, float up = 20, float down = 80, float height = 196);

// From one place to another with nothing in between that stops sight, up to a body of this height: to its head or to its chest.
bool inSight(const World& world, const Vec3& eye, const Vec3& feet, float height = 196, float head = 155);

inline float flatDistance(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
inline Vec3 heading(float yaw, float pitch = 0) { return {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)}; }
inline float yawTo(const Vec3& a, const Vec3& b) { return std::atan2(b.y - a.y, b.x - a.x); }
inline float pitchTo(const Vec3& a, const Vec3& b) { return std::atan2(b.z - a.z, flatDistance(a, b)); }
inline constexpr float kDegree = 3.14159265f / 180;

// From what somebody looks at to a place: degrees to the right and up that the crosshair has to go. Both 0: it is on it.
struct Off { float side = 0, height = 0; float whole() const { return std::hypot(side, height); } };
Off offFrom(const Vec3& eye, float yaw, float pitch, const Vec3& to);

}
