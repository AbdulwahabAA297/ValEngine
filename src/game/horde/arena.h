// The place of the horde: a round plaza with the player in the middle and covers around. It is a list of boxes, turned to any side,
// that serves to collide, to find the way to the center and to say which model of the game goes there. A new cover is a line in
// buildPlaza.
#pragma once
#include "engine/physics/collision.h"
#include <string>
#include <vector>

struct ArenaPiece {
    Vec3 center, half;
    float yaw = 0;
    std::string model;  // of Ascent, or model:material for one of its versions, stretched to fill the box, or a
                        // name of kSets, which are several models as they stand there; empty: seen as part of the round wall
    bool solid = true;  // stops people and bullets
};

struct HordeArena {
    float radius = 2800;  // from the center to the walls
    float zone = 420;  // the circle the enemies want to reach
    float walk = 375;  // how far from the center the player goes, so that both never touch
    std::vector<ArenaPiece> pieces;

    // shaped: the models themselves will stop the bullets, and the boxes only people
    void addTo(World& world, bool shaped = false) const;
    bool covers(const Vec3& from, const Vec3& until) const;  // something tall is between two people
};

HordeArena buildPlaza();

// The way to the center from anywhere, around the covers.
class ArenaPaths {
public:
    explicit ArenaPaths(const HordeArena& arena);
    bool isFree(const Vec3& p) const;  // a person fits there
    bool isOpen(const Vec3& a, const Vec3& b) const;  // and walks straight from one to the other
    Vec3 ahead(const Vec3& p) const;  // the farthest point of the way that can be reached in a straight line
    bool reaches(const Vec3& p) const { return next_[cell(p)] >= 0; }
private:
    static constexpr float kCell = 50;
    size_t cell(const Vec3& p) const;
    Vec3 middle(size_t c) const;
    int n_ = 0;
    std::vector<char> free_;
    std::vector<int> next_;  // cell that follows, itself at the center, -1 without a way
};
