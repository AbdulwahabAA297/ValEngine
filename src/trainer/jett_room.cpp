#include "trainer/jett_room.h"
#include "trainer/rest.h"
#include "trainer/room.h"

namespace trainer {

const std::vector<JettLesson>& jettLessons() {
    static const std::vector<JettLesson> all{
        {"jett-dash-in", "Dash in, and clear both sides", "Land with the crosshair on the first side, and then turn to the other one."},
        {"jett-peek-dash-out", "Peek, shoot, dash back", "The dash is ready before you peek, and you leave after the shot, hit or miss."},
        {"jett-smoke-peek", "Smoke, then dash into it", "One move: the smoke hides you for about two and a half seconds."},
        {"jett-updraft", "Updraft onto something", "Look at where you want to land before you go up."}};
    return all;
}

std::optional<Spot> jettLesson(const std::string& id, const World& room) {
    const JettPlan plan;
    const MovementSettings mov;
    Spot s;
    s.id = "lesson";
    for (const JettLesson& l : jettLessons())
        if (id == l.id) s.title = l.title, s.advice.goal = l.what;
    if (s.title.empty()) return {};
    Player p;
    p.onGround = true;
    Command c;
    c.forward = 1;
    if (id == "jett-updraft") {
        s.stand = Vec3{2890, 13400, 0};
        s.updraft = true;
        p.pos = *s.stand;
        s.dash = plan.updraft(room, p, c, mov).land;
        s.clear = {{4800, 12700, 0}, {3600, 11300, 0}};
        return s;
    }
    if (id == "jett-peek-dash-out") {
        s.side = "defense";
        s.stand = Vec3{420, 12090, 0};
        s.clear = {{2700, 11950, 0}};
        s.yaw = yawTo(*s.stand, s.clear[0]) / kDegree;
        p.pos = *s.stand;
        c.yaw = 222 * kDegree;
        s.dash = plan.dash(room, p, c, mov).land;
        return s;
    }
    s.stand = Vec3{240, 12070, 0};
    p.pos = *s.stand;
    s.dash = plan.dash(room, p, c, mov).land;
    s.clear = {{2000, 13050, 0}, {2100, 10900, 0}};
    if (id == "jett-smoke-peek") {
        s.pitch = -9;
        s.smokes = {plan.smoke(room, p, heading(0, s.pitch * kDegree), false).center};
    }
    return s;
}

}
