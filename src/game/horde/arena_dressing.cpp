#include "game/horde/arena_dressing.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace {
    constexpr Vec3 kPlace{1300, -4500, 200};  // of the center in Ascent, for what is seen in the distance

    // Buildings of Ascent around the arena: the area each takes in the map, the height of its ground, and where its middle goes.
    struct Building {
        float x0, y0, x1, y1, ground, x, y;
    };
    constexpr Building kCity[] = {
        {3330, -9830, 5420, -7760, 400, -1825, -3760},  // building on its left, first because the areas cross
        {3560, -11700, 8840, -8370, 400, 0, -5000},  // the dome of the A site
        {6950, -8500, 8240, -5380, 400, 3950, -1300},  // side of the A site
        {-960, -4060, 360, -2380, 200, 4000, 1150},  // between mid and B
        {-1520, -5100, -680, -4260, 480, 3300, 2900},  // bell tower
        {3820, -260, 6330, 1920, 200, 1500, 4600},  // attackers
        {-4340, 30, -2030, 1400, 200, -1200, 4000},
        {-3760, -1860, -2030, -340, 200, -3300, 2800},
        {2350, -5050, 4020, -2380, 400, -4100, 900},  // museum
        {-6500, -9200, -4050, -6050, 400, -4700, -2200},  // broken boathouse
    };
    constexpr float kTau = 6.2831853f;

    // Things made of several models, taken together from where they are in the map.
    struct Set {
        const char* name;
        Vec3 min, max;
    };
    constexpr Set kSets[] = {{"FishShop", {-3060, -3960, 96}, {-2539, -3439, 640}}, {"FishCrates", {-2510, -6120, 95}, {-2392, -5975, 210}}};

    struct Bounds {
        Vec3 min{FLT_MAX, FLT_MAX, FLT_MAX}, max{-FLT_MAX, -FLT_MAX, -FLT_MAX};
        void add(const Vec3& p) {
            min = {std::min(min.x, p.x), std::min(min.y, p.y), std::min(min.z, p.z)};
            max = {std::max(max.x, p.x), std::max(max.y, p.y), std::max(max.z, p.z)};
        }
    };

    Vec3 inWorld(const float* m, const Vec3& p) {
        return {p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13],
            p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14]};
    }

    class Dresser {
    public:
        explicit Dresser(MapCpu& m) : m_(m) {
            bounds_.resize(m.meshes.size());
            for (size_t i = 0; i < m.meshes.size(); i++)
                for (const Vertex& v : m.meshes[i].v) bounds_[i].add(v.p);
            for (const PieceCpu& p : m.pieces) {
                const std::string& path = m.meshes[size_t(p.mesh)].name;
                const std::string name = path.substr(path.rfind('.') + 1);
                models_.try_emplace(name, p);
                for (int k : p.materials) {
                    const std::string& of = m.materials[size_t(k)].name;
                    models_.try_emplace(name + ':' + of.substr(of.rfind('.') + 1), p);
                }
            }
            for (size_t i = 0; i < m.materials.size(); i++) {
                const std::string& path = m.materials[i].name;
                materials_.try_emplace(path.substr(path.rfind('.') + 1), int(i));
            }
        }

        // Before the city moves: the pieces of each set, around the middle of its area, on the ground.
        void gatherSets() {
            for (const PieceCpu& p : m_.pieces) {
                const Bounds at = placed(p);
                for (const Set& s : kSets)
                    if (at.min.x > s.min.x && at.min.y > s.min.y && at.min.z > s.min.z && at.max.x < s.max.x && at.max.y < s.max.y
                        && at.max.z < s.max.z) {
                        PieceCpu q = p;
                        q.m[12] -= (s.min.x + s.max.x) / 2;
                        q.m[13] -= (s.min.y + s.max.y) / 2;
                        q.m[14] -= s.min.z + 3;
                        q.light = q.shadow = -1;
                        sets_[s.name].push_back(q);
                    }
            }
        }

        // Of the map stays what is far away, seen in the distance, and the buildings of kCity, each moved to its new place. They only
        // move, never turn: the light baked in them keeps the direction of the sun.
        void moveCity(float radius) {
            size_t kept = 0;
            for (size_t i = 0; i < m_.pieces.size(); i++) {
                PieceCpu p = m_.pieces[i];
                if (m_.meshes[size_t(p.mesh)].v.empty()) continue;
                const Bounds at = placed(p);
                const Vec3 c = (at.min + at.max) * .5f, size = at.max - at.min;
                Vec3 to = kPlace * -1;
                const bool distant = std::max(size.x, size.y) > 20000 || std::hypot(c.x - kPlace.x, c.y - kPlace.y) > 11000 || c.z < -1500;
                if (!distant) {
                    const auto q = std::find_if(std::begin(kCity), std::end(kCity), [&](const Building& a) {
                        return at.min.x > a.x0 && at.max.x < a.x1 && at.min.y > a.y0 && at.max.y < a.y1;
                    });
                    if (q == std::end(kCity)) continue;
                    to = {q->x - (q->x0 + q->x1) / 2, q->y - (q->y0 + q->y1) / 2, -q->ground};
                    const float x = std::clamp(0.f, at.min.x + to.x, at.max.x + to.x), y = std::clamp(0.f, at.min.y + to.y, at.max.y + to.y);
                    if (std::hypot(x, y) < radius) continue;  // its ground, which would go over the one of the arena
                }
                p.m[12] += to.x;
                p.m[13] += to.y;
                p.m[14] += to.z;
                m_.pieces[kept++] = p;
            }
            m_.pieces.resize(kept);
        }

        // A model of the map stretched to fill the box, with its longest side along the longest side of the box.
        void put(const ArenaPiece& q) {
            if (const auto set = sets_.find(q.model); set != sets_.end()) {
                const float co = std::cos(q.yaw), si = std::sin(q.yaw);
                for (PieceCpu p : set->second) {
                    for (int k = 0; k < 16; k += 4) {
                        const float x = p.m[k], y = p.m[k + 1];
                        p.m[k] = co * x - si * y + (k == 12 ? q.center.x : 0);
                        p.m[k + 1] = si * x + co * y + (k == 12 ? q.center.y : 0);
                    }
                    place(p, q.solid);
                }
                return;
            }
            const auto found = models_.find(q.model);
            if (found == models_.end()) return;
            PieceCpu p = found->second;
            const Bounds& b = bounds_[size_t(p.mesh)];
            const Vec3 size = b.max - b.min, c = (b.min + b.max) * .5f;
            const bool across = (size.x > size.y) != (q.half.x > q.half.y);
            const float sx = 2 * (across ? q.half.y : q.half.x) / std::max(size.x, .1f),
                sy = 2 * (across ? q.half.x : q.half.y) / std::max(size.y, .1f), sz = 2 * q.half.z / std::max(size.z, .1f),
                yaw = q.yaw + (across ? kTau / 4 : 0), co = std::cos(yaw), si = std::sin(yaw);
            const float m[16] = {co * sx, si * sx, 0, 0, -si * sy, co * sy, 0, 0, 0, 0, sz, 0, 0, 0, 0, 1};
            std::memcpy(p.m, m, sizeof m);
            const Vec3 o = q.center - inWorld(m, c);
            p.m[12] = o.x;
            p.m[13] = o.y;
            p.m[14] = o.z;
            p.light = p.shadow = -1;  // the baked light belongs to the old place
            place(p, q.solid);
        }

        void place(const PieceCpu& p, bool solid) {
            m_.pieces.push_back(p);
            if (!solid) return;
            const MeshCpu& mesh = m_.meshes[size_t(p.mesh)];
            for (const SectionCpu& s : mesh.s) {
                const int surface = size_t(s.material) < p.surfaces.size() ? p.surfaces[size_t(s.material)] : 0;
                for (size_t k = size_t(s.start); k + 2 < size_t(s.start + s.total); k += 3)
                    m_.collision.add(inWorld(p.m, mesh.v[mesh.i[k]].p), inWorld(p.m, mesh.v[mesh.i[k + 1]].p),
                        inWorld(p.m, mesh.v[mesh.i[k + 2]].p), 2, surface);
            }
        }

        int material(const char* name) const {
            const auto f = materials_.find(name);
            return f == materials_.end() ? 0 : f->second;
        }

        int paint(const Vec3& color) {
            MaterialCpu a{"horde", 1, -1, -1, -1, {color.x, color.y, color.z}, -1, -1, -1, 262144, {1, 1, 1}, {}, 1, 0};
            m_.materials.push_back(a);
            return int(m_.materials.size()) - 1;
        }

        // The surface at(u, v), with u and v from 0 to 1. scale: how much of the world the texture covers.
        // worn(p): how much of the second layer of the material appears.
        template <class At, class Worn> void sheet(int nu, int nv, int material, float scale, bool flat, At at, Worn worn) {
            MeshCpu mesh;
            PieceCpu p{};
            p.colors = int(m_.colors.size());
            for (int j = 0; j <= nv; j++)
                for (int i = 0; i <= nu; i++) {
                    const float u = float(i) / float(nu), v = float(j) / float(nv), e = .001f;
                    Vertex x{};
                    x.p = at(u, v);
                    Vec3 n = cross(at(u + e, v) - at(u - e, v), at(u, v + e) - at(u, v - e));
                    n = n * (1 / std::sqrt(std::max(dot(n, n), 1e-12f)));
                    x.n = flat && n.z < 0 ? n * -1 : n;
                    const float along = std::atan2(x.p.y, x.p.x) * std::round(2800 / scale) / kTau * kTau;
                    x.u = flat ? x.p.x / scale : along;
                    x.v = flat ? x.p.y / scale : -x.p.z / scale;
                    mesh.v.push_back(x);
                    m_.colors.push_back(0xffffffu >> 0 | uint32_t(std::clamp(worn(x.p), 0.f, 1.f) * 255) << 24);
                }
            for (int j = 0; j < nv; j++)
                for (int i = 0; i < nu; i++) {
                    const uint32_t a = uint32_t(j * (nu + 1) + i), b = a + 1, c = a + uint32_t(nu) + 1, d = c + 1;
                    mesh.i.insert(mesh.i.end(), {a, b, c, b, d, c});
                }
            mesh.s = {{0, 0, int(mesh.i.size())}};
            p.mesh = int(m_.meshes.size());
            p.m[0] = p.m[5] = p.m[10] = p.m[15] = 1;
            p.materials = {material};
            p.light = p.shadow = -1;
            m_.meshes.push_back(std::move(mesh));
            m_.pieces.push_back(p);
        }
    private:
        Bounds placed(const PieceCpu& p) const {
            const Bounds& b = bounds_[size_t(p.mesh)];
            Bounds at;
            for (int k = 0; k < 8; k++)
                at.add(inWorld(p.m, {k & 1 ? b.max.x : b.min.x, k & 2 ? b.max.y : b.min.y, k & 4 ? b.max.z : b.min.z}));
            return at;
        }

        MapCpu& m_;
        std::unordered_map<std::string, std::vector<PieceCpu>> sets_;
        std::vector<Bounds> bounds_;  // of each model
        std::unordered_map<std::string, PieceCpu> models_;  // one piece of the map with each model and material
        std::unordered_map<std::string, int> materials_;
    };

    float noise(const Vec3& p) {
        return .5f + .22f * std::sin(p.x * .0071f + 1.3f * std::sin(p.y * .0043f)) + .18f * std::sin(p.y * .0093f + 1.7f * std::sin(p.x * .0061f))
            + .1f * std::sin((p.x + p.y) * .021f + p.z * .03f);
    }
}

void dressArena(MapCpu& ascent, const HordeArena& arena) {
    Dresser d(ascent);
    ascent.collision = World{};
    arena.addTo(ascent.collision, true);
    d.gatherSets();
    d.moveCity(arena.radius + 70);
    ascent.fog[2] -= kPlace.z;
    ascent.fallZones.clear();
    ascent.parts.clear();
    ascent.spawnPoints = {{{0, 0, 1}, .19f}};
    const auto plaster = [](const Vec3& p) { return 1.15f - std::max(0.f, noise(p) - .62f) * 3; };
    const auto worn = [](const Vec3& p) { return (noise(p) - .62f) * 2.f; };
    // rings of the ground, from the center out: until where, and made of what
    const struct {
        float until;
        int material;
        float scale;
    } rings[] = {{arena.zone - 14, d.material("Stone_Old_Floor_M0_MI"), 215}, {arena.zone, d.paint({.10f, .62f, .55f}), 100},
        {arena.zone + 70, d.material("Stone_M2_MI"), 218}, {1270, d.material("Brick_M6_HerringBoneAsphalt_MI"), 300},
        {1340, d.material("Stone_M2_MI"), 218}, {arena.radius + 60, d.material("Stone_M4_StoneTileMossBlend"), 218},
        {arena.radius + 900, d.material("Stone_M6_LargeBricks_MI"), 225}};
    float from = 0;
    for (const auto& r : rings) {
        const float a = from, b = r.until;
        d.sheet(96, std::max(1, int((b - a) / 110)), r.material, r.scale, true, [a, b](float u, float v) {
            const float q = a + (b - a) * v;
            return Vec3{std::cos(u * kTau) * q, std::sin(u * kTau) * q, 0};
        }, worn);
        from = b;
    }
    // the round wall: stone at the foot, and the plaster above it goes down behind, to leave no gap
    const auto wall = [&](float lo, float hi, float out, const char* material, float scale, bool painted) {
        const float r = arena.radius + out;
        const auto at = [=](float u, float v) { return Vec3{std::cos(u * kTau) * r, std::sin(u * kTau) * r, lo + (hi - lo) * v}; };
        if (painted) d.sheet(256, 6, d.material(material), scale, false, at, plaster);
        else d.sheet(192, 2, d.material(material), scale, false, at, worn);
    };
    wall(0, 96, 0, "Stone_M6_LargeBricks_MI", 225, false);
    wall(50, 400, 8, "Plaster_M0_WallPeelingBrickOld_MI", 333, true);
    for (const ArenaPiece& q : arena.pieces) if (!q.model.empty()) d.put(q);
    ascent.collision.prepare();
}
