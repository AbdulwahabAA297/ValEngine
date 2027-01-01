#include "game/horde/horde.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
static int failures = 0;

static void verifies(const char* name, float v, float lo, float hi) {
    const bool ok = v >= lo && v <= hi;
    std::printf("%s %-52s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, v, lo, hi);
    failures += !ok;
}

int main() {
    const HordeArena arena = buildPlaza();
    World m;
    arena.addTo(m);
    m.prepare();
    const ArenaPaths paths(arena);
    int places = 0, closed = 0, wrong = 0;
    for (float x = -2700; x <= 2700; x += 75)
        for (float y = -2700; y <= 2700; y += 75) {
            const Vec3 p{x, y, 0};
            if (!paths.isFree(p)) continue;
            places++;
            closed += !paths.reaches(p);
            wrong += m.deeper(p + Vec3{0, 0, 2}, 42, 190).background > 1;
        }
    verifies("places to stand in the arena", float(places), 2500, 5000);
    verifies("all of them with a way to the center", float(closed), 0, 0);
    verifies("nobody stands inside a cover", float(wrong), 0, 0);
    BotSkeleton e;
    e.names = {"Root"};
    e.parents = {-1};
    e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 165}, {0, 0, 165}, 12}};
    const Bone o{{}, {}, {1, 1, 1}};
    for (auto& body : e.base) body = {o};
    e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});

    const MovementSettings mov;
    const char* names[] = {"mixed", "straight", "strafing", "jumping", "crouching", "stop and go", "circling"};
    for (int way = 0; way < kApproaches; way++) {
        Horde horde(arena);
        Bots b;
        b.pilot = &horde;
        b.init(e, {});
        b.rules.living = 6;
        b.rules.shootBack = false;
        b.rules.knowsPlayer = true;
        b.rules.respawn = .4f;
        b.reset(3);
        horde.reset(3);
        horde.approach = Approach(way);
        Player player;
        player.pos = {200, -150, 0};  // off the center, as it can be
        std::vector<float> age(6);
        std::vector<char> was(6);
        std::set<int> sides;
        float longest = 0, nearestStart = 1e9f, outside = 0, inAir = 0, crouched = 0, stopped = 0, seen = 0, looked = 0, lanes = 0, far = 0, sideways = 0, all = 0;
        for (int i = 0; i < 128 * 90; i++) {
            b.step(m, player, mov);
            for (size_t k = 0; k < b.list.size(); k++) {
                const Bot& q = b.list[k];
                const Vec3 d = q.j.pos;
                const float n = std::hypot(d.x, d.y), a = std::atan2(d.y, d.x);
                if (q.alive && !was[k]) {
                    age[k] = 0;
                    nearestStart = std::min(nearestStart, n);
                    sides.insert(int((a + 3.1415927f) / 6.2831853f * 8) % 8);
                }
                was[k] = q.alive;
                if (!q.alive) continue;
                longest = std::max(longest, age[k] += kStep);
                outside += n > arena.radius || q.j.pos.z < -5;
                const float across = std::fabs(q.j.vel.x * d.y - q.j.vel.y * d.x) / n;
                if (n > 1500) {
                    far++;
                    lanes += across > 200;
                }
                if (i % 16 == 0) {
                    looked++;
                    seen += !m.raycast(player.pos + Vec3{0, 0, 175}, q.j.pos + Vec3{0, 0, q.j.height - 30}).found;
                }
                all++;
                inAir += !q.j.onGround;
                crouched += q.j.height < 170;
                stopped += horizontalSpeed(q.j) < 100 && age[k] > .3f;
                sideways += across > 200;
            }
        }
        std::printf("-- %s: reached %d, air %.2f crouched %.2f stopped %.2f sideways %.2f far sideways %.2f seen %.2f longest %.1f\n", names[way], horde.reached(), inAir / all,
            crouched / all, stopped / all, sideways / all, lanes / far, seen / looked, longest);
        verifies("they keep coming", float(horde.reached()), 30, 400);
        verifies("nobody takes too long to get there (s)", longest, 2, 18);
        verifies("appear far away", nearestStart, 1800, 2700);
        verifies("come from every side", float(sides.size()), 8, 8);
        verifies("nobody leaves the arena", outside, 0, 0);
        verifies("the covers hide them only part of the time", seen / looked, .5f, .95f);
        if (way == int(Approach::Straight)) verifies("straight: few detours", sideways / all, 0, .35f);
        if (way == int(Approach::Strafing)) verifies("strafing: sideways most of the time", sideways / all, .5f, 1);
        if (way == int(Approach::Jumping)) verifies("jumping: a good part in the air", inAir / all, .3f, .9f);
        if (way == int(Approach::Crouching)) verifies("crouching: a good part crouched", crouched / all, .2f, .8f);
        if (way == int(Approach::StopAndGo)) verifies("stop and go: stops", stopped / all, .1f, .6f);
        if (way == int(Approach::Circling)) verifies("circling: sideways nearly always", sideways / all, .75f, 1);
    }
    // streak: grows with kills, ends when one gets there
    Horde horde(arena);
    Bots b;
    b.pilot = &horde;
    b.init(e, {});
    b.rules.living = 1;
    b.rules.shootBack = false;
    b.rules.knowsPlayer = true;
    Player player;
    int kills = 0;
    for (int i = 0; i < 128 * 60 && kills < 3; i++) {
        b.step(m, player, mov);
        if (b.list.empty() || !b.list[0].alive) continue;
        const Vec3 eye{0, 0, 175}, d = b.list[0].j.pos + Vec3{0, 0, 165} - eye;
        if (m.raycast(eye, eye + d).found) continue;
        kills += b.shoot(eye, d * (1 / std::sqrt(dot(d, d))), 20000).killed;
    }
    verifies("streak of three", float(horde.streak()), 3, 3);
    for (int i = 0; i < 128 * 30 && !horde.reached(); i++) b.step(m, player, mov);
    verifies("ends when one gets there", float(horde.streak()), 0, 0);
    verifies("the best one stays", float(horde.bestStreak()), 3, 3);
    player.pos = {900, 0, 0};
    player.vel = {500, 100, 0};
    horde.keepInside(player);
    verifies("the player stays in the middle", player.pos.x, arena.walk - 10, arena.walk);
    verifies("   without losing the other direction", player.vel.y + player.vel.x, 100, 100);
    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
