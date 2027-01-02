// The guides: where a body rests, the line at the height of its head, the routes, which angle comes next, how the crosshair was when it opened, and the
// levels that come out of the results.
#include "game/player/movement.h"
#include "trainer/angles.h"
#include "trainer/cards.h"
#include "trainer/content.h"
#include "trainer/head_line.h"
#include "trainer/history.h"
#include "trainer/lesson.h"
#include "trainer/rest.h"
#include "trainer/route.h"
#include "trainer/room.h"
#include "trainer/route_drill.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

using namespace trainer;
static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL %s\n", what), failures++;
}

// Steps up along +x from a place, as wide as they are told, between two walls.
static void stairs(World& w, float x, float y, float rise, float run, int steps) {
    for (int k = 0; k < steps; k++) w.add({{x + float(k) * run, y - 150, -50}, {x + float(k + 1) * run, y + 150, rise * float(k + 1)}});
    w.add({{x + float(steps) * run, y - 150, -50}, {x + float(steps) * run + 500, y + 150, rise * float(steps)}});
    w.add({{x - 400, y + 150, -50}, {x + float(steps) * run + 500, y + 190, 900}});
}

static World world() {
    World w;
    w.add({{-3000, -4000, -50}, {4000, 4000, 0}});
    stairs(w, 0, 0, 18, 30, 12);
    stairs(w, 0, -1000, 20, 30, 12);
    // a ramp: 20 degrees
    const float high = 1000 * std::tan(20 * kDegree);
    const Vec3 a{0, -2150, 0}, b{0, -1850, 0}, c{1000, -2150, high}, d{1000, -1850, high};
    w.add(a, b, c);
    w.add(b, d, c);
    w.add({{-300, -1850, -50}, {1300, -1810, 900}});
    w.add({{1000, -2150, high - 30}, {1300, -1850, high}});
    // a box against a wall
    w.add({{-2000, 1500, -50}, {-500, 1540, 600}});
    w.add({{-1400, 1300, 0}, {-1100, 1500, 110}});
    // a wall that ends, with a place behind it
    w.add({{1800, 1000, 0}, {1840, 3000, 400}});
    w.prepare();
    return w;
}

static std::shared_ptr<const Ways> waysIn(const World& w) {
    auto r = std::make_shared<Ways>();
    r->find(w, {{-1000, 0, 1}});
    return r;
}

// Walks along a wall with the rules of the player, and looks how far its head is from the line.
static float worstAlong(const World& w, const HeadLine& line, Vec3 from, float until, const Vec3& wall) {
    MovementSettings mov;
    Player p;
    p.pos = from;
    Command c;
    c.forward = 1;
    c.walk = true;
    c.yaw = 0;
    float worst = -1;
    int looked = 0;
    for (int k = 0; k < 4000 && p.pos.x < until; k++) {
        stepMovement(p, c, mov, w, 1.f / 128);
        // stops now and then: the line is for who stands there
        if (k % 64 != 63) continue;
        const auto there = rest(w, p.pos, 20, 40);
        if (!there) continue;
        float best = 1e9f;
        for (const HeadLine::Piece& q : line.pieces()) {
            if (dot(q.n, wall) < .9f) continue;
            const Vec3 d = q.b - q.a;
            const float t = (there->x - q.a.x) / (d.x == 0 ? 1e-6f : d.x);
            if (t < 0 || t > 1 || std::fabs(q.a.y - there->y) > 60) continue;
            best = std::min(best, std::fabs(q.a.z + d.z * t - (there->z + 155)));
        }
        if (best > 1e8f) continue;
        looked++;
        worst = std::max(worst, best);
    }
    return looked < 5 ? 1e9f : worst;
}

static void bodies(const World& w) {
    const auto flat = rest(w, {-1000, 0, 30});
    check(flat && std::fabs(flat->z) < .5f, "on a flat floor it stands on it");
    const auto stair = rest(w, {135, 0, 90});
    check(stair && stair->z > 90 + 1, "on stairs it stands higher than the step under its middle");
    check(!rest(w, {-1000, 0, 300}), "there is no floor that far down");
    check(!rest(w, {-1000, 1520, 1}), "and nobody stands inside a wall");
    const Vec3 eye{-1000, 0, 175};
    const Off off = offFrom(eye, 0, 0, {0, 176.327f, 175});
    check(std::fabs(off.side - 10) < .1f && std::fabs(off.height) < .01f, "right is positive");
    check(offFrom(eye, 0, 0, {0, 0, 275}).height > 5, "and up too");
}

static void line(const World& w, const std::shared_ptr<const Ways>& ways) {
    HeadLine l;
    l.begin(ways, 155);
    for (const Vec3& at : {Vec3{0, 0, 0}, Vec3{0, -2000, 0}, Vec3{-1000, 1200, 0}})
        for (int k = 0; k < 4000 && l.work(w, at, 50); k++) {}
    check(l.pieces().size() > 100, "there is a line on the walls");
    const Vec3 south{0, -1, 0};
    const float easy = worstAlong(w, l, {-300, 105, 1}, 800, south), steep = worstAlong(w, l, {-300, -895, 1}, 700, south), ramp = worstAlong(w, l, {-250, -1895, 1}, 1200, south);
    std::printf("the line next to a head, at worst: %.1f cm on stairs, %.1f on steep ones, %.1f on a ramp\n", double(easy), double(steep), double(ramp));
    check(easy < 2, "on stairs the line is where the head is");
    check(steep < 2, "on steep ones too");
    check(ramp < 2, "and on a ramp");
    // the wall behind the box has both lines; in front of the box there is the one of the floor
    bool low = false, high = false, side = false;
    for (const HeadLine::Piece& p : l.pieces()) {
        const bool behind = p.a.x > -1390 && p.b.x < -1110 && std::fabs(p.a.y - 1500) < 3;
        if (behind && std::fabs(p.a.z - 265) < 2) high = true;
        if (std::fabs(p.a.y - 1500) < 3 && p.a.x < -1500 && std::fabs(p.a.z - 155) < 1) low = true;
        side |= p.a.z > 200 && !p.box && std::fabs(p.a.y - 1500) < 3;
    }
    check(low && high, "a wall with a box has the line of the floor and the one of the box");
    check(!side, "and the one of the box is known as such");
    l.look(w, {-1000, 1000, 175});
    for (int k = 0; k < 40; k++) l.look(w, {-1000, 1000, 175});
    int seen = 0;
    for (const size_t i : l.around({-1000, 1000, 0}, 2600)) seen += l.pieces()[i].seen;
    check(seen > 10, "some of it is in sight");
    for (const HeadLine::Piece& p : l.pieces())
        if (p.seen && dot(Vec3{-1000, 1000, 175} - p.a, p.n) < 0) return check(false, "nobody sees a wall from behind");
}

static Route twoAngles() {
    Route r;
    r.title = "Two corners";
    r.map = "Ascent";
    r.advice.goal = "Crosshair first";
    r.advice.todo = {"Look", "Then step out"};
    Angle a;
    a.id = "a1";
    a.stand = {1500, 720, 0};
    a.enemy = {2600, 1500, 0};
    a.chance = 100;
    a.callout = "Behind the wall";
    a.why = "You died here";
    r.angles.push_back(a);
    a.id = "a2";
    a.stand = {1770, 480, 0};
    a.enemy = {2200, 2600, 0};
    a.crouched = true;
    a.chance = 0;
    a.walk = {{1600, 600, 0}};
    a.at = 5000;
    a.spot = "s1";
    r.angles.push_back(a);
    return r;
}

static void routes(const World& w, const std::shared_ptr<const Ways>& ways) {
    const Route r = twoAngles();
    Route q;
    std::string error;
    check(readRoute(q, routeText(r), error) && error.empty(), "a route that was written can be read");
    check(routeText(q) == routeText(r), "and it is the same");
    check(q.angles.size() == 2 && q.angles[1].crouched && q.angles[1].walk.size() == 1 && q.angles[1].at == 5000 && q.angles[0].why == "You died here", "with everything in it");
    std::string t = routeText(r);
    check(readRoute(q, "\xef\xbb\xbf# a note\n" + t + "\n\n", error), "notes, a mark at the start and empty lines are fine");
    check(readRoute(q, t.substr(0, t.find("angle a1")) + "color blue\n" + t.substr(t.find("angle a1")), error), "an unknown line is skipped");
    check(!readRoute(q, t.substr(0, t.rfind("end")), error) && error.find("end") != error.npos, "a cut one is refused");
    std::string bad = t;
    bad.replace(bad.find("route 1"), 7, "route 2");
    check(!readRoute(q, bad, error) && error.find("newer") != error.npos, "and a newer one");
    bad = t;
    bad.replace(bad.find("angle a2"), 8, "angle a1");
    check(!readRoute(q, bad, error), "two angles with the same id");
    bad = t;
    bad.replace(bad.find("stand 1500.0"), 12, "stand nan");
    check(!readRoute(q, bad, error) && error.find("line") != error.npos, "and what is not a number, with its line");
    check(r.freshId() == "a3", "a new angle has its own id");
    q = r;
    q.angles[0].stand.z = 40;
    check(settleRoute(q, w, error) && std::fabs(q.angles[0].stand.z) < 1, "a place a little off is put on the floor");
    q.angles[0].enemy.z = 500;
    check(!settleRoute(q, w, error), "and one far from it is refused");

    DrillPlan plan;
    plan.title = "B";
    plan.map = "Ascent";
    plan.start = {1000, 500, 1};
    DrillSpot s;
    s.pos = {2600, 1500, 0};
    plan.spots.push_back(s);
    s.pos = {1500, 1200, 0};
    plan.spots.push_back(s);
    const Route made = routeFrom(plan, w, *ways);
    check(made.angles.size() == 2 && std::fabs(made.angles[0].enemy.x - 1500) < 1, "from a drill: the nearest place first");
    const Angle& last = made.angles.back();
    check(inSight(w, last.stand + Vec3{0, 0, 175}, last.enemy), "and each one is seen from where one stands for it");
}

// Somebody who walks from one place to another, looking at something.
static Recorder::Me at(const Vec3& feet, const Vec3& vel, const Vec3& look) {
    Recorder::Me me;
    me.feet = feet;
    me.vel = vel;
    me.yaw = yawTo(feet, look);
    me.pitch = pitchTo(feet + Vec3{0, 0, 175}, look);
    return me;
}

static void angles(const World& w) {
    AngleWatch a;
    const std::vector<AnglePlace> places{{"a1", "", {2600, 1500, 0}, false, false}, {"a2", "", {2600, 3200, 0}, false, false}};
    a.start(places);
    check(a.next() == 0u, "the first angle comes first");
    // out from behind the wall with the crosshair on the head
    const Vec3 head{2600, 1500, 155};
    for (float y = 1400; y > 400; y -= 2) a.step(w, at({1500, y, 0}, {0, -256, 0}, head), kStep);
    check(a.tries()[0].done && a.tries()[0].good && a.tries()[0].aimed == Aimed::Before, "the crosshair was there before: a good one");
    check(a.tries()[0].distance > 10 && a.tries()[0].distance < 15, "with how far he was");
    check(a.takeDone().size() == 1 && a.takeDone().empty(), "and it is told once");
    a.start(places);
    for (float y = 1400; y > 400; y -= 2) a.step(w, at({1500, y, 0}, {0, -256, 0}, {2600, 1500, 60}), kStep);
    check(a.tries()[0].done && !a.tries()[0].good && a.tries()[0].heightCm < -60, "too low is not good, and it says by how much");
    a.start(places);
    int k = 0;
    for (float y = 1400; y > 400; y -= 2) a.step(w, at({1500, y, 0}, {0, -256, 0}, a.tries()[0].opened && ++k > 13 ? head : Vec3{2600, 900, 155}), kStep);
    check(a.tries()[0].aimed == Aimed::After && a.tries()[0].late && *a.tries()[0].late > 90 && *a.tries()[0].late < 120 && a.tries()[0].good, "a tenth of a second after is still good");
    a.start(places);
    k = 0;
    for (float y = 1400; y > 500; y -= 2) a.step(w, at({1500, y, 0}, {0, -256, 0}, a.tries()[0].opened && ++k > 60 ? head : Vec3{2600, 900, 155}), kStep);
    check(a.tries()[0].aimed == Aimed::After && !a.tries()[0].good, "half a second after is not");

    NextAngle n;
    const std::vector<Vec3> heads{{2600, 1500, 155}, {2200, 2600, 155}, {-2500, 3000, 155}};
    std::optional<size_t> which;
    for (int i = 0; i < 128; i++) which = n.step(w, {1500, 980, 0}, 175, {0, -300, 0}, 0, heads, kStep);
    check(which == 0u, "going along the wall, the next one is the one that opens first");
    for (int i = 0; i < 128; i++) which = n.step(w, {1500, 300, 0}, 175, {0, -300, 0}, 0, heads, kStep);
    check(which != 0u, "and once it is in view it is not the next one any more");
}

static BotSkeleton skeleton() {
    BotSkeleton e;
    e.names = {"Root"};
    e.parents = {-1};
    e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 165}, {0, 0, 165}, 12}};
    const Bone o{{}, {}, {1, 1, 1}};
    for (auto& body : e.base) body = {o};
    e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
    return e;
}

static void drill(const World& w, const std::shared_ptr<const Ways>& ways) {
    Route r = twoAngles();
    RouteDrill d(r, "two.route", w, ways, {});
    Bots bots;
    bots.pilot = &d;
    bots.init(skeleton(), {});
    bots.reset(3);
    bots.rules = d.place().bots;
    bots.rules.shootBack = false;
    d.reset(3);
    check(!inSight(w, d.plan().start + Vec3{0, 0, 175}, r.angles[0].enemy), "it starts where the first angle is still hidden");
    check(d.plan().spots.size() == 1, "somebody is only at the angle that always has one");
    Player p;
    p.pos = d.plan().start;
    MovementSettings mov;
    const auto run = [&](const Vec3& to, const Vec3& look, float seconds) {
        for (int k = 0; k < int(seconds * 128) && !d.ended(); k++) {
            Command c;
            c.yaw = yawTo(p.pos, look);
            c.pitch = pitchTo(p.pos + Vec3{0, 0, p.eye}, look);
            const float way = yawTo(p.pos, to);
            if (flatDistance(p.pos, to) > 15) c.forward = std::cos(way - c.yaw), c.side = std::sin(way - c.yaw);
            c.walk = true;
            stepMovement(p, d.steer(c), mov, w, kStep);
            d.confine(p);
            bots.step(w, p, mov);
            Recorder::Me me;
            me.feet = p.pos;
            me.vel = p.vel;
            me.eye = p.eye;
            me.yaw = c.yaw;
            me.pitch = c.pitch;
            d.see(me);
        }
    };
    check(d.wait() > 0, "with a countdown");
    run(p.pos, {2600, 1500, 155}, 3.1f);
    check(d.wait() <= 0 && bots.list.size() == 30u && std::count_if(bots.list.begin(), bots.list.end(), [](const Bot& b) { return b.alive; }) == 1, "then it goes, with one enemy");
    check(!d.step().empty() && d.target(), "while learning it says what to do and where to aim");
    run(r.angles[0].stand, {2600, 1500, 155}, 6);
    check(d.angles().tries()[0].done && d.angles().tries()[0].good, "the first angle, with the crosshair on it");
    check(d.next() == 1u, "then comes the second");
    Context c;
    const auto lines = d.lines("2027-01-02T10:00:00+02:00", c);
    check(lines.size() == 1 && lines[0].find("\"angle\":\"a1\"") != std::string::npos && lines[0].find("\"bot_there\":true") != std::string::npos && lines[0].find("\"level\":\"learn\"") != std::string::npos, "with its line for the results");
    for (int k = 0; k < 9 && bots.list[0].alive; k++) bots.shoot(bots.list[0].j.pos + Vec3{-300, 0, 115}, {1, 0, 0}, 20000);
    run(r.angles[1].stand, {2200, 2600, 115}, 8);
    check(d.ended() && d.ended()->won && d.ended()->how == "walked", "all of them seen and nobody left: it is over");
    check(!d.news().text.empty() && d.news().good, "and it says so");
    for (int k = 0; k < 128 * 3; k++) d.tick(kStep);
    check(d.over(), "then comes another round");

    std::map<std::string, Known> known;
    known["a1"].level = Grade::Test;
    known["a2"].level = Grade::Test;
    RouteDrill t(r, "two.route", w, ways, known);
    t.reset(1);
    check(!t.helps() && t.marks().empty() && t.step().empty() && !t.target(), "in the test nothing helps");
}

// What a lesson shows has to be right when somebody does the same.
static void learn() {
    const World w = roomWorld();
    for (const LessonInfo& info : lessons()) {
        int right = 0, tries = 0;
        std::string why;
        for (unsigned seed = 1; seed <= 12; seed++) {
            LessonDrill d(info.id, Part::Practice, w);
            Bots bots;
            bots.pilot = &d;
            bots.init(skeleton(), {});
            bots.reset(seed);
            d.reset(seed);
            Player p;
            p.pos = d.plan().start;
            p.onGround = true;
            float yaw = d.plan().yaw, pitch = 0, next = 0, last = -9, now = 0;
            MovementSettings mov;
            Puppet hands;
            bool plays = false;
            for (int k = 0; k < 128 * 24 && !d.ended(); k++, now += kStep) {
                bots.rules = d.place().bots;
                bots.rules.shootBack = false;
                Recorder::Me me;
                me.feet = p.pos;
                me.vel = p.vel;
                me.eye = p.eye;
                me.height = p.height;
                me.yaw = yaw;
                me.pitch = pitch;
                d.see(me);
                Command c;
                if (d.wait() <= 0) {
                    if (!std::exchange(plays, true)) hands.play(d.show());
                    const Puppet::Does q = hands.step(w, me, d.remaining(), kStep);
                    yaw = q.yaw;
                    pitch = q.pitch;
                    c.forward = q.forward;
                    c.side = q.side;
                    c.walk = q.walk;
                    c.crouch = q.crouch;
                    if (q.fire && now >= next) {
                        next = now + .1f;
                        d.fired(now - std::exchange(last, now) > .2f, std::hypot(p.vel.x, p.vel.y) > 148);
                        bots.shoot(p.pos + Vec3{0, 0, p.eye}, heading(yaw, pitch), 20000);
                    }
                }
                c.yaw = yaw;
                c.pitch = pitch;
                stepMovement(p, d.steer(c), mov, w, kStep);
                d.confine(p);
                bots.step(w, p, mov);
            }
            tries++;
            right += d.ended() && d.ended()->won;
            if (!d.ended() || !d.ended()->won) why = d.summary();
        }
        if (right < tries) std::printf("  %s: %d of %d, %s\n", info.id, right, tries, why.c_str());
        check(right == tries, "what a lesson shows passes its own test");
        LessonDrill d(info.id, Part::Demo, w);
        d.reset(1);
        check(!d.card.advice.todo.empty() && !d.card.advice.avoid.empty() && !d.card.title.empty(), "with what to do and what not to");
    }
    LessonDrill t("slice", Part::Test, w);
    t.reset(1);
    check(!t.helps() && t.step().empty() && t.marks().empty() && t.counts, "its test helps with nothing, and counts");
}

static std::string lineOf(const char* time, const char* level, bool good) {
    Context c;
    c.mode = "route";
    c.source = "two.route";
    AngleTry t;
    t.opened = true;
    t.good = good;
    return angleLine(time, c, {"a1", "A \"Wine\"", {1, 2, 3}, false, true}, t, level);
}

static void history() {
    check(weekOf(dayOf(wallSeconds("2027-01-02T21:14:05+02:00"))) == "2026-W53", "the week of a date");
    check(weekOf(dayOf(wallSeconds("2024-12-30T00:00:00Z"))) == "2025-W01", "and one that is already of the next year");
    check(dateOf(dayOf(wallSeconds("2027-01-02T21:14:05+02:00"))) == "2027-01-02", "and back to the date");
    check(wallSeconds("yesterday") < 0, "what is not a time");
    History h;
    check(h.add(lineOf("2027-01-02T10:00:00+02:00", "learn", true)) && h.lines().size() == 1, "a line of the results is read");
    const History::Line& l = h.lines()[0];
    check(h.is(l, "kind", "angle") && h.word(l, "callout") == "A \"Wine\"" && h.number(l, "bot_there") == 1 && h.number(l, "ms_late") == History::kNone && h.number(l, "enemy_z") == 3, "with its values");
    check(!h.add("{\"v\":1,\"kind\":\"ang") && !h.add("nothing") && h.lines().size() == 1, "one that is cut is not");

    for (const int d : {2, 3}) h.add(lineOf(d == 2 ? "2027-01-02T10:01:00+02:00" : "2027-01-02T10:02:00+02:00", "learn", true));
    auto k = levelsOf(h, "angle", "two.route", "angle");
    check(k["a1"].level == Grade::Fade && k["a1"].tries == 3, "three right in a row: the next level");
    check(levelsOf(h, "angle", "other.route", "angle").empty(), "and only of its own route");

    std::vector<Try> t(3, {10, Grade::Learn, true});
    t.insert(t.end(), 3, {10, Grade::Fade, true});
    t.insert(t.end(), 3, {10, Grade::Test, true});
    Known n = knownFrom(t);
    check(n.learned && n.due == 11, "the test too: it is learned, and comes back tomorrow");
    t.push_back({10, Grade::Test, true});
    check(knownFrom(t).due == 11, "once more on the same day changes nothing");
    t.push_back({11, Grade::Test, true});
    check(knownFrom(t).due == 14, "right the day after: in three days");
    t.push_back({14, Grade::Test, true});
    check(knownFrom(t).due == 21, "then in seven");
    t.push_back({21, Grade::Test, false});
    n = knownFrom(t);
    check(!n.learned && n.level == Grade::Fade, "missed: it starts over");
    t.assign(3, {10, Grade::Learn, true});
    t.insert(t.end(), 2, {10, Grade::Fade, false});
    check(knownFrom(t).level == Grade::Learn, "two wrong in a row: the level before");
}

static void cards() {
    const Card* c = findCard("retake");
    check(c && c->title == "Retake" && c->advice.todo.size() == 2 && !c->advice.avoid.empty(), "what to do in a retake");
    check(!findCard("nothing"), "and nothing for what is not there");
    Advice own;
    own.avoid = "Mine";
    check(cardFor("route", "A Main", own).advice.avoid == "Mine" && cardFor("route", "A Main", own).title == "A Main" && !cardFor("route", "A Main", own).advice.todo.empty(), "what the file says goes before");
    check(adviceFor({false, true, "B", 0, 3}).goal == "Your spike is down on B.", "a drill says what it is");
    check(fileNameFor("A Main, to site!") == "a-main-to-site" && fileNameFor("\xd8\xb9") == "new", "names of files are plain");
    check(written(-0.01f) == "0.0" && written(-1.25f, 2) == "-1.25", "numbers are written plainly");
}

int main() {
    std::string texts;
    check(readWholeFile(CONTENT_FILE, texts) && loadContent(texts, "nowhere").empty(), "the texts of the program");
    const World w = world();
    const auto ways = waysIn(w);
    check(ways->size() > 1000, "the map was walked");
    bodies(w);
    line(w, ways);
    routes(w, ways);
    angles(w);
    drill(w, ways);
    learn();
    history();
    cards();
    if (!failures) std::printf("All good\n");
    return failures;
}
