#include "trainer/utility.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    using O = Object;
    constexpr Ability kAbilities[]{
        // smokes
        {"Cloudburst", O::Smoke, 335, 0, 0xb9cfdc, 2.5f}, {"Dark Cover", O::Smoke, 410, 0, 0x3d2f63, 15}, {"Sky Smoke", O::Smoke, 415, 0, 0xa06a45, 19.25f},
        {"Nebula", O::Smoke, 475, 0, 0x5b3f8f, 14}, {"Cove", O::Smoke, 450, 0, 0x3c8fa8, 15}, {"Poison Cloud", O::Smoke, 450, 0, 0x3f8f4a, 15},
        {"Ruse", O::Smoke, 400, 0, 0xb06aa0, 15}, {"Waveform", O::Smoke, 410, 0, 0x3aa9a0, 18}, {"Viper's Pit", O::Smoke, 900, 0, 0x3f8f4a, 15},
        // flashes
        {"Flashpoint", O::Flash, 0, 0, 0xffc56a, 1}, {"Curveball", O::Flash, 0, 0, 0xffd28a, .7f}, {"Blindside", O::Flash, 0, 0, 0xa7b6ff, .6f}, {"Guiding Light", O::Flash, 0, 0, 0xc9ff9a, 2},
        {"Leer", O::Flash, 0, 0, 0xb67aff, 2}, {"FLASH/DRIVE", O::Flash, 0, 0, 0x9adfff, 1.6f}, {"Arc Rose", O::Flash, 0, 0, 0xff8aa8, 2}, {"Paranoia", O::Flash, 0, 0, 0x5b3f8f, 2},
        // what burns
        {"Incendiary", O::Molly, 450, 0, 0xff7a2a, 7}, {"Hot Hands", O::Molly, 450, 0, 0xff8a2a, 4}, {"Snake Bite", O::Molly, 450, 0, 0x6ad04a, 6.5f}, {"Nanoswarm", O::Molly, 450, 0, 0xffd34a, 4.5f},
        {"Mosh Pit", O::Molly, 620, 0, 0x8fd04a, 4}, {"FRAG/MENT", O::Molly, 400, 0, 0xc07aff, 4}, {"Paint Shells", O::Molly, 500, 0, 0xffa02a, 1}, {"Shock Bolt", O::Molly, 400, 0, 0x6ab8ff, .5f},
        {"Aftershock", O::Molly, 260, 0, 0xff9a4a, 2.2f},
        // what slows
        {"Slow Orb", O::Slow, 600, 0, 0x7fe0ff, 7}, {"Saturate", O::Slow, 600, 0, 0x8f9aff, 5}, {"Chokehold", O::Slow, 480, 0, 0x8a7ad0, 5}, {"GravNet", O::Slow, 600, 0, 0x7fd0c0, 4},
        // what tells where people are
        {"Recon Bolt", O::Recon, 3000, 0, 0x5aa8ff, 2}, {"Owl Drone", O::Recon, 0, 0, 0x5aa8ff, 7}, {"Haunt", O::Recon, 2200, 0, 0x9a7aff, 2}, {"ZERO/POINT", O::Recon, 1500, 0, 0x8aa0ff, 15},
        // walls
        {"Barrier Orb", O::Barrier, 0, 320, 0x9fe6ee, 40}, {"Fast Lane", O::Barrier, 0, 420, 0x6a8cff, 6}, {"Blaze", O::Barrier, 0, 450, 0xff8a3a, 8}, {"Toxic Screen", O::Barrier, 0, 700, 0x3f8f4a, 15},
        {"High Tide", O::Barrier, 0, 500, 0x3c8fa8, 15}, {"Cosmic Divide", O::Barrier, 0, 2000, 0x5b3f8f, 21}, {"Double Tap", O::Barrier, 0, 250, 0xffd34a, 12},
        // what waits
        {"Turret", O::Trap, 30, 110, 0xffd34a, 0}, {"Alarmbot", O::Trap, 30, 35, 0xffd34a, 0}, {"Trapwire", O::Trap, 10, 60, 0xd8d8e0, 0}, {"Cyber Cage", O::Trap, 30, 12, 0x6ac8e0, 0},
        {"Trademark", O::Trap, 30, 30, 0xe0c890, 0}, {"Sonic Sensor", O::Trap, 20, 20, 0xffc070, 0}, {"Barrier Mesh", O::Trap, 30, 60, 0xffc070, 0},
        // the rest
        {"M-pulse", O::Heal, 500, 0, 0x5ae0a8, 5}, {"Healing Orb", O::Heal, 60, 0, 0x9fffd0, 5}, {"Regrowth", O::Heal, 60, 0, 0x9fe06a, 5},
        {"Fault Line", O::Other, 0, 0, 0xffa04a, 6}, {"Rolling Thunder", O::Other, 0, 0, 0xffa04a, 7}, {"Relay Bolt", O::Other, 500, 0, 0x6a8cff, 1}, {"Lockdown", O::Other, 3250, 0, 0xffd34a, 13},
        {"Meddle", O::Other, 500, 0, 0xd07ac0, 5}, {"Refract", O::Other, 0, 0, 0xd0a0ff, 10}, {"Bassquake", O::Other, 0, 0, 0x3aa9a0, 9}, {"Convergent Paths", O::Other, 0, 0, 0xd0a0ff, 3},
    };
    constexpr float kOfKind[]{410, 0, 450, 600, 0, 0, 30, 500, 0};  // when nobody knows more
    constexpr unsigned kColorOf[]{0x8a90a0, 0xffffff, 0xff7a2a, 0x7fe0ff, 0x5aa8ff, 0x9fb8d0, 0xe0c890, 0x5ae0a8, 0xe8e0ff};
    constexpr float kPiece = 260;  // of the wall of Sage, as the replays have them

    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    float towards(const Vec3& a, const Vec3& b) { return std::atan2(b.y - a.y, b.x - a.x); }

    // From 0 to 1 while it opens, 1 while it is there, and back to 0 before it ends.
    float openness(const Object& o, double ms, float opens, float closes) {
        const float in = float(ms - o.from) / 1000, out = float(o.until - ms) / 1000;
        return std::clamp(std::min(in / opens, out / closes), 0.f, 1.f);
    }
    float cloudRadius(const Object& o, double ms) {
        const float k = openness(o, ms, .35f, .25f);
        return radiusOf(o) * k * k * (3 - 2 * k);
    }
}

const Ability* abilityNamed(std::string_view name) {
    const auto i = std::find_if(std::begin(kAbilities), std::end(kAbilities), [&](const Ability& a) { return name == a.name; });
    return i == std::end(kAbilities) ? nullptr : i;
}

float radiusOf(const Object& o) {
    if (o.radius > 0) return o.radius;
    const Ability* a = abilityNamed(o.name);
    return a && a->radius > 0 ? a->radius : kOfKind[size_t(o.kind)];
}

std::vector<WallPiece> wallOf(std::span<const Object> all, size_t which) {
    const Object& o = all[which];
    const auto sibling = [&](const Object& q) { return &q != &o && q.name == o.name && q.who == o.who && std::abs(q.from - o.from) < 120; };
    // the way it was drawn with: its own, or the one of what was thrown with it
    const Object* drawn = o.path.size() > 1 ? &o : nullptr;
    for (const Object& q : all)
        if (!drawn && sibling(q) && q.kind != Object::Barrier && q.path.size() > 1) drawn = &q;
    if (drawn) {
        std::vector<Vec3> line;
        for (const Waypoint& w : drawn->path)
            if (line.empty() || flat(line.back(), w.at) > 60) line.push_back(w.at);
        std::vector<WallPiece> r;
        for (size_t i = 1; i < line.size(); i++) {
            const Vec3 middle = (line[i - 1] + line[i]) * .5f;
            r.push_back({{middle.x, middle.y, std::min(line[i - 1].z, line[i].z) - 90}, towards(line[i - 1], line[i]), flat(line[i - 1], line[i]) + 6});
        }
        if (!r.empty()) return r;
    }
    // one piece of several, side by side: they are in line with the farthest one
    const Object* other = nullptr;
    for (const Object& q : all)
        if (sibling(q) && q.kind == Object::Barrier && (!other || flat(q.at, o.at) > flat(other->at, o.at))) other = &q;
    return {{o.at, other ? towards(o.at, other->at) : 0, kPiece}};
}

std::vector<Prop> propsAt(std::span<const Object> all, double ms) {
    std::vector<Prop> r;
    for (size_t i = 0; i < all.size(); i++) {
        const Object& o = all[i];
        constexpr double kPops = 160;  // ms the light of a flash is seen
        if (ms < o.begins() || ms > o.until + (o.kind == Object::Flash ? kPops : 0)) continue;
        const Ability* a = abilityNamed(o.name);
        const unsigned color = a ? a->color : kColorOf[size_t(o.kind)];
        const Vec3 at = o.place(ms);
        const size_t first = r.size();
        const auto add = [&](Prop p) {
            if (r.size() == first) p.object = int(i);
            r.push_back(p);
        };
        if (ms < o.from) {  // in the air
            add({.shape = Prop::Ball, .at = at, .radius = 11, .color = color, .glows = true});
            continue;
        }
        const float wide = radiusOf(o), high = a && a->height > 0 ? a->height : 60;
        const Vec3 floor = o.at + Vec3{0, 0, 3};
        switch (o.kind) {
        case Object::Smoke:
            if (const float now = cloudRadius(o, ms); now > 1) add({.shape = Prop::Cloud, .at = o.at, .radius = now, .color = color});
            break;
        case Object::Flash:
            if (ms <= o.until) add({.shape = Prop::Ball, .at = at, .radius = 14 + 3 * float(std::sin(ms * .05)), .color = color, .glows = true});
            else {
                const float k = float((ms - o.until) / kPops);
                add({.shape = Prop::Ball, .at = o.place(o.until), .radius = 30 + 130 * k, .color = 0xffffff, .alpha = .85f * (1 - k), .glows = true});
            }
            break;
        case Object::Molly:
        case Object::Slow:
        case Object::Heal: {
            const float now = wide * openness(o, ms, .25f, .3f);
            add({.shape = Prop::Disc, .at = floor, .radius = now, .color = color, .alpha = o.kind == Object::Molly ? .5f : .34f, .glows = o.kind == Object::Molly});
            add({.shape = Prop::Ring, .at = floor + Vec3{0, 0, 2}, .radius = now, .deep = 10, .color = color, .alpha = .9f, .glows = true});
            if (o.kind != Object::Molly) break;
            // flames that do not stand still
            for (int k = 0; k < 14; k++) {
                const float turn = float(k) * 2.39996f, away = now * std::sqrt((float(k) + .5f) / 14), beat = float(std::sin(ms * .011 + double(k) * 1.7));
                add({.shape = Prop::Box, .at = floor + Vec3{away * std::cos(turn), away * std::sin(turn), 0}, .wide = 16, .deep = 16, .tall = 34 + 20 * beat, .yaw = turn + float(ms) * .002f,
                    .color = color, .alpha = .55f, .glows = true});
            }
            break;
        }
        case Object::Recon: {
            add({.shape = Prop::Ball, .at = at, .radius = 12, .color = color, .glows = true});
            if (wide <= 0) break;
            // a wave goes out every so often, and gets lost long before its end
            const float k = float(std::fmod(std::max(0., ms - o.from), 900.) / 900), reach = std::min(wide, 1100.f);
            add({.shape = Prop::Ring, .at = at, .radius = 40 + (reach - 40) * k, .deep = 14, .color = color, .alpha = .7f * (1 - k), .glows = true});
            break;
        }
        case Object::Barrier: {
            const float up = std::max(.02f, openness(o, ms, .4f, .2f));
            const bool twoSided = o.name == "Fast Lane";  // one wall on each side of the way
            for (const WallPiece& w : wallOf(all, i))
                for (const float side : {-1.f, 1.f}) {
                    if (!twoSided && side > 0) break;
                    const Vec3 across{-std::sin(w.yaw), std::cos(w.yaw), 0};
                    add({.shape = Prop::Box, .at = w.at + across * (twoSided ? side * 190 : 0), .wide = w.wide, .deep = o.name == "Barrier Orb" ? 80.f : 14.f, .tall = high * up, .yaw = w.yaw, .color = color});
                }
            break;
        }
        case Object::Trap:
            add({.shape = Prop::Box, .at = {at.x, at.y, at.z - (high > 60 ? 48.f : 30.f)}, .wide = std::min(wide, 40.f), .deep = std::min(wide, 40.f), .tall = high, .yaw = .4f, .color = color});
            break;
        default:
            add({.shape = Prop::Ball, .at = at + Vec3{0, 0, 20}, .radius = 13, .color = color, .alpha = .8f, .glows = true});
            if (wide > 0 && wide < 1000) add({.shape = Prop::Ring, .at = floor, .radius = wide * openness(o, ms, .2f, .2f), .deep = 8, .color = color, .alpha = .6f, .glows = true});
        }
    }
    return r;
}

void addFigure(std::vector<Prop>& to, const Vec3& feet, float height, float yaw, float pitch, unsigned color, float alpha) {
    const float eye = 135 + (height - kCrouchedHeight);
    const auto box = [&](const Vec3& at, float wide, float deep, float tall) { to.push_back({.shape = Prop::Box, .at = at, .wide = wide, .deep = deep, .tall = tall, .yaw = yaw, .color = color, .alpha = alpha}); };
    const Vec3 side{-std::sin(yaw) * 13, std::cos(yaw) * 13, 0};
    box(feet + side, 18, 15, height * .44f);
    box(feet - side, 18, 15, height * .44f);
    box(feet + Vec3{0, 0, height * .44f}, 26, 46, eye - 22 - height * .44f);
    to.push_back({.shape = Prop::Ball, .at = feet + Vec3{0, 0, eye - 18}, .radius = 14, .color = color, .alpha = alpha + .1f});
    // to where it looks
    const Vec3 way{std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    for (int k = 1; k <= 3; k++) to.push_back({.shape = Prop::Ball, .at = feet + Vec3{0, 0, eye - 18} + way * (30.f * float(k)), .radius = 3, .color = color, .alpha = alpha, .glows = true});
}

std::vector<World::Veil> veilsAt(std::span<const Object> all, double ms) {
    std::vector<World::Veil> r;
    for (const Object& o : all)
        if (o.kind == Object::Smoke && ms >= o.from && ms < o.until - 250)
            if (const float now = cloudRadius(o, ms); now > 1) r.push_back({o.at, now});
    return r;
}

}
