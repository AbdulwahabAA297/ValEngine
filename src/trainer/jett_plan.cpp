#include "trainer/jett_plan.h"
#include "trainer/rest.h"
#include <algorithm>

namespace trainer {

namespace {
    constexpr float kStepTime = 1.f / 128;
}

JettPlan::JettPlan() {
    // once, somewhere empty: the dash takes a second to get ready
    World floor;
    floor.add({{-100, -100, -50}, {100, 100, 0}});
    floor.prepare();
    Player p;
    p.onGround = true;
    AbilityInput in;
    in.clicked[AbilityE] = true;
    for (int k = 0; k < 140; k++) {
        primed_.step(in, p, floor, kStepTime);
        in.clicked = {};
    }
    primed_.events.clear();
}

DashPlan JettPlan::run(const World& world, Player p, Command moves, const MovementSettings& mov, bool up, bool dashes) const {
    constexpr float kUp = .36f, kDashes = .6f, kMost = 4;  // seconds: of the updraft until its top, of the dash, and of all of it
    Jett j = primed_;
    DashPlan r;
    r.path.push_back(p.pos);
    AbilityInput in;
    moves.jump = false;
    float since = 0, dashAt = up ? kUp : 0;
    bool dashed = false;
    const Vec3 from = p.pos;
    for (int k = 0; since < kMost; k++) {
        in = {};
        in.moves = moves;
        in.look = heading(moves.yaw, moves.pitch);
        in.eye = p.pos + Vec3{0, 0, p.eye};
        in.clicked[AbilityQ] = up && k == 0;
        in.clicked[AbilityE] = dashes && !dashed && since >= dashAt - 1e-4f;
        dashed |= in.clicked[AbilityE];
        // first the keys, as the program does it: a step of the feet, and then the one of the abilities
        Command c = moves;
        j.push(c, p, world, kStepTime);
        stepMovement(p, c, mov, world, kStepTime);
        j.step(in, p, world, kStepTime);
        since += kStepTime;
        if (k % 4 == 3) r.path.push_back(p.pos);
        if (dashed && since < dashAt + .45f && dot(p.wall, p.wall) > 400 * 400) r.wall = true;
        if (p.onGround && since > (dashes ? dashAt + kDashes : .5f)) break;
        if (p.pos.z < from.z - 2500) {
            r.falls = true;
            break;
        }
    }
    r.path.push_back(p.pos);
    r.land = p.pos;
    r.length = flatDistance(from, p.pos);
    r.seconds = since;
    return r;
}

DashPlan JettPlan::dash(const World& world, const Player& from, const Command& moves, const MovementSettings& mov, bool updraft) const { return run(world, from, moves, mov, updraft, true); }

DashPlan JettPlan::updraft(const World& world, const Player& from, const Command& moves, const MovementSettings& mov) const { return run(world, from, moves, mov, true, false); }

SmokePlan JettPlan::smoke(const World& world, const Player& from, const Vec3& look, bool bends) const {
    Jett j = primed_;
    SmokePlan r;
    AbilityInput in;
    in.eye = from.pos + Vec3{0, 0, from.eye};
    in.look = look;
    in.clicked[AbilityC] = true;
    r.path.push_back(in.eye);
    for (int k = 0; k < 128 * 3; k++) {
        in.down[AbilityC] = bends;
        j.step(in, from, world, kStepTime);
        in.clicked = {};
        r.seconds += kStepTime;
        if (!j.clouds.empty()) {
            r.center = j.clouds.front().center;
            r.path.push_back(r.center);
            return r;
        }
        if (!j.thrown.empty() && k % 4 == 3) r.path.push_back(j.thrown.front().pos);
    }
    r.center = r.path.back();
    return r;
}

bool smokeHides(const Vec3& center, float radius, const Vec3& from, const Vec3& to) {
    const Vec3 d = to - from, c = center - from;
    const float n = dot(d, d), t = n > 0 ? std::clamp(dot(c, d) / n, 0.f, 1.f) : 0;
    const Vec3 off = c - d * t;
    return dot(off, off) < radius * radius;
}

Exposure exposure(const World& world, const Vec3& feet, const std::vector<Vec3>& places, const std::vector<World::Veil>& smokes) {
    constexpr float kClose = 180, kMost = 7000, kApart = 11;  // cm and degrees
    Exposure e;
    const Vec3 head = feet + Vec3{0, 0, 155}, chest = feet + Vec3{0, 0, 115};
    std::vector<std::pair<float, float>> ways;  // degrees and cm
    for (size_t i = 0; i < places.size(); i++) {
        const float away = flatDistance(places[i], feet);
        if (away < kClose || away > kMost) continue;
        const Vec3 eye = places[i] + Vec3{0, 0, 175};
        if (!world.sees(eye, head) && !world.sees(eye, chest)) continue;
        if (std::any_of(smokes.begin(), smokes.end(), [&](const World::Veil& v) { return smokeHides(v.center, v.radius, eye, head); })) continue;
        e.seen.push_back(i);
        ways.emplace_back(yawTo(feet, places[i]) / kDegree, away);
    }
    // places behind each other are the same way to look
    std::sort(ways.begin(), ways.end());
    for (size_t i = 0; i < ways.size(); i++) e.angles += i == 0 || ways[i].first - ways[i - 1].first > kApart;
    if (e.angles > 1 && ways.front().first + 360 - ways.back().first <= kApart) e.angles--;
    return e;
}

}
