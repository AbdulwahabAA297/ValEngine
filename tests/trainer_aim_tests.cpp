// The aim scenarios: their texts, their levels, and a whole run of each one by somebody who aims well.
#include "game/bots/bots.h"
#include "trainer/aim_drill.h"
#include "trainer/content.h"
#include "trainer/crowd.h"
#include "trainer/room.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace trainer;

namespace {
    int failures = 0;
    void check(bool ok, const std::string& what) {
        if (ok) return;
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }

    std::string own() {
        std::string t;
        check(readWholeFile(CONTENT_FILE, t), "the texts of the program");
        return t;
    }

    void texts() {
        const auto wrong = loadContent(own(), "nowhere");
        check(wrong.empty(), wrong.empty() ? "" : wrong[0].error);
        check(scenarios().size() == 53 && content().cards.size() > 90 && aimSets().size() == 8, "every scenario and card: " + std::to_string(scenarios().size()) + ", " + std::to_string(content().cards.size()));
        for (const Scenario& s : scenarios()) {
            const Card* c = findCard(s.id);
            check(c && !c->advice.todo.empty() && !c->advice.avoid.empty(), s.id + " says what to do");
            Scenario again;
            std::string e;
            check(readScenario(again, scenarioText(s), e) && scenarioLines(again) == scenarioLines(s), s.id + " is the same once written and read: " + e);
            check(s.par > 0 && s.near_.from <= s.far_.from && s.near_.to <= s.far_.to, s.id + " has numbers that make sense");
        }
        for (const AimSet& a : aimSets()) check(!a.has.empty() && scenariosOf(a.id).size() == a.has.size(), "the set " + a.id);
        check(scenariosOf("set").size() == 4 && scenariosOf("oping").size() == 5 && scenariosOf("holding").size() == 6 && scenariosOf("nothing").empty(), "the sets");

        // a small file changes one thing, and only that
        Content c = content();
        const float before = scenarioNamed("long-wait")->waitsMost.to;
        std::string e;
        check(readContent(c, "content 1\ntitle Longer\n\nscenario long-wait\nlike long-wait\nwaits_most 20 40\n\nscenario my-wait\nlike long-wait\ntitle Mine\n\ncard duels\nlike duels\navoid Nothing\n\nset holding\nlike holding\nhas my-wait\nwithout two-angles\n", e), e);
        useContent(c);
        check(c.title == "Longer" && c.changed.size() == 4 && scenarioNamed("long-wait")->waitsMost.to == 40 && before != 40 && scenarioNamed("long-wait")->gun == 13 && scenarioNamed("long-wait")->floor == Scenario::Gaps, "one number of one scenario");
        check(scenarioNamed("my-wait") && scenarioNamed("my-wait")->title == "Mine" && scenarioNamed("my-wait")->waitsMost.to == 40 && findCard("duels")->advice.avoid == "Nothing" && !findCard("duels")->advice.todo.empty() && scenariosOf("holding").size() == 6, "and new ones made from others");
        for (const char* bad : {"scenario 1\n", "content 1\nscenario x\nmove sideways\n", "content 1\nscenario X y\n", "content 1\nscenario a\nlike nobody\n", "content 1\nscenario a\nnear far\n", "content 2\n"}) {
            const size_t had = c.scenarios.size();
            check(!readContent(c, bad, e) && !e.empty() && c.scenarios.size() == had, "a wrong file changes nothing");
        }
        // the files of the folder, and without them everything is as it was
        const auto folder = std::filesystem::temp_directory_path() / "trainer_content_test";
        std::filesystem::create_directories(folder);
        std::ofstream(folder / "a.content") << "content 1\ntitle A\nscenario micro\nlike micro\nseconds 90\n";
        std::ofstream(folder / "b.content") << "content 1\nscenario micro\nseconds\n";
        const auto files = loadContent(own(), folder);
        check(files.size() == 2 && files[0].title == "A" && files[0].error.empty() && !files[1].error.empty() && scenarioNamed("micro")->seconds == 90, "the folder");
        std::filesystem::remove_all(folder);
        loadContent(own(), folder);
        check(scenarioNamed("micro")->seconds == 60 && !scenarioNamed("my-wait"), "and as it was");
    }

    void levels() {
        check(nextLevel(3, 1.2f) == 4 && nextLevel(5, 2) == 5 && nextLevel(3, .7f) == 3 && nextLevel(1, 0) == 1 && nextLevel(3, .3f) == 2, "one level up or down");
        History h;
        const auto line = [&](int level, int score, bool back = false) {
            check(h.add("{\"v\":1,\"kind\":\"aim\",\"time\":\"2027-01-02T22:03:10+02:00\",\"source\":\"micro\",\"retry\":false,\"help\":\"play\",\"game_speed\":100,\"finished\":true,\"shoots_back\":" + std::string(back ? "true" : "false") + ",\"aim_level\":" + std::to_string(level) + ",\"score\":" + std::to_string(score) + "}"), "a line");
        };
        check(aimScores(h, "micro", false).level == 1, "the first level");
        line(1, 6000), line(2, 4000), line(2, 5000), line(5, 9000, true);
        const AimScores s = aimScores(h, "micro", false);
        check(s.runs == 3 && s.level == 2 && s.best == 5000 && s.last.size() == 2 && s.mean == 4500, "its scores: level " + std::to_string(s.level) + ", best " + std::to_string(s.best));
        check(aimScores(h, "micro", true).runs == 1, "with the ones who shoot back apart");
    }

    std::map<std::string, WeaponStats> weapons() {
        std::map<std::string, std::map<std::string, std::vector<float>>> t;
        std::ifstream f(STATS_FILE);
        for (std::string l; std::getline(f, l);) {
            std::istringstream s(l);
            std::string gun, name;
            s >> gun >> name;
            for (float x; s >> x;) t[gun][name].push_back(x);
        }
        std::map<std::string, WeaponStats> r;
        for (const auto& [gun, v] : t) r[gun] = WeaponStats::assemble(v);
        return r;
    }

    // Somebody who knows what the scenario asks for, needs a quarter of a second, and aims where the head is.
    struct Me {
        AimDrill& drill;
        const World& world;
        Bots bots;
        Recorder::Me me;
        float shot = 0;
        bool plays = true;
        int shots = 0;
        Me(AimDrill& d, const World& w) : drill(d), world(w) {
            bots.pilot = &d;
            static const auto stats = weapons();
            bots.arm(stats);
            bots.reset(1);
            d.reset(7);
            me.feet = d.plan().start;
            me.yaw = d.plan().yaw;
        }
        void aim(const Vec3& at) {
            const Vec3 eye = me.feet + Vec3{0, 0, me.eye};
            me.yaw = yawTo(eye, at), me.pitch = pitchTo(eye, at);
        }
        void fire() {
            shots++;
            drill.see(me);
            drill.fired(true, false);
            const Vec3 eye = me.feet + Vec3{0, 0, me.eye}, dir = heading(me.yaw, me.pitch);
            float least = 1e8f;
            int who = -1, region = Body;
            for (size_t k = 0; k < bots.list.size(); k++) {
                int r = Body;
                if (!bots.list[k].alive) continue;
                if (const float d = touches(eye, dir, bots.list[k].j.pos, bots.list[k].j.height, r); d < least && !world.raycast(eye, eye + dir * d).found) least = d, who = int(k), region = r;
            }
            if (who < 0) return;
            Bot& b = bots.list[size_t(who)];
            const float damage = drill.scenario.gun == 17 ? (region == Leg ? 120.f : region == Head ? 255.f : 150.f) : region == Head ? 160.f : 40.f;
            drill.damaged(who, region, damage);
            b.life -= damage;
            drill.hitSomebody(who, region, b.life <= 0);
            if (b.life <= 0) b.alive = false, b.tDeath = 0, drill.died(size_t(who));
        }
        void step() {
            const Scenario& s = drill.scenario;
            using S = Scenario;
            const Vec3 eye = me.feet + Vec3{0, 0, me.eye};
            shot -= kStep;
            const AimDrill::Target* best = nullptr;
            float near_ = 1e9f;
            for (const auto& t : drill.targets()) {
                if (!t.here || !t.alive || t.shownAt < 0 || drill.played() - t.shownAt < .24f) continue;
                if (s.flow == S::Shooter && !t.aims) continue;
                const Vec3 d = t.head() - eye;
                if (const float away = dot(d, d); away < near_) near_ = away, best = &t;
            }
            const bool yard = s.floor == S::Yard;
            if (yard) {
                // out for who is there, and back
                const bool any = std::any_of(drill.targets().begin(), drill.targets().end(), [](const auto& t) { return t.here && t.alive; });
                const bool out = (s.flow == S::Leave || s.flow == S::Swap || s.flow == S::Quick) ? drill.step() != "Out of sight" : any && shot < .2f;
                const int wall = s.flow == S::NewAngle ? drill.result.kills % 3 : 1;
                me.feet = {-75, coverY(wall) + (out ? (int(drill.played() / 1.2f) % 2 ? -260.f : 260.f) : 0), 0};
            }
            me.vel = {};
            if (s.flow == S::DashShot && drill.step() == "Dash") me.vel = {0, 1000, 0};
            if (s.flow == S::StopTap && shot > .2f) me.feet.y = drill.plan().start.y + (drill.result.kills % 2 ? 150.f : -150.f);
            if (s.flow == S::Opposite || s.flow == S::Dodge) {
                for (const auto& t : drill.targets())
                    if (t.here) me.vel = {0, t.body.vel.y > 0 ? -300.f : 300.f, 0};
                me.feet = me.feet + me.vel * kStep;
                me.feet.y = std::clamp(me.feet.y, -600.f, 600.f);
            }
            if (best) aim(best->head());
            else if (s.flow == S::Return) aim(eye + heading(0) * 2000);
            if (plays && best && !s.beam && shot <= 0 && drill.mayFire() && drill.wait() <= 0) fire(), shot = s.gun == 17 ? 1.7f : s.flow == S::Timing ? .55f : .4f;
            drill.see(me);
            drill.adjust(bots.rules);
            Player p;
            p.pos = me.feet;
            p.onGround = true;
            bots.step(world, p, {});
            bots.shots.clear();
        }
        void run() {
            for (int k = 0; k < int((drill.scenario.seconds + 4) * 128) && !drill.ended(); k++) step();
        }
    };

    void runs() {
        const World w = roomWorld();
        for (const Scenario& s : scenarios()) {
            if (s.floor == Scenario::OnMap) continue;
            std::string told = s.id + ":";
            for (const int level : {1, 5}) {
                AimDrill::Choices c;
                c.level = level;
                AimDrill d(s, c, w, nullptr);
                Me p(d, w);
                int most = 0;
                while (!d.ended() && p.shots < 100000) {
                    p.step();
                    int n = 0;
                    for (const auto& t : d.targets()) n += t.here;
                    most = std::max(most, n);
                    if (d.played() > s.seconds + 1) break;
                }
                char t[160];
                std::snprintf(t, sizeof t, "  level %d: %.0f points, %.2f of a good run, %d kills, %d deaths, %d missed", level, double(d.points()), double(d.good()), d.result.kills, d.result.deaths, d.result.missed);
                told += t;
                check(d.ended().has_value() && most > 0, s.id + " begins and ends");
                check(d.good() > .45f, s.id + " can be played well at level " + std::to_string(level));
                check(!d.over() && !d.summary().empty(), s.id + " says something at the end");
                Context k;
                k.map = "Room";
                const auto lines = d.lines("2027-01-02T22:03:10+02:00", k);
                History h;
                check(lines.size() == 1 && h.add(lines[0]) && h.is(h.lines()[0], "kind", "aim") && h.word(h.lines()[0], "map").empty() && h.number(h.lines()[0], "aim_level") == float(level), s.id + " writes its line");
            }
            std::printf("%s\n", told.c_str());
        }
    }

    void holding() {
        const World w = roomWorld();
        // nobody is seen before he comes out, and the ones of the steps are all in sight
        for (int k = 0; k < 5; k++) {
            Scenario s = *scenarioNamed("tight-or-wide");
            s.acts = {1, 0, 0, 0, 0, 0, 0, 0};
            AimDrill::Choices c;
            c.level = k + 1;
            AimDrill d(s, c, w, nullptr);
            Me p(d, w);
            p.plays = false;
            bool early = false;
            p.aim({kWallX, gapY(k), 155});
            for (int i = 0; i < 128 * 30; i++) {
                p.step();
                p.me.feet = d.plan().start;
                p.aim({kWallX, gapY(k) + 30, 155});
                for (const auto& t : d.targets())
                    if (t.here && t.shownAt < 0 && t.body.vel.y == 0 && w.sees(p.me.feet + Vec3{0, 0, 175}, t.head())) early = true;
            }
            check(!early && d.result.edges.size() >= 4 && d.result.missed >= 4, "he comes out from behind the wall, gap " + std::to_string(k + 1));
            const float edge = d.edge().value_or(0);
            check(std::fabs(edge - kGapWide[size_t(k)] / 2) < 45, "how far from the edge I held: " + std::to_string(edge));
        }
        // the one who holds too close is told so
        Scenario s = *scenarioNamed("your-gap");
        AimDrill d(s, {1}, w, nullptr);
        Me p(d, w);
        for (int k = 0; k < 128 * 60; k++) p.step();
        check(d.reaction() && std::fabs(*d.reaction() - .25f) < .04f, "my reaction: " + std::to_string(d.reaction().value_or(0)));
        check(d.marks().size() == 1, "and the mark of where to hold");
        for (int k = 0; k < kRows; k++) check(w.sees({0, kStandY, 175}, standRow(k) + Vec3{0, 0, 155}), "everybody on the steps can be seen, row " + std::to_string(k));
        for (const YardPlace& y : yardPlaces()) {
            check(!w.sees({-75, coverY(1), 175}, y.out + Vec3{0, 0, 155}), "nobody sees me behind my wall");
            check(w.sees({-75, coverY(1) + 260, 175}, y.out + Vec3{0, 0, 155}) || w.sees({-75, coverY(1) - 260, 175}, y.out + Vec3{0, 0, 155}), "and out of it each place is open: " + std::to_string(y.out.x) + " " + std::to_string(y.out.y - kYardY) + " " + std::to_string(y.out.z));
            if (!y.high) check(!w.sees({-75, coverY(1) + 260, 175}, y.hidden + Vec3{0, 0, 155}) && !w.sees({-75, coverY(1) - 260, 175}, y.hidden + Vec3{0, 0, 155}), "behind his pillar he is hidden");
        }
    }

    void paths() {
        std::string t = "strafes 1\ndate 2027-01-02\nrank Immortal 60\n";
        for (int k = 0; k < 60; k++) {
            t += "fight Vandal 18.4 won\n0 0.0 0.0 0 0\n";
            for (int i = 1; i < 40; i++) t += std::to_string(i * 50) + " " + written(80 * std::sin(float(i) * .3f + float(k)) - 80 * std::sin(float(k)), 1) + " 0.0 " + (i % 13 == 0 ? "1" : "0") + " " + (i % 20 == 0 ? "1" : "0") + "\n";
        }
        auto s = std::make_shared<Strafes>();
        std::string e;
        check(readStrafes(*s, t + "end 60\n", e), e);
        check(s->enough(7) && !s->enough(3) && s->ranks[7][0].all.size() == 40, "the real strafes");
        Strafes bad;
        check(!readStrafes(bad, t, e) && !readStrafes(bad, t + "end 3\n", e) && !readStrafes(bad, "strafes 1\n0 0 0 0 0\nend 0\n", e), "wrong files");
        const World w = roomWorld();
        AimDrill::Choices c;
        c.strafes = s;
        c.shootsBack = true;
        AimDrill d(*scenarioNamed("nyx-vandal-duel"), c, w, nullptr);
        Me p(d, w);
        float most = 0, fastest = 0;
        for (int k = 0; k < 128 * 20; k++) {
            p.step();
            for (const auto& q : d.targets())
                if (q.here) most = std::max(most, flatDistance(q.body.pos, q.home)), fastest = std::max(fastest, std::hypot(q.body.vel.x, q.body.vel.y));
        }
        check(d.strafesUsed() == "real" && most > 60 && most < 700 && fastest < 900, "he moves as the real ones did: " + std::to_string(most) + " cm, " + std::to_string(fastest));
    }
}

int main() {
    texts();
    levels();
    holding();
    paths();
    runs();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures;
}
