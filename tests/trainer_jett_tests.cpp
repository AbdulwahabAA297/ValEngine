// Jett's dash and smoke, before they are done: what is told has to be what happens. And the files of the spots, and finding a place from an idea.
#include "trainer/jett_plan.h"
#include "trainer/jett_room.h"
#include "trainer/ledges.h"
#include "trainer/rest.h"
#include "trainer/room.h"
#include "trainer/spot_drill.h"
#include "trainer/spot_finder.h"
#include <algorithm>
#include <cstdio>

using namespace trainer;
static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL %s\n", what), failures++;
}

// A way in from the left, a wall with a gap, and a site with a box and something high behind it.
static World world() {
    World w;
    w.add({{-4000, -3000, -50}, {4000, 3000, 0}});
    w.add({{0, -3000, 0}, {40, -250, 420}});
    w.add({{0, 250, 0}, {40, 3000, 420}});
    w.add({{1500, -700, 0}, {1700, -500, 110}});
    w.add({{2200, 600, 0}, {2700, 1100, 300}});
    w.add({{-2400, -1500, 0}, {-2200, -1300, 1200}});
    w.prepare();
    return w;
}

static constexpr float kStepNow = 1.f / 128;

// The same as the program does in each step.
static Vec3 really(const World& w, Player p, Command c, bool up) {
    Jett j;
    const MovementSettings mov;
    AbilityInput in;
    for (int k = 0; k < 134; k++) {
        in = {};
        in.clicked[AbilityE] = k == 0;
        Player still = p;
        j.step(in, still, w, kStepNow);
    }
    const float dashAt = up ? .36f : 0;
    bool dashed = false;
    for (float t = 0; t < 4; t += kStepNow) {
        in = {};
        in.moves = c;
        in.look = heading(c.yaw, c.pitch);
        in.eye = p.pos + Vec3{0, 0, p.eye};
        in.clicked[AbilityQ] = up && t == 0;
        in.clicked[AbilityE] = !dashed && t >= dashAt - 1e-4f;
        dashed |= in.clicked[AbilityE];
        Command pushed = c;
        j.push(pushed, p, w, kStepNow);
        stepMovement(p, pushed, mov, w, kStepNow);
        j.step(in, p, w, kStepNow);
        if (p.onGround && t + kStepNow > dashAt + .6f) break;
    }
    return p.pos;
}

static void dashes(const World& w) {
    const JettPlan plan;
    const MovementSettings mov;
    Player p;
    p.pos = {-1500, 0, 0};
    p.onGround = true;
    Command c;
    c.yaw = 0;
    const DashPlan standing = plan.dash(w, p, c, mov);
    std::printf("a dash from standing: %.0f cm in %.2f s\n", double(standing.length), double(standing.seconds));
    check(standing.length > 980 && standing.length < 1100 && !standing.wall, "a dash from standing goes as far as it should");
    c.forward = 1;
    for (const float yaw : {0.f, .5f, 2.f}) {
        c.yaw = yaw;
        const DashPlan d = plan.dash(w, p, c, mov);
        const Vec3 at = really(w, p, c, false);
        check(flatDistance(d.land, at) < 3, "and it lands where it was told");
    }
    c.yaw = 0;
    c.forward = 1;
    check(flatDistance(plan.dash(w, p, c, mov, true).land, really(w, p, c, true)) < 3, "also after an updraft");
    p.pos = {-400, 900, 0};
    const DashPlan wall = plan.dash(w, p, c, mov);
    check(wall.wall && wall.length < 420, "a wall stops it, and it says so");

    p.pos = {-1000, 0, 0};
    const SmokePlan s = plan.smoke(w, p, heading(0, 0), false);
    check(s.center.x > 200 && std::fabs(s.center.y) < 5 && s.seconds > .3f && s.seconds < 2.1f && s.path.size() > 5, "a smoke lands ahead");
    check(smokeHides({1000, 0, 100}, 335, {2000, 0, 175}, {0, 0, 150}) && !smokeHides({1000, 900, 100}, 335, {2000, 0, 175}, {0, 0, 150}) && !smokeHides({3000, 0, 100}, 335, {2000, 0, 175}, {0, 0, 150}), "it hides what is behind it, and nothing else");

    const std::vector<Vec3> places{{2000, 0, 0}, {2600, 40, 0}, {1500, -1500, 0}, {2000, 2000, 0}, {-3000, 2500, 0}};
    const Exposure e = exposure(w, {1000, 0, 0}, places);
    check(e.seen.size() == 4 && e.angles == 3, "two places behind each other are one way to look");
    check(exposure(w, {1000, 0, 0}, places, {{{1500, 0, 100}, 335}}).angles == 2, "and a smoke takes that one away");
}

static void files() {
    Spots s;
    s.map = "Ascent";
    Spot a;
    a.id = "s1";
    a.title = "Through the gap";
    a.from = "B Main";
    a.to = "B Site";
    a.source = "guide https://example.com/a b";
    a.why = "Because";
    a.advice.todo = {"One", "Two"};
    a.stand = Vec3{1, 2, 3};
    a.yaw = -29.4f;
    a.dash = Vec3{4, 5, 6};
    a.smokes = {{7, 8, 9}};
    a.clear = {{1, 1, 1}, {2, 2, 2}};
    s.all.push_back(a);
    a = {};
    a.id = "s2";
    a.from = "A Main";
    s.all.push_back(a);
    Spots q;
    std::string error;
    check(readSpots(q, spotsText(s), error) && spotsText(q) == spotsText(s), "spots are written and read the same");
    check(q.all[0].whole() && !q.all[1].whole() && q.all[0].kind() == std::string("smoke_dash") && q.all[0].source == "guide https://example.com/a b", "with all there is, and an idea without a place");
    check(s.freshId() == "s3", "a new one has its own id");
    check(!readSpots(q, "spots 1\nmap Ascent\nspot s1\nspot s1\nend 2\n", error) && !readSpots(q, "spots 1\nmap Ascent\nspot s1\n", error), "two of the same, or a cut file, are refused");

    Areas r;
    check(r.read("areas 1\narea 0 0 100 90.00 500 100 200 A Main\narea 0 0 100 0 50 50 200 A Site\narea 3000 0 100 0 50 50 200 Mid Mid Top\narea 5000 0 0 0 9 9 9 - Nowhere\nend 4\n", error), "the names of the places");
    check(r.nameAt({0, 300, 0}) == "A Main" && r.nameAt({300, 0, 0}).empty() && r.nameAt({0, 0, 0}) == "A Site", "turned boxes, and the smallest one goes first");
    check(r.nameAt({3000, 0, 0}) == "Mid Top" && r.called("main a").size() == 1 && r.called("B Main").empty(), "however they are written");
}

static void finding(const World& w) {
    auto ways = std::make_shared<Ways>();
    ways->find(w, {{-1000, 0, 1}});
    Areas areas;
    std::string error;
    areas.read("areas 1\narea -600 0 100 0 500 400 300 B Main\narea 1400 0 100 0 1000 1200 300 B Site\nend 2\n", error);
    const std::vector<Vec3> places{{2900, -900, 0}, {1900, -600, 0}, {2900, 1400, 0}, {1400, 1100, 0}};
    Idea idea{"Ascent", "attack", "B Main", "B Site", "", false, false, "Into the smoke", "Why", "https://example.com"};
    SpotFinder f(idea, w, ways, areas, places);
    int turns = 0;
    while (!f.step(4) && turns < 5000) turns++;
    check(f.error().empty() && f.found().whole() && turns > 1, "an idea becomes a place, a little at a time");
    const Spot& s = f.found();
    check(s.stand && s.stand->x < 0 && s.dash && s.dash->x > 300 && s.smokes.size() == 1 && !s.clear.empty(), "from the first area into the second one, with a smoke and what to clear");
    const Exposure e = exposure(w, *s.dash, places), hidden = exposure(w, *s.dash, places, {{s.smokes[0], 335}});
    std::printf("it lands open to %d, and to %d behind the smoke\n", e.angles, hidden.angles);
    check(hidden.angles <= 1, "where at most one can see it");

    Idea out{"Ascent", "defense", "B Site", "B Main", "-", false, true, "One shot and away", "Why", "x"};
    SpotFinder g(out, w, ways, areas, places);
    while (!g.step(50)) {}
    check(g.found().whole() && g.found().smokes.empty(), "and to peek and get out");
    if (g.found().whole()) check(w.sees(*g.found().stand + Vec3{0, 0, 175}, {-400, 0, 155}) || w.sees(*g.found().stand + Vec3{0, 0, 175}, {-800, 100, 155}), "from where one sees them come");
    Idea none{"Ascent", "attack", "C Main|C Long", "B Site", "", false, false, "x", "y", "z"};
    check(SpotFinder(none, w, ways, areas, places).error().find("C Main/C Long") != std::string::npos, "a name this map does not have is told");

    LedgeFinder l(w, ways, places);
    while (!l.step(200)) {}
    const auto on = std::find_if(l.found().begin(), l.found().end(), [](const Ledge& q) { return q.top.x > 2150 && q.top.x < 2750 && q.top.z > 290; });
    check(on != l.found().end() && on->high > 290, "what one gets on top of with an updraft");
    check(std::none_of(l.found().begin(), l.found().end(), [](const Ledge& q) { return q.top.z > 900; }), "and not what is too high");

    // the drill: done as it is meant to, it is right
    Spot q = s;
    q.id = "s1";
    q.clear.resize(1);
    SpotDrill d({q}, "Ascent.spots", w, ways, places, {});
    d.reset(5);
    check(d.helps() && d.marks().size() >= 2, "while learning the marks show");
    for (int k = 0; k < 128 * 2; k++) d.tick(kStepNow);
    std::vector<SmokeCloud> clouds{{7, q.smokes[0], .7f}};
    Recorder::Me me;
    me.feet = *q.stand;
    me.onGround = true;
    const auto run = [&](float seconds) {
        for (int k = 0; k < int(seconds * 128) && !d.ended(); k++) d.see(me), d.clouds(clouds), d.tick(kStepNow);
    };
    run(.1f);
    me.vel = {2000, 0, 0};
    run(.1f);
    me.vel = {};
    me.feet = *q.dash + Vec3{60, 0, 0};
    run(.2f);
    check(d.landed() && d.lastTry().landOff && std::fabs(*d.lastTry().landOff - 60) < 1 && *d.lastTry().smokeOff < 1, "it says how far off one landed");
    me.yaw = yawTo(me.feet, q.clear[0]);
    me.pitch = pitchTo(me.feet + Vec3{0, 0, 175}, q.clear[0] + Vec3{0, 0, 150});
    for (size_t k = 0; k < d.plan().spots.size(); k++) d.died(k);
    run(5);
    check(d.ended() && d.ended()->won && d.lastTry().first && *d.lastTry().first < 600, "and how fast the first side was cleared");
    Context c;
    const auto lines = d.lines("2027-01-02T10:00:00+02:00", c);
    check(lines.size() == 1 && lines[0].find("\"source\":\"Ascent.spots#s1\"") != std::string::npos && lines[0].find("\"did\":\"smoke_dash\"") != std::string::npos && lines[0].find("\"good\":true") != std::string::npos, "with its line in the results");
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

// What each lesson of Jett shows, done with her real rules, has to be right.
static void lessonsOfJett() {
    const World w = roomWorld();
    for (const JettLesson& l : jettLessons()) {
        const auto spot = jettLesson(l.id, w);
        check(spot && spot->whole(), "a lesson of Jett has its place");
        if (!spot) continue;
        int right = 0;
        std::string why;
        for (unsigned seed = 1; seed <= 4; seed++) {
            SpotDrill d({*spot}, "Room.spots", w, nullptr, spot->clear, {}, Grade::Learn, "lesson", l.id);
            Bots bots;
            bots.pilot = &d;
            bots.init(skeleton(), {});
            bots.reset(seed);
            d.reset(seed);
            Player p;
            p.pos = d.plan().start;
            p.onGround = true;
            Jett j;
            float yaw = d.plan().yaw, pitch = 0, now = 0, next = 0;
            const MovementSettings mov;
            Puppet hands;
            bool plays = false;
            for (int k = 0; k < 128 * 20 && !d.ended(); k++, now += kStepNow) {
                bots.rules = d.place().bots;
                bots.rules.shootBack = false;
                Recorder::Me me;
                me.feet = p.pos;
                me.vel = p.vel;
                me.eye = p.eye;
                me.yaw = yaw;
                me.pitch = pitch;
                me.onGround = p.onGround;
                d.see(me);
                d.clouds(j.clouds);
                Command c;
                AbilityInput in;
                if (d.wait() <= 0) {
                    if (!std::exchange(plays, true)) hands.play(d.show());
                    const Puppet::Does q = hands.step(w, me, d.remaining(), kStepNow);
                    yaw = q.yaw;
                    pitch = q.pitch;
                    c.forward = q.forward;
                    c.side = q.side;
                    if (q.pressed >= 0) in.clicked[size_t(q.pressed)] = true;
                    if (q.fire && now >= next) {
                        next = now + .1f;
                        d.fired(true, false);
                        bots.shoot(p.pos + Vec3{0, 0, p.eye}, heading(yaw, pitch), 20000);
                    }
                }
                c.yaw = yaw;
                c.pitch = pitch;
                in.moves = c;
                in.look = heading(yaw, pitch);
                in.eye = p.pos + Vec3{0, 0, p.eye};
                Command pushed = d.steer(c);
                j.push(pushed, p, w, kStepNow);
                stepMovement(p, pushed, mov, w, kStepNow);
                j.step(in, p, w, kStepNow);
                d.confine(p);
                bots.step(w, p, mov);
            }
            right += d.ended() && d.ended()->won;
            if (!d.ended() || !d.ended()->won) why = d.summary();
        }
        if (right < 4) std::printf("  %s: %d of 4, %s\n", l.id, right, why.c_str());
        check(right == 4, "and what it shows is right");
    }
}

int main() {
    const World w = world();
    dashes(w);
    files();
    finding(w);
    lessonsOfJett();
    for (const char* map : {"Ascent", "Bonsai", "Triad", "Duality", "Port", "Foxtrot", "Canyon", "Pitt", "Jam", "Juliett", "Infinity", "Rook", "Plummet"}) check(ideasFor(map).size() >= 2, "every map starts with some ideas");
    if (!failures) std::printf("All good\n");
    return failures;
}
