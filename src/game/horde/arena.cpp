#include "game/horde/arena.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace {
    constexpr int kGround = 1;  // concrete, what the materials of its floor and walls have in Ascent
    constexpr float kDegrees = .0174532925f;
    constexpr float kBody = 78;  // radius of a person and some room

    Vec3 inside(const ArenaPiece& q, const Vec3& p) {
        const float c = std::cos(q.yaw), s = std::sin(q.yaw);
        const Vec3 d = p - q.center;
        return {c * d.x + s * d.y, -s * d.x + c * d.y, d.z};
    }

    class Builder {
    public:
        explicit Builder(HordeArena& a) : a_(a) {}
        // On the ground, "far" from the center in the direction "degrees". deep and wide: whole sizes, along that direction and across.
        ArenaPiece& put(const char* model, float far, float degrees, float deep, float wide, float bottom, float top, float turned = 0) {
            const float g = degrees * kDegrees;
            a_.pieces.push_back({{std::cos(g) * far, std::sin(g) * far, (bottom + top) / 2}, {deep / 2, wide / 2, (top - bottom) / 2},
                g + turned * kDegrees, model});
            return a_.pieces.back();
        }
        // only seen
        void show(const char* model, float far, float degrees, float deep, float wide, float bottom, float top, float turned = 0) {
            put(model, far, degrees, deep, wide, bottom, top, turned).solid = false;
        }
    private:
        HordeArena& a_;
    };
}

HordeArena buildPlaza() {
    HordeArena a;
    Builder b(a);
    // around: sixteen stretches of wall, with a column on each corner
    constexpr int kSides = 16;
    constexpr float kEach = 360.f / kSides, kHigh = 400;
    const float wide = 2 * a.radius * std::tan(kEach / 2 * kDegrees);
    for (int k = 0; k < kSides; k++) {
        const float g = float(k) * kEach;
        b.put("", a.radius + 30, g, 60, wide + 24, 0, kHigh);
        b.put("MidColumn_2_SquareTall", a.radius + 6, g + kEach / 2, 110, 110, 0, kHigh + 60);
        for (float side : {-kEach / 4, kEach / 4})
            b.show("Roof_0_Ridge", a.radius + 30, g + side, 84, wide / 2 + 12, kHigh - 6, kHigh + 40);
    }
    // covers, in three rings turned from one another: no side is just open, and none is closed
    for (int k = 0; k < 4; k++) {
        const float g = float(k) * 90;
        const bool even = k % 2 == 0;
        b.put("Shell_3_ChapelPlanterBox", 1050, g + 45, 81, 300, 0, 98);
        b.show("Foliage_8_BushC", 1050, g + 45, 120, 270, 76, 140);
        b.show("Foliage_8_BushCCanopy", 1050, g + 45, 160, 330, 66, 172);
        b.put("MidColumn_2_SquareTall", 1000, g, 74, 74, 0, 480);

        // one next to the other: aside is how far across from the middle of the group
        const auto group = [&](const char* model, float far, float degrees, float aside, float deep, float wide, float bottom, float top) {
            const float turn = std::atan2(aside, far) / kDegrees;
            return &b.put(model, std::hypot(far, aside), degrees + turn, deep, wide, bottom, top, -turn);
        };
        const float first = g + 22.5f, second = g + 67.5f, third = g + 45;
        if (even) {
            b.put("Kingdom_0_LowerPowerUnit", 1600, first, 165, 492, 0, 160);
            b.put("Kingdom_0_FusionGenerator", 1600, first, 160, 480, 160, 320);
            b.show("Kingdom_0_FusionGeneratorGlass", 1600, first, 157, 450, 186, 296);

            for (float z : {0.f, 170.f}) b.put("Shard_0_Box:GlassShardGlowMint_0_MI", 1600, second, 170, 170, z, z + 170, 12);
            b.put("StoneBrickCover_0", 1690, g + 74.f, 130, 130, 0, 118, -18);

            b.put("FishShop", 2190, third, 440, 440, 0, 350, 180);  // the sign to the center
        } else {
            for (float side : {-84.f, 84.f}) group("StoneBrickCover_0", 1600, first, side, 165, 168, 0, 150);
            group("StoneBrickCover_0", 1600, first, -84, 160, 164, 150, 296);

            b.put("Crate_2_Wood:Crate_1_M1_Wood_MI", 1600, second, 180, 180, 0, 190, 12);
            b.put("Crate_1_Wood", 1690, g + 74.f, 112, 112, 0, 112, -18);
            b.put("FishCrates", 1475, g + 70.5f, 104, 118, 0, 100, 25);

            group("Shard_0_Box:GlassShardMint_0_MI", 2150, third, -103, 200, 200, 0, 200);
            group("StoneBrickCover_0", 2150, third, 103, 195, 205, 0, 196);
        }

        // against the wall
        b.show("StreetLamp_1", 2715, g + 28, 53, 53, 0, 404);
        b.show("Garden_0_PlantPotted", 2720, g + 5.5f, 102, 102, 0, 195);
        b.show("Garden_0_PlantPotted", 2720, g - 5.5f, 102, 102, 0, 195);
        b.show("Gate_2_Chapel", 2790, g, 16, 300, 0, 380);
        b.show("Flag_1_Venice", 2782, g + 17, 15, 110, 130, 357);
        b.show("Foliage_1_DiamondIvyWallCoverSmall", 2785, g + 50, 40, 420, 210, 400);
        b.show("Foliage_1_DiamondIvyWallCoverSmall", 2785, g + 75, 40, 300, 250, 390);

        b.put("AtkWall_1_900", 2150, g, 60, 640, 0, 105);
        for (float end : {-8.4f, 8.4f}) b.show("AtkWall_1_Column", 2174, g + end, 66, 66, 0, 114, -end);
    }
    // trees behind the wall, in front of the unlit back of the museum
    for (int k = 0; k < 4; k++) {
        const float g = 174.5f + 3.6f * float(k), top = k % 2 ? 1080.f : 960.f;
        b.show("Tree_2_ArborvitaeShell", 3060, g, 270, 270, 0, top);
        b.show("Tree_2_ArborvitaeLeaves", 3060, g, 385, 385, 0, top + 30);
    }
    return a;
}

void HordeArena::addTo(World& world, bool shaped) const {
    world.add(Box{{-radius - 400, -radius - 400, -50}, {radius + 400, radius + 400, 0}}, 0, kGround);
    for (const ArenaPiece& q : pieces) {
        if (!q.solid) continue;
        const float c = std::cos(q.yaw), s = std::sin(q.yaw);
        const auto v = [&](int i) {
            const float x = i & 1 ? q.half.x : -q.half.x, y = i & 2 ? q.half.y : -q.half.y;
            return q.center + Vec3{c * x - s * y, s * x + c * y, i & 4 ? q.half.z : -q.half.z};
        };
        static constexpr int kFaces[] = {0,3,1,0,2,3, 4,5,7,4,7,6, 0,1,5,0,5,4, 2,7,3,2,6,7, 0,6,2,0,4,6, 1,3,7,1,7,5};
        for (int i = 0; i < 36; i += 3) 
            world.add(v(kFaces[i]), v(kFaces[i + 2]), v(kFaces[i + 1]), shaped && !q.model.empty() ? 1 : 0, kGround);
    }
}

bool HordeArena::covers(const Vec3& from, const Vec3& until) const {
    constexpr float kTall = 185;
    for (const ArenaPiece& q : pieces) {
        if (!q.solid || q.center.z - q.half.z > 1 || q.center.z + q.half.z < kTall) continue;
        const Vec3 a = inside(q, from), d = inside(q, until) - a;
        float in = 0, out = 1;
        for (const auto& [at, step, half] : {Vec3{a.x, d.x, q.half.x}, Vec3{a.y, d.y, q.half.y}}) {
            const float slope = std::fabs(step) < 1e-4f ? 1e-4f : step, t0 = (-half - at) / slope, t1 = (half - at) / slope;
            in = std::max(in, std::min(t0, t1));
            out = std::min(out, std::max(t0, t1));
        }
        if (in < out) return true;
    }
    return false;
}

size_t ArenaPaths::cell(const Vec3& p) const {
    const auto at = [this](float v) { return size_t(std::clamp(int(std::floor(v / kCell)) + n_ / 2, 0, n_ - 1)); };
    return at(p.y) * size_t(n_) + at(p.x);
}

Vec3 ArenaPaths::middle(size_t c) const {
    const auto at = [this](size_t i) { return (float(int(i) - n_ / 2) + .5f) * kCell; };
    return {at(c % size_t(n_)), at(c / size_t(n_)), 0};
}

ArenaPaths::ArenaPaths(const HordeArena& arena) {
    n_ = 2 * int(std::ceil(arena.radius / kCell)) + 4;
    const size_t all = size_t(n_) * size_t(n_);
    free_.assign(all, 1);
    next_.assign(all, -1);
    for (size_t c = 0; c < all; c++) {
        const Vec3 p = middle(c);
        if (std::hypot(p.x, p.y) > arena.radius - kBody) free_[c] = 0;
        for (const ArenaPiece& q : arena.pieces) {
            if (!q.solid || !free_[c]) continue;
            const Vec3 d = inside(q, p);
            if (std::hypot(std::max(0.f, std::fabs(d.x) - q.half.x), std::max(0.f, std::fabs(d.y) - q.half.y)) < kBody) free_[c] = 0;
        }
    }
    // from the center outwards, the nearest first
    std::vector<float> far(all, 1e9f);
    using Step = std::pair<float, int>;
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> queue;
    const size_t center = cell({1, 1, 0});
    far[center] = 0;
    next_[center] = int(center);
    queue.push({0.f, int(center)});
    while (!queue.empty()) {
        const auto [f, c] = queue.top();
        queue.pop();
        if (f > far[size_t(c)]) continue;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                const int x = c % n_ + dx, y = c / n_ + dy, to = y * n_ + x;
                if ((!dx && !dy) || x < 0 || y < 0 || x >= n_ || y >= n_ || !free_[size_t(to)]) continue;
                if (dx && dy && (!free_[size_t(c + dx)] || !free_[size_t(c + dy * n_)])) continue;  // not across a corner
                const float g = f + (dx && dy ? 1.4142f : 1.f);
                if (g >= far[size_t(to)]) continue;
                far[size_t(to)] = g;
                next_[size_t(to)] = c;
                queue.push({g, to});
            }
    }
}

bool ArenaPaths::isFree(const Vec3& p) const { return free_[cell(p)] != 0; }

bool ArenaPaths::isOpen(const Vec3& a, const Vec3& b) const {
    const Vec3 d = b - a;
    const int steps = int(std::hypot(d.x, d.y) / (kCell / 2)) + 1;
    for (int k = 1; k <= steps; k++) if (!isFree(a + d * (float(k) / float(steps)))) return false;
    return true;
}

Vec3 ArenaPaths::ahead(const Vec3& p) const {
    size_t c = cell(p);
    if (next_[c] < 0) {
        // against a cover: first to the nearest place with a way
        float nearest = 1e9f;
        Vec3 best;
        for (int dy = -4; dy <= 4; dy++)
            for (int dx = -4; dx <= 4; dx++) {
                const Vec3 q = middle(cell(p + Vec3{float(dx), float(dy), 0} * kCell)), d = q - p;
                const float n = std::hypot(d.x, d.y);
                if (n < nearest && reaches(q)) {
                    nearest = n;
                    best = q;
                }
            }
        return best;
    }
    Vec3 r = middle(size_t(next_[c]));
    while (size_t(next_[c]) != c) {
        c = size_t(next_[c]);
        const Vec3 q = middle(c);
        if (!isOpen(p, q)) break;
        r = q;
    }
    return r;
}
