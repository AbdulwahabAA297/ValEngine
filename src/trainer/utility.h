// What the abilities of every agent leave in the world, seen in a simple way: a smoke is a real ball that hides what is behind it, a wall is a wall, and the
// rest are areas on the floor and small marks with their names. All of it is drawn by this program: nothing is taken from the game.
#pragma once
#include "trainer/match_file.h"
#include "engine/physics/collision.h"
#include <span>

namespace trainer {

// The numbers of an ability that a replay does not say. Those of Jett are the ones of her rules in here; the others are measured by eye.
struct Ability {
    const char* name;
    Object::Kind kind;
    float radius = 0, height = 0;  // cm
    unsigned color = 0xffffff;
    float lasts = 0;  // seconds
};
const Ability* abilityNamed(std::string_view name);  // null: an agent of later
float radiusOf(const Object& o);

struct Prop {
    enum Shape { Cloud, Ball, Disc, Ring, Box } shape = Ball;
    Vec3 at;  // the middle; of a disc and a ring, on the floor; of a box, the middle of its base
    float radius = 10;
    float wide = 0, deep = 0, tall = 0, yaw = 0;  // of a box: along its yaw, across it, and up
    unsigned color = 0xffffff;
    float alpha = 1;  // below 1, what is behind it can be seen
    bool glows = false;
    int object = -1;  // place in the list, for the first one of each thing: the others have -1
};
std::vector<Prop> propsAt(std::span<const Object> objects, double ms);

// Somebody who is not there, as a figure one can see through: it shows where a real player was.
void addFigure(std::vector<Prop>& to, const Vec3& feet, float height, float yaw, float pitch, unsigned color, float alpha = .35f);

// What nobody sees through at that moment: the smokes, as the world keeps them.
std::vector<World::Veil> veilsAt(std::span<const Object> objects, double ms);

// The pieces of a wall on the floor: the middle of each one and where it points to.
struct WallPiece { Vec3 at; float yaw = 0, wide = 0; };
std::vector<WallPiece> wallOf(std::span<const Object> objects, size_t which);

}
