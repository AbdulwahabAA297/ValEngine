// Bots with a mind of their own: what they can know, how fast and how well they shoot by the person they are, and that they fight each other.
#include "trainer/senses.h"
#include "trainer/deathmatch.h"
#include "trainer/effects.h"
#include "trainer/crowd.h"
#include "trainer/hold_drill.h"
#include "trainer/modes.h"
#include "trainer/plan_drill.h"
#include "trainer/sight.h"
#include "trainer/content.h"
#include "trainer/full_match.h"
#include "trainer/situation.h"
#include "trainer/walls.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace trainer;

namespace {
    int failures = 0;
    void check(bool ok, const std::string& what) {
        if (ok) return;
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }

    // A walled place of 60 by 40 m with a wall in the middle that has two ways through, and some boxes.
    World arena() {
        World w;
        w.add(Box{{-3000, -2000, -50}, {3000, 2000, 0}});
        for (const Box& b : {Box{{-3050, -2050, 0}, {-3000, 2050, 500}}, Box{{3000, -2050, 0}, {3050, 2050, 500}}, Box{{-3050, -2050, 0}, {3050, -2000, 500}}, Box{{-3050, 2000, 0}, {3050, 2050, 500}},
                 Box{{-40, -1400, 0}, {40, 1000, 500}}, Box{{-1500, -300, 0}, {-1200, 200, 300}}, Box{{1200, -900, 0}, {1500, -400, 300}}, Box{{700, 900, 0}, {1300, 1000, 300}}, Box{{-1300, 1100, 0}, {-700, 1200, 300}}})
            w.add(b);
        w.prepare();
        return w;
    }
    std::shared_ptr<const Ways> waysOf(const World& w) {
        auto ways = std::make_shared<Ways>();
        ways->find(w, {{-2500, 0, 0}});
        return ways;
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

    // Bots with somebody who tells them what to do.
    struct Stage : BotPilot {
        const World& world;
        Crowd crowd;
        Bots bots;
        Player player;
        bool playerThere = false;
        double now = 0;
        std::vector<int> deaths;
        Stage(const World& w, std::shared_ptr<const Ways> ways, unsigned seed) : world(w), crowd(w, std::move(ways), seed) {
            static const auto stats = weapons();
            bots.arm(stats);
            bots.pilot = this;
            bots.rules.respawn = 0;
            bots.reset(seed);
            player.pos = {-2800, -1800, 0};
            player.onGround = true;
        }
        void tick(float dt) override { crowd.step(player, 0, 0, 13, playerThere, dt); }
        std::optional<Vec3> appear(size_t k, const std::vector<Bot>&, const Vec3&) override { return crowd.appear(k); }
        Command drive(size_t, const Bot&, float) override { return {}; }
        bool arrived(size_t, const Bot&) override { return false; }
        void died(size_t k) override { crowd.died(k), deaths.push_back(int(k)); }
        bool leads(size_t) const override { return true; }
        Led lead(size_t k, Bots& b, const World&, const Player& p, float dt) override { return crowd.lead(k, b, p, dt); }
        void run(float seconds, const std::function<void()>& each = {}) {
            bots.rules.living = int(crowd.size());
            const MovementSettings mov;
            for (int k = 0; k < int(seconds * 128); k++) {
                bots.step(world, player, mov);
                now += kStep;
                if (each) each();
            }
        }
    };
    Crowd::Member member(int rank, int team, Vec3 feet, float yaw, std::mt19937& rng, int gun = 13) {
        Crowd::Member m;
        m.person = personOf(nullptr, rank, rng);
        m.team = team;
        m.gun = gun;
        m.feet = feet;
        m.yaw = yaw;
        m.goal.at = feet;
        m.goal.yaw = yaw;
        return m;
    }

    void habits() {
        std::string text = "habits 1\ndate 2027-01-02\nrank Gold 412\n";
        for (int k = 0; k < 40; k++) {
            text += "person 9\n";
            for (int i = 0; i < 9; i++) text += "fight " + std::to_string(8 + i * 3) + " " + std::to_string(180 + 10 * k + 5 * i) + " 1.8 -0.9 1 0 0 " + std::to_string(i % 2) + "\n";
            text += "burst Vandal 14.2 4 310\nburst Phantom 9 7 -\nstrafe 85 190\nhold 2400\nnext repeek 900 1 0\nnext leave 400 0 1\nswing 2 350\ntrade 1400 8.5 1\nutility flash 620\nop 31.5 340 1 elsewhere 1400\n";
        }
        Habits h;
        std::string e;
        check(readHabits(h, text + "rank Iron 10\nperson 5\nfight 9.0 210 0.4 0.2 1 0 1 1\nend 41\n", e), e);
        check(h.enough(3) && !h.enough(0) && !h.enough(8), "a rank with enough of it, and the others");
        const Person& p = h.ranks[3].persons[2];
        check(p.shots.size() == 9 && p.shots[1].aimedThere && std::fabs(p.shots[0].reaction - .2f) < .001f && p.bursts[1].pause < 0 && p.nexts[1].what == Person::Leaves && p.nexts[1].hurt && p.longs[0].then == Person::Elsewhere, "all that is said of a person");
        check(!readHabits(h, text + "end 3\n", e) && !readHabits(h, text, e) && !readHabits(h, "habits 2\nend 0\n", e) && !readHabits(h, "habits 1\nrank Wood 3\nend 0\n", e) && !readHabits(h, "habits 1\nfight 1 2 3 4 1 0 0 1\nend 0\n", e), "wrong files");
        check(readHabits(h, text + "end 40\n", e), e);
        std::mt19937 rng(3);
        bool real = false;
        const Person one = personOf(&h, 3, rng, &real);
        check(real && one.shots.size() == 9, "a bot is one of those persons");
        (void)personOf(&h, 7, rng, &real);
        check(!real, "and made up where there are not enough");
    }

    // It faces the other way from a silent player, who stands in the open behind it, and behind a wall.
    void knowing() {
        const World w = arena();
        const auto ways = waysOf(w);
        std::mt19937 rng(5);
        Stage s(w, ways, 1);
        s.crowd.add(member(8, 1, {1000, 0, 0}, 0, rng));  // looks to +x
        s.crowd.member(0).goal.stays = true;
        s.crowd.mind(0).goal.stays = true;
        s.player.pos = {400, 0, 0};
        s.playerThere = true;
        s.run(6);
        check(!s.crowd.mind(0).knows(s.crowd.scene().now, 100) && s.bots.shots.empty(), "who looks the other way does not know of somebody silent behind it");
        s.player.pos = {-1000, 0, 0};
        s.crowd.back(0, {1000, 0, 0}, 3.14159f);
        s.bots.list.clear();
        s.run(6);
        check(!s.crowd.mind(0).knows(s.crowd.scene().now, 100), "nor through a wall");
        // and now it hears him run
        s.player.vel = {500, 0, 0};
        s.run(1);
        check(s.crowd.mind(0).knows(s.crowd.scene().now, 2), "but it hears who runs near it");
        const auto& c = s.crowd.mind(0).contacts()[0];
        const float off = std::hypot(c.at.x - s.player.pos.x, c.at.y - s.player.pos.y);
        check(off > 5 && off < 500 && !c.seen, "and only about where");

        // one sees, and the other one is told
        Stage t(w, ways, 2);
        for (int k = 0; k < 2; k++) {
            auto m = member(4, 1, k ? Vec3{2500, 1500, 0} : Vec3{1000, 1500, 0}, 3.14159f, rng);
            m.goal.stays = true;
            if (k) m.yaw = m.goal.yaw = 0;  // looks at the wall
            t.crowd.add(m);
        }
        t.crowd.friendly = true;
        t.player.pos = {-500, 1500, 0};
        t.playerThere = true;
        double told = -1;
        t.run(4, [&] { if (told < 0 && t.crowd.mind(1).knows(t.crowd.scene().now, 1)) told = t.now; });
        check(told > 1 && told < 3, "a teammate says it a moment later: " + std::to_string(told));

        // what Reyna does to their eyes: standing in front of one who looks at me, hidden, and then behind her eye
        for (const int how : {0, 1, 2, 3}) {
            Stage u(w, ways, 3);
            auto m = member(6, 1, {500, 1500, 0}, 3.14159f, rng);
            m.goal.stays = true;
            u.crowd.add(m);
            u.player.pos = {-1000, 1500, 0};
            u.playerThere = true;
            u.crowd.unseen = how == 1;
            if (how == 2) u.crowd.glares = {{-200, 1500, 200}};
            if (how == 3) u.crowd.glares = {{900, 1500, 200}};  // behind it
            u.run(1.5f);
            const bool knows = u.crowd.mind(0).knows(u.crowd.scene().now, 100);
            check(knows == (how == 0 || how == 3), std::string("sees me ") + (how == 1 ? "hidden" : how == 2 ? "behind the eye" : how == 3 ? "with the eye behind it" : "as always"));
        }
    }

    // Each rank against a player who appears in front of it: how long until the first bullet, and how many hit.
    void shooting() {
        const World w = arena();
        const auto ways = waysOf(w);
        std::map<int, std::pair<double, double>> found;  // reaction and part of the bullets that hit
        for (const int rank : {0, 3, 7}) {
            double wait = 0, hit = 0, bullets = 0;
            int fights = 0;
            for (int k = 0; k < 40; k++) {
                std::mt19937 rng(unsigned(k + 1));
                Stage s(w, ways, unsigned(k + 1));
                auto m = member(rank, 1, {500, 1500, 0}, 3.14159f, rng);
                m.goal.stays = true;
                s.crowd.add(m);
                s.player.pos = {-1200, -500, 0};  // hidden
                s.playerThere = true;
                s.run(1);
                s.player.pos = {-1000, 1500, 0};
                double first = -1;
                s.run(2.5f, [&] {
                    for (const BotShot& b : s.bots.shots) {
                        if (first < 0) first = s.now - 1;
                        if (s.now - 1 - first < .6) bullets++, hit += b.damage > 0;
                    }
                    s.bots.shots.clear();
                });
                if (first > 0) wait += first, fights++;
            }
            found[rank] = {wait / std::max(1, fights), hit / std::max(1., bullets)};
            check(fights >= 38, "everybody shoots at who it sees: " + std::to_string(fights));
        }
        std::printf("first bullet after %.0f, %.0f and %.0f ms; %.0f, %.0f and %.0f%% hit\n", found[0].first * 1000, found[3].first * 1000, found[7].first * 1000, found[0].second * 100, found[3].second * 100, found[7].second * 100);
        check(found[0].first > found[3].first && found[3].first > found[7].first && found[7].first < .45 && found[7].first > .15, "a better rank is faster");
        check(found[0].second < found[3].second && found[3].second < found[7].second && found[7].second > .3, "and hits more");
    }

    // Everybody against everybody, without a player.
    void fighting() {
        const World w = arena();
        const auto ways = waysOf(w);
        std::mt19937 rng(9);
        Stage s(w, ways, 4);
        const Vec3 starts[]{{-2500, -1500, 0}, {-2500, 1500, 0}, {2500, -1500, 0}, {2500, 1500, 0}, {-2000, 0, 0}, {2000, 0, 0}};
        for (int k = 0; k < 6; k++) {
            auto m = member(6, k + 1, starts[k], 0, rng);
            m.goal.kind = Goal::Hunt;
            s.crowd.add(m);
        }
        std::array<Vec3, 6> before{};
        std::array<float, 6> walked{};
        int fell = 0;
        s.run(60, [&] {
            fell += int(s.bots.fells.size());
            s.bots.fells.clear();
            s.bots.shots.clear();
            for (size_t k = 0; k < 6 && k < s.bots.list.size(); k++) {
                walked[k] += std::min(20.f, flatDistance(before[k], s.bots.list[k].j.pos));
                before[k] = s.bots.list[k].j.pos;
                check(before[k].z > -20, "nobody falls out of the place");
            }
        });
        check(s.deaths.size() >= 4 && fell == int(s.deaths.size()), "they fight until few are left: " + std::to_string(s.deaths.size()));
        // with nobody to fight, two of them go around the whole place
        Stage alone(w, ways, 6);
        for (int k = 0; k < 2; k++) {
            auto m = member(6, 1, starts[k], 0, rng);
            m.goal.kind = Goal::Hunt;
            alone.crowd.add(m);
        }
        walked = {};
        float least = 1e9f, most = -1e9f;
        alone.run(60, [&] {
            for (size_t k = 0; k < alone.bots.list.size(); k++) {
                const Vec3 at = alone.bots.list[k].j.pos;
                walked[k] += std::min(20.f, flatDistance(before[k], at));
                before[k] = at;
                least = std::min(least, at.x), most = std::max(most, at.x);
            }
        });
        check(walked[0] > 4000 && walked[1] > 4000 && least < -1500 && most > 1500, "and go around looking for each other");

        // two teams of three: nobody hurts its own
        Stage t(w, ways, 5);
        for (int k = 0; k < 6; k++) {
            auto m = member(5, k % 2 + 1, starts[k], 0, rng);
            m.goal.kind = Goal::Hunt;
            t.crowd.add(m);
        }
        t.run(60, [&] {
            for (const Crowd::Shot& h : t.crowd.hits) check((h.from - 1) % 2 != (h.to - 1) % 2, "never one of its own team");
            t.crowd.hits.clear();
            t.bots.shots.clear();
        });
        const int left[]{t.crowd.living(1), t.crowd.living(2)};
        check(std::min(left[0], left[1]) <= 1, "one team wins: " + std::to_string(left[0]) + " and " + std::to_string(left[1]));
    }
}

namespace {
    // In the walled place: I stand behind the wall, one enemy walks through the way at the top and killed me there; another one kills my teammate far from us.
    std::string aMatch() {
        std::string t = "match 1\nid fight\nmap Range\nmode other\ndate 2027-01-02\n";
        for (int k = 1; k <= 10; k++) t += "player " + std::to_string(k) + (k < 6 ? " 1 " : " 2 ") + "Jett " + (k == 1 ? "1" : "0") + " Jett " + std::to_string(k) + "\n";
        t += "round 1 2 30000\nscore 0 0\n";
        int samples = 0;
        const auto track = [&](int who, auto at, float yaw, int until) {
            t += "track " + std::to_string(who) + "\n";
            for (int ms = -1000; ms <= until; ms += 32, samples++) {
                const Vec3 p = at(ms);
                char b[120];
                std::snprintf(b, sizeof b, "%d %.1f %.1f %.1f %.1f 0 0\n", ms, double(p.x), double(p.y), 100.3, double(yaw));
                t += b;
            }
            t += "weapon -1000 " + std::to_string(who) + " Vandal\nlife -1000 " + std::to_string(who) + " 100 50\n";
        };
        track(1, [](int) { return Vec3{-1000, 1500, 0}; }, 0, 12000);  // looks to +x, at the way through
        track(2, [](int) { return Vec3{-2500, -1500, 0}; }, 0, 9000);  // my teammate
        track(6, [](int ms) { return Vec3{2000, -1900 + std::clamp((ms - 5000) * .32f, 0.f, 3000.f), 0}; }, 180, 30000);  // comes into view of me at the end
        track(7, [](int) { return Vec3{-1000, -1500, 0}; }, 180, 30000);  // kills him
        t += "shot 9000 7 Vandal 180 0\nhit 9000 7 2 Vandal head 160 0\nkill 9000 7 2 Vandal 1 0\nshot 12000 6 Vandal 180 0\nhit 12000 6 1 Vandal head 160 0\nkill 12000 6 1 Vandal 1 0\n";
        t += "object 1 7000 20000 6 smoke 300 -500 1500 100 Smoke\nsituation S1 11000 12000 1 sightline Killed by Jett 6\nwon 2 elimination\n";
        return t + "end " + std::to_string(samples) + "\n";
    }

    struct Played {
        SituationDrill drill;
        Bots bots;
        Player player;
        bool alive = true;
        float life = 150;
        const World& world;
        Played(const std::shared_ptr<const Match>& m, const World& w, std::shared_ptr<const Ways> ways) : drill(m, 0, m->rounds[0].situations[0], "fight.match#S1", w, std::move(ways), nullptr, 7), world(w) {
            bots.pilot = &drill;
            static const auto stats = weapons();
            bots.arm(stats);
            bots.reset(1);
            drill.reset(3);
            player.pos = drill.plan().start;
            player.onGround = true;
        }
        void run(float seconds, const std::function<void()>& each = {}) {
            const MovementSettings mov;
            for (int k = 0; k < int(seconds * 128); k++) {
                Recorder::Me me;
                me.feet = player.pos;
                drill.see(me);
                drill.adjust(bots.rules);
                bots.step(world, player, mov);
                if (each) each();
                for (const BotShot& s : bots.shots)
                    if (s.at == -1 && alive && (life -= s.damage) <= 0) alive = false, drill.playerDied();
                bots.shots.clear();
            }
        }
    };

    void again() {
        const World w = arena();
        const auto ways = waysOf(w);
        auto m = std::make_shared<Match>();
        std::string e;
        check(readMatch(*m, aMatch(), e), e);
        {
            World seen = arena();
            const std::atomic<bool> stop{false};
            const auto all = sightsOf(*m, seen, stop);
            // the smoke of the match is between them: he comes into view when it is gone, or never in it
            const auto him = std::find_if(all.begin(), all.end(), [](const See& s) { return s.who == 5 && s.whom == 0; });
            check((him == all.end() || him->from > 10000) && std::any_of(all.begin(), all.end(), [](const See& s) { return s.who == 6 && s.whom == 1 && s.from == 0 && s.until > 8900 && s.until < 9100; }), "who could see whom, and for how long");
            check(sightText(*m, all).starts_with("sight 1\nmatch fight\nsee 1 ") && seen.veils.empty(), "as a file");
        }
        Played p(m, w, ways);
        check(flatDistance(p.drill.plan().start, {-1000, 1500, 0}) < 5 && std::fabs(p.drill.plan().yaw) < .01f && p.drill.startLife() == 150 && p.drill.thing() == 13 && p.drill.crowd()->size() == 3, "my place, my life and my gun");
        p.run(3.05f);
        check(p.drill.ms() > 7000 - 20 && p.drill.ms() < 7100 && p.bots.list.size() == 3, "it begins four seconds before, after the countdown");
        check(p.drill.follows(0) && p.drill.follows(1) && p.drill.follows(2), "everybody does what they did");
        const Vec3 at = p.bots.list[1].j.pos;
        p.run(.5f);
        check(std::fabs(p.bots.list[1].j.pos.y - at.y - 160) < 20, "and walks where he walked");
        check(p.drill.veils().size() == 1 && p.drill.props().size() >= 1, "with the smokes of the match");
        p.run(2);
        check(!p.bots.list[0].alive && p.bots.fells.size() == 1 && p.bots.fells[0].by == 2, "my teammate dies when he died");
        int woke = -1;
        p.run(4, [&] { if (woke < 0 && !p.drill.follows(1)) woke = int(p.drill.ms()); });
        check(woke > 8500 && !p.alive, "who sees me plays by himself, and here he kills me: " + std::to_string(woke));
        check(p.drill.ended() && !p.drill.ended()->won && p.drill.summary().find("Jett 6 killed you") != std::string::npos, p.drill.summary());

        // the one who killed him dies first: he lives
        Played q(m, w, ways);
        q.run(3.5f);
        q.drill.died(2);  // by me
        q.bots.list[2].alive = false;
        q.player.pos = {-2800, 1900, 0};  // out of everything
        q.run(3);
        check(q.bots.list[0].alive && !q.drill.follows(0), "whoever was going to be killed by him goes on by himself");
    }
}

namespace {
    // A drill played by nobody: I stand where it starts, or walk towards them with my eyes open.
    struct Round {
        PlanDrill drill;
        Bots bots;
        Player player;
        bool alive = true;
        float life = 150;
        int shotsAtMe = 0;
        const World& world;
        Round(DrillPlan plan, const World& w, std::shared_ptr<const Ways> ways, int rank = 5) : drill(std::move(plan), {nullptr, rank}, "drill", "a.drill", {}, w, std::move(ways)), world(w) {
            bots.pilot = &drill;
            static const auto stats = weapons();
            bots.arm(stats);
            bots.reset(1);
            drill.reset(3);
            player.pos = drill.plan().start;
            player.onGround = true;
        }
        void run(float seconds, const std::function<void()>& each = {}) {
            const MovementSettings mov;
            for (int k = 0; k < int(seconds * 128); k++) {
                Recorder::Me me;
                me.feet = player.pos;
                drill.see(me);
                drill.adjust(bots.rules);
                bots.step(world, player, mov);
                if (each) each();
                for (const BotShot& s : bots.shots) {
                    shotsAtMe += s.at == -1;
                    if (s.at == -1 && alive && (life -= s.damage) <= 0) alive = false, drill.playerDied();
                }
                bots.shots.clear();
            }
        }
    };

    void drills() {
        const World w = arena();
        const auto ways = waysOf(w);
        DrillPlan p;
        p.start = {-2500, 1500, 0};
        p.seconds = 40;
        p.few = p.many = 100;
        DrillSpot hides;
        hides.pos = {300, 300, 0};
        hides.opens = Vec3{300, 1500, 0};  // comes out into my sight
        hides.yaw = 3.14159f;
        DrillSpot waits;
        waits.pos = {2500, -1500, 0};
        waits.yaw = 1.57f;
        p.spots = {hides, waits};
        Round a(p, w, ways);
        check(a.drill.remaining() == 2 && a.drill.isDrill() && !a.drill.helps() && a.drill.place().bots.living == 2, "the bots of an attack drill");
        // nobody knows of me: he comes out by himself, when he feels like it
        double out = -1, now = 0;
        a.player.pos = {-100, -600, 0};  // against the wall, where nobody sees me
        a.run(20, [&] { now += kStep; for (const Bot& q : a.bots.list) if (out < 0 && q.j.pos.y > 1300) out = now; });
        check(out > 4 && a.alive && a.shotsAtMe == 0, "who hides comes out without knowing where I am: " + std::to_string(out));
        a.run(30);
        check(a.drill.ended() && a.drill.news().text == std::string("TIME OUT"), "and the time ends");

        // in the open in front of one of them
        Round b(p, w, ways, 7);
        b.player.pos = {-1000, 1500, 0};
        b.run(25);
        check(b.shotsAtMe > 0, "and shoots when he sees me");

        // a defense: they keep coming by their ways
        DrillPlan d;
        d.defense = true;
        d.start = {-2500, 1500, 0};
        d.atOnce = 2;
        d.gap = 1;
        for (const float y : {1500.f, 1300.f}) {
            DrillSpot s;
            s.pos = {2500, y, 0};
            s.path = {{500, y, 0}, {-500, 1500, 0}};
            s.yaw = 3.14159f;
            d.spots.push_back(s);
        }
        Round c(d, w, ways, 3);
        c.player.pos = {-2500, -1800, 0};
        float nearest = 1e9f;
        c.run(15, [&] { for (const Bot& q : c.bots.list) if (q.alive) nearest = std::min(nearest, flatDistance(q.j.pos, {-500, 1500, 0})); });
        check(c.drill.crowd()->living(1) == 2 && nearest < 120, "they come by the way they were told: " + std::to_string(nearest));
        for (size_t k = 0; k < c.bots.list.size(); k++)
            if (c.bots.list[k].alive) c.drill.died(k), c.bots.list[k].alive = false, c.bots.list[k].tDeath = 0;
        c.run(8);
        check(c.drill.crowd()->living(1) == 2, "and others come when they die");

        // the spike is mine: they come to defuse it
        DrillPlan s = p;
        s.spike = SpikeSpot{{1000, -1200, 0}, 0, 40};
        Round r(s, w, ways);
        r.player.pos = {-100, -600, 0};
        r.run(38);
        check(r.drill.ended() && r.drill.ended()->how == "defused" && !r.drill.ended()->won, "with a spike they go and defuse it: " + std::string(r.drill.ended() ? r.drill.ended()->how : "nothing"));
    }
}

namespace {
    // Any exercise with a crowd, with me standing where it starts.
    template <class Kind> struct Trying {
        Kind& drill;
        Bots bots;
        Player player;
        bool alive = true;
        float life = 150;
        const World& world;
        Trying(Kind& d, const World& w) : drill(d), world(w) {
            bots.pilot = &drill;
            static const auto stats = weapons();
            bots.arm(stats);
            bots.reset(1);
            player.onGround = true;
            back();
        }
        void back() {
            player.pos = drill.plan().start;
            if constexpr (requires { drill.startLife(); }) life = drill.startLife();
            else life = 150;
            alive = true;
            bots.list.clear();
        }
        void run(float seconds, const std::function<void()>& each = {}) {
            const MovementSettings mov;
            for (int k = 0; k < int(seconds * 128); k++) {
                Recorder::Me me;
                me.feet = player.pos;
                me.vel = player.vel;
                drill.see(me);
                drill.adjust(bots.rules);
                bots.step(world, player, mov);
                if (each) each();
                for (const BotShot& s : bots.shots)
                    if (s.at == -1 && alive && (life -= s.damage) <= 0) alive = false, drill.playerDied();
                bots.shots.clear();
                bots.fells.clear();
                if (drill.over()) drill.playerBack(), back();
            }
        }
    };

    std::shared_ptr<const MapData> aMap() {
        auto d = std::make_shared<MapData>();
        DrillPlan a;
        a.site = "A";
        a.start = {-2500, 0, 0};
        for (const Vec3 v : {Vec3{300, 1500, 0}, Vec3{2500, -1500, 0}, Vec3{1000, 300, 0}, Vec3{2400, 1500, 0}, Vec3{600, -1700, 0}, Vec3{1700, -100, 0}}) {
            DrillSpot s;
            s.pos = v;
            s.yaw = 3.14159f;
            a.spots.push_back(s);
        }
        d->plans.push_back(a);
        DrillPlan b;
        b.defense = true;
        b.start = {1000, 300, 0};
        for (const float y : {1500.f, -1700.f}) {
            DrillSpot s;
            s.pos = {-2500, y, 0};
            s.path = {{-500, y, 0}, {600, y, 0}};
            b.spots.push_back(s);
        }
        d->plans.push_back(b);
        DrillPlan c = a;
        c.spike = SpikeSpot{{1500, 800, 0}, 0, 40};
        for (DrillSpot& s : c.spots) s.pos.x = -s.pos.x;
        d->plans.push_back(c);
        d->spikes.push_back(*c.spike);
        for (const DrillSpot& s : a.spots) d->places.defenders.push_back(s.pos);
        for (const float y : {1500.f, -1700.f, 1200.f}) for (const float x : {-500.f, 100.f, -1500.f}) d->places.attackers.push_back({x, y, 0});
        return d;
    }

    // Hearing, seeing for a moment, and thinking on the way.
    void senses(const World& w, const std::shared_ptr<const Ways>& ways, const std::shared_ptr<const MapData>& data, const Holds& holds) {
        {
            SoundDrill d(holds.all, "", w, ways, data->places.attackers, {nullptr, 3}, {}, {}, HoldDrill::Sound);
            d.reset(9);
            check(d.source == "sound" && d.mode == "training" && !d.card.advice.todo.empty(), "the sound training has its card");
            Trying t(d, w);
            bool came = false, told = false, marked = false;
            int ended = 0;
            bool before = false;
            t.run(90, [&] {
                marked |= !d.cameOut() && !d.marks().empty();
                came |= d.cameOut().has_value();
                const bool is = d.ended().has_value();
                if (is && !before) {
                    ended++;
                    if (d.cameOut()) told |= d.lines("2027-01-02T20:00:00+02:00", {}).size() == 1 && !d.summary().empty();
                }
                before = is;
            });
            check(came && ended >= 2 && told, "somebody comes out, and it says how far off I was: " + std::to_string(ended));
            check(!marked, "nothing shows where he will come from");
        }
        for (const Grade g : {Grade::Learn, Grade::Fade, Grade::Test}) {
            LookDrill d(data, w, ways, g);
            d.reset(4);
            Trying t(d, w);
            t.run(Drill::kCountdown + .5f);
            check(d.black() == 1 && d.them().size() >= 2 && !d.asks(), "first it is black");
            t.run(1);
            check(d.black() == 0, "then it is not");
            int living = 0;
            for (const Bot& b : t.bots.list) living += b.alive && b.life > 0;
            check(living >= int(d.them().size()), "and they are there: " + std::to_string(living) + " of " + std::to_string(d.them().size()));
            for (const Vec3& p : d.them()) check(w.sees(d.plan().start + Vec3{0, 0, 175}, p + Vec3{0, 0, 155}), "in plain view");
            t.run(1);
            check(d.asks() && d.asks()->choices.empty() && !d.ended(), "and then it asks");
            // one click for each of them, at the chest
            const auto them = d.them();
            for (const Vec3& p : them) {
                Recorder::Me me;
                me.feet = t.player.pos;
                const Vec3 to = p + Vec3{0, 0, 120} - (me.feet + Vec3{0, 0, me.eye});
                me.yaw = std::atan2(to.y, to.x), me.pitch = std::atan2(to.z, std::hypot(to.x, to.y));
                d.see(me);
                d.fired(true, false);
            }
            d.answers(-1);
            check(d.ended() && d.ended()->won && d.lines("t", {}).size() == 1 && d.lines("t", {})[0].find("\"found\":" + std::to_string(them.size())) != std::string::npos, "all of them found: " + d.summary());
            d.reset(5);
            t.back();
            t.run(Drill::kCountdown + 2.5f);
            d.answers(-1);
            check(d.ended() && !d.ended()->won, "and without a click none");
        }
        {
            Route r = routeFrom(data->plans[0], w, *ways);
            std::string e;
            r.map = "Ascent";
            for (size_t k = 0; k < r.angles.size(); k++) r.angles[k].chance = 0, r.angles[k].callout = "Place " + std::to_string(k);
            check(settleRoute(r, w, e) && r.angles.size() >= 3, "a route to think on: " + e);
            ThinkDrill d(r, w, ways, Grade::Test);
            d.reset(2);
            check(d.mode == "training" && d.source == "think" && d.card.id == "think", "its name");
            Trying t(d, w);
            int asked = 0, good = 0;
            t.run(40, [&] {
                if (!d.asks()) return;
                check(d.asks()->choices.size() == 3 && std::set<std::string>(d.asks()->choices.begin(), d.asks()->choices.end()).size() == 3, "three different answers");
                asked++;
                d.answers(d.correct());
                good = d.right();
                check(!d.asks(), "one answer for each");
            });
            check(asked >= 3 && good == asked && int(d.lines("t", {}).size()) == asked, "questions on the way: " + std::to_string(asked));
            d.reset(3);
            t.back();
            t.run(25);
            check(d.asked() >= 1 && d.right() == 0, "no answer is a wrong one");
        }
        // the weekly test is the same every time
        std::vector<Vec3> first, second;
        for (std::vector<Vec3>* all : {&first, &second}) {
            ModeDrill d(*modeNamed("weekly"), data, {nullptr, 5}, 3, w, ways);
            d.reset(all == &first ? 1u : 99u);
            for (int k = 0; k < 5; k++) {
                all->push_back(d.plan().start);
                for (size_t i = 0; i < d.crowd()->size(); i++) all->push_back(d.crowd()->scene().actors[i + 1].feet);
                d.playerBack();
            }
            check(d.weekly() && !d.helps(), "without help");
        }
        bool same = first.size() == second.size();
        for (size_t k = 0; same && k < first.size(); k++) same = flatDistance(first[k], second[k]) < 1;
        check(same && first.size() >= 10, "the same fights in the same places");
    }

    // Everybody against everybody, and everybody comes back.
    void game(const World& w, const std::shared_ptr<const Ways>& ways, const std::shared_ptr<const MapData>& data) {
        for (const bool teams : {false, true}) {
            Deathmatch::Setup s;
            s.teams = teams, s.enemies = 6, s.kills = teams ? 12 : 8, s.minutes = 4, s.rank = 7;
            Deathmatch d(s, data, w, ways);
            d.reset(6);
            Trying t(d, w);
            int deaths = 0, most = 0, seenBack = 0;
            std::vector<char> was(13, 1);
            t.run(260, [&] {
                if (!t.alive)
                    if (const auto b = d.comesBack()) t.player.pos = b->feet, t.life = d.startLife(), t.alive = true, deaths++;
                int living = 0;
                for (size_t k = 0; k < d.crowd()->size(); k++) {
                    const bool is = d.crowd()->alive(k);
                    living += is;
                    seenBack += is && !was[k];
                    was[k] = is;
                }
                most = std::max(most, living);
            });
            int all = 0;
            for (const auto& [who, n] : d.standing()) all += n;
            check(most == (teams ? 9 : 6), "all of them: " + std::to_string(most));
            check(d.ended().has_value(), std::string("it ends, ") + (teams ? "in teams" : "alone") + ": " + std::to_string(all));
            check(all >= 6 && seenBack >= 4, "they kill each other and come back: " + std::to_string(all) + ", " + std::to_string(seenBack));
            check(d.myKills() == 0 && d.myDeaths() == deaths + (t.alive ? 0 : 1), "and I did nothing: " + std::to_string(d.myDeaths()) + " of " + std::to_string(deaths));
            RoundReport r;
            const auto lines = d.report("t", {}, r);
            check(lines.size() == 1 && lines[0].find("\"kind\":\"game\"") != std::string::npos && lines[0].find(teams ? "\"place\":null" : "\"place\":") != std::string::npos, "one line for the game");
            if (!teams) check(d.place_() >= 2, "last is not first");
        }
    }

    // A flash, a fire, a slow and a recon.
    void effects() {
        World w;
        w.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        w.add({{400, -300, 0}, {420, 300, 400}});
        w.prepare();
        const auto all = [](const Object&) { return true; };
        check(Effects::caughtBy(0) == 1 && Effects::caughtBy(180) == 0 && Effects::caughtBy(85) > 0 && Effects::caughtBy(85) < 1, "by where one looks");
        const auto play = [&](const std::vector<Object>& o, Effects::Me me, float seconds, Effects& e) {
            Effects::Step sum;
            sum.slow = 1;
            for (int k = 0; k < int(seconds * 128); k++) {
                const auto s = e.step(o, all, double(k) * 1000 / 128, w, me, 1.f / 128);
                sum.damage += s.damage, sum.slow = std::min(sum.slow, s.slow), sum.popped |= s.popped, sum.blinded |= s.blinded, sum.revealed |= s.revealed;
            }
            return sum;
        };
        const std::vector<Object> flash{thing(DrillUse::Flash, {0, 800, 0}, {0, 2000, 150}, 1000, 0, 1, 0)};
        check(flash[0].path.size() == 9 && flash[0].begins() < 200 && flash[0].place(500).y < 1900, "it flies first");
        const float towards = 1.5708f;
        { Effects e; const auto s = play(flash, {{0, 0, 0}, 175, towards, 0, true}, 1.1f, e); check(s.popped && s.blinded && e.white() == 1 && e.flashes() == 1 && e.caught() == 1, "who looks at it sees nothing"); }
        { Effects e; play(flash, {{0, 0, 0}, 175, towards, 0, true}, 4, e); check(e.white() == 0, "for a while"); }
        { Effects e; const auto s = play(flash, {{0, 0, 0}, 175, -towards, 0, true}, 1.1f, e); check(s.popped && !s.blinded && e.white() == 0 && e.flashes() == 1 && e.caught() == 0, "and who turned away does"); }
        { Effects e; const auto s = play({thing(DrillUse::Flash, {900, 0, 0}, {2000, 0, 150}, 1000, 0, 1, 0)}, {{0, 0, 0}, 175, 0, 0, true}, 1.1f, e); check(s.popped && !s.blinded && e.flashes() == 0, "a wall stops it"); }
        { Effects e; const auto s = play({thing(DrillUse::Molly, {100, 0, 0}, {0, 0, 500}, 1000, 2, 1, 0)}, {{0, 0, 0}, 175, 0, 0, true}, 5, e); check(std::fabs(s.damage - 120) < 3, "a fire, as long as it burns: " + std::to_string(s.damage)); }
        { Effects e; const auto s = play({thing(DrillUse::Molly, {100, 0, 0}, {0, 0, 500}, 1000, 2, 1, 0)}, {{900, 900, 0}, 175, 0, 0, true}, 5, e); check(s.damage == 0, "and nothing outside of it"); }
        { Effects e; const auto s = play({thing(DrillUse::Slow, {100, 0, 0}, {0, 0, 500}, 1000, 2, 1, 0)}, {{0, 0, 0}, 175, 0, 0, true}, 2, e); check(s.slow == Effects::kSlows && s.damage == 0, "a slow"); }
        { Effects e; const auto s = play({thing(DrillUse::Recon, {-900, 0, 0}, {-900, 0, 500}, 1000, 0, 1, 0)}, {{0, 0, 0}, 175, 0, 0, true}, 2, e); check(s.revealed, "a recon that sees me tells"); }
        { Effects e; const auto s = play({thing(DrillUse::Recon, {900, 0, 0}, {900, 0, 500}, 1000, 0, 1, 0)}, {{0, 0, 0}, 175, 0, 0, true}, 2, e); check(!s.revealed, "and not through a wall"); }
        DrillPlan p;
        p.map = "Ascent";
        p.spots.resize(2);
        p.spots[1].pos = {500, 0, 0};
        p.uses = {{DrillUse::Smoke, {0, 0, 0}, 6, 2, 0, -1}, {DrillUse::Flash, {100, 0, 0}, 3, 0, 0, 1}};
        std::mt19937 rng(1);
        for (int k = 0; k < 30; k++) {
            const auto t = thingsOf(p, rng);
            check(t.size() == 2 && t[0].kind == Object::Flash && t[0].who == 1 && t[0].from == 3000 && t[1].who == -1 && t[1].from >= 4000 && t[1].from <= 8000 && veilsAt(t, 9500).size() == 1, "what a drill asks for, at its time");
        }
    }

    void playing() {
        const World w = arena();
        const auto ways = waysOf(w);
        const auto data = aMap();
        for (const ModeInfo& m : modes()) {
            ModeDrill d(m, data, {nullptr, 4}, 3, w, ways);
            d.reset(11);
            Trying t(d, w);
            int rounds = 0, people = 0, shots = 0;
            t.run(60, [&] {
                rounds = std::max(rounds, d.round());
                people = std::max(people, d.crowd()->living(1));
                shots += int(t.bots.shots.size());
                for (const Bot& b : t.bots.list) check(!b.alive || (std::fabs(b.j.pos.x) < 3050 && std::fabs(b.j.pos.y) < 2050 && b.j.pos.z > -50), std::string("somebody left the place in ") + m.id);
            });
            check(people >= 1 && !d.card.advice.todo.empty() && d.card.id == m.id, std::string("nobody there, or no card, in ") + m.id);
const std::string id = m.id;
            check(shots > 0 || (id != "blitz" && id != "defender" && id != "waves" && id != "eco-round" && id != "trade"), "nobody ever shoots in " + id);
            check(d.gun().has_value() == (std::string(m.id) == "pistol" || std::string(m.id) == "gun-ladder"), "and only two of them give a gun");
            check(rounds >= 1, "rounds");
        }

        // the places to hold of that map
        const Areas none;
        const Holds all = holdsFrom(data->plans, w, ways.get(), none, data->places);
        check(all.all.size() >= 3 && !all.all[0].watch.empty() && all.all[0].side == "defense", "places to hold come from the drills: " + std::to_string(all.all.size()));
        Holds back;
        std::string e;
        Holds named = all;
        named.map = "Ascent";
        check(readHolds(back, holdsText(named), e) && holdsText(back) == holdsText(named), "and can be written: " + e);
        check(!readHolds(back, "holds 1\nmap A\nhold h1\nend 2\n", e) && !readHolds(back, "holds 1\nmap A\nhold h1\nhold h1\nend 2\n", e), "wrong ones are refused");
        for (const Hold& h : all.all) {
            HoldDrill d({h}, "Ascent.holds", w, ways, data->places.attackers, {nullptr, 2}, {});
            d.reset(5);
            Trying t(d, w);
            int came = 0;
            bool seen = false;
            t.run(40, [&] { came = std::max(came, d.crowd()->living(1)); for (size_t k = 0; k < d.crowd()->size(); k++) seen |= d.crowd()->scene().clearTo(int(k) + 1, 0) > 0; });
            check(came >= 1 && seen && !d.marks().empty(), "they come to " + h.title);
        }
        // through the thin wall, from one side to the other: here every wall lets half of it through
        WallFinder find(w, {{-1000, 500, 0}}, {{900, 500, 0}, {2500, 1500, 0}}, [](const World& world, const Vec3& from, const Vec3& dir, float range) {
            BulletPath p;
            p.until = range;
            if (const RayHit h = world.raycast(from, from + dir * range); h.found) p.after.push_back({h.t * range, .5f});
            return p;
        });
        for (int k = 0; k < 10000 && !find.step(5); k++) {}
        check(find.found().size() == 1 && std::fabs(find.found()[0].left - .5f) < .01f, "a wall worth shooting through");
        if (!find.found().empty()) {
            WallDrill wall(find.found()[0], "walls#0", w, ways, {nullptr, 3});
            wall.reset(2);
            Trying q(wall, w);
            bool behind = false, sawMe = false, shown = false;
            q.run(12, [&] { behind |= wall.crowd()->size() && flatDistance(wall.crowd()->scene().actors[1].feet, {900, 500, 0}) < 90; sawMe |= wall.crowd()->scene().clearTo(1, 0) > 0; shown |= wall.marks().size() == 2; });
            check(behind && !sawMe && shown, "and somebody behind it");
        }

        senses(w, ways, data, all);
        game(w, ways, data);
        effects();

        // a kill, and leaving, wins it
        HoldDrill d({all.all[0]}, "Ascent.holds", w, ways, data->places.attackers, {nullptr, 0}, {});
        d.reset(5);
        Trying t(d, w);
        for (int k = 0; k < 40 && (!d.ended() || !d.leaves()); k++) {
            t.run(.5f);
            if (d.crowd()->size() && d.crowd()->alive(0) && d.played() > 1 && !d.leaves()) {
                d.hitSomebody(0, 0, false);
                t.player.pos = {2900, 1900, 0};  // away from everything
            }
        }
        check(d.leaves(), "after the shot it is time to leave");
    }
}

namespace {
    // A whole match in the arena: one team goes to A or to B and plants, and the other one stands around. Nobody is hurt: what happens then is for the minds.
    std::shared_ptr<const Match> aWholeMatch(const char* id, bool mine, bool fights = false) {
        auto m = std::make_shared<Match>();
        m->id = id;
        m->map = "Ascent";
        m->date = "2027-01-02T20:00:00+02:00";
        for (int s = 0; s < kSeats; s++) m->fighters[size_t(s)] = {s < 5 ? 1 : 2, s % 5 == 0 ? "Jett" : "Omen", (s % 5 == 0 ? "Jett " : "Omen ") + std::to_string(s % 5 == 0 ? 1 + s / 5 : s), mine && s == 0};
        for (int n = 1; n <= 16; n++) {
            trainer::Round r;
            r.number = n;
            r.attackers = n <= 12 ? 1 : 2;
            r.length = 70000;
            const bool b = n % 3 == 0;
            r.winner = r.attackers;
            r.how = "detonate";
            for (int s = 0; s < kSeats; s++) {
                const bool attacks = (s < 5 ? 1 : 2) == r.attackers;
                const float lane = float(s % 5) * 90;
                // over the wall in the middle by one of its two ways
                const std::vector<Vec3> way = !attacks ? std::vector<Vec3>{{s % 2 ? 2400.f : 2000.f, s % 2 ? -1500 + lane : 1300 + lane, 0}}
                    : b ? std::vector<Vec3>{{-2700, -600 + lane, 0}, {-300, -1900 + lane, 0}, {300, -1900 + lane, 0}, {2000, -1700 + lane, 0}}
                        : std::vector<Vec3>{{-2700, -600 + lane, 0}, {-300, 1200 + lane, 0}, {200, 1200 + lane, 0}, {2000, 1300 + lane, 0}};
                size_t leg = 0;
                Vec3 at = way[0];
                for (int ms = -1000; ms <= r.length; ms += 50) {
                    Sample q;
                    q.ms = ms;
                    if (ms > 2000 && leg + 1 < way.size()) {
                        const Vec3 d = way[leg + 1] - at;
                        const float left = std::hypot(d.x, d.y), step = 200 * .05f;
                        at = left <= step ? way[++leg] : at + d * (step / left);
                    }
                    q.feet = at;
                    q.yaw = attacks ? 0.f : 180.f;
                    r.tracks[size_t(s)].push_back(q);
                }
                r.held.push_back({-900, s, n == 1 || n == 13 ? 3 : 13});
                r.health.push_back({-900, s, 100, n == 1 || n == 13 ? 0.f : 50.f});
            }
            const int planter = (r.attackers == 1 ? 0 : 5) + 1;
            r.carries.push_back({-900, planter});
            r.planted = true;
            r.plant = {40000, planter, b ? Vec3{2000, -1610, 0} : Vec3{2000, 1390, 0}, 0, b ? "B" : "A"};
            if (fights) r.blows.push_back({20000, 0, 5, 13, 0, 40, false}), r.deaths.push_back({21000, 5, 0, 13, true, false});
            m->rounds.push_back(std::move(r));
        }
        return m;
    }

    void fullMatch() {
        const World w = arena();
        const auto ways = waysOf(w);
        check(priceOf(13) == 2900 && priceOf(0) == 0 && priceOf(kKnifeThing) == 0, "the prices of the game: " + std::to_string(priceOf(13)));
        {
            Purse p;
            p.best(true);
            check(p.pistol == 3 && p.credits == 100 && p.smokes == 1, "the first round: a Ghost and a smoke, " + std::to_string(p.credits));
            check(p.buy(5) == false && p.buy(0) && p.credits == 600, "and the gun goes back before it begins");
            p.opens();
            p.ends(false, false, 1, false);
            check(p.credits == 600 + 200 + 1900 && p.pistol == 0 && p.lost == 1, "what losing pays: " + std::to_string(p.credits));
            p.best(false);
            check(p.rifle == kNothing && p.credits >= 3900 - 2400 - 800, "and it saves for the next one: " + std::to_string(p.credits));
            Purse rich;
            rich.credits = 9000;
            rich.best(false);
            check(rich.rifle == 13 && rich.armor == 50 && rich.smokes == 2 && rich.updrafts == 1 && rich.credits == 9000 - 2900 - 1000 - 550, "a full buy: " + std::to_string(rich.credits));
            check(rich.shield(25) && rich.credits == 9000 - 2900 - 400 - 550 && rich.buy(17) && rich.credits == 9000 - 4700 - 400 - 550, "changing it");
            rich.opens();
            rich.ends(true, true, 0, true);
            check(rich.rifle == 17 && rich.armor == 25, "who lives keeps it");
        }
        auto rounds = std::make_shared<RealRounds>();
        rounds->add(aWholeMatch("one", true));
        rounds->add(aWholeMatch("two", false));
        check(rounds->matches() == 2 && rounds->count(true) == 32 && rounds->count(false) == 32 && rounds->plants().size() == 32, "two teams in each round");
        {
            RealRounds met(RealRounds::Met), strangers(RealRounds::Strangers);
            for (auto* r : {&met, &strangers}) r->add(aWholeMatch("one", true)), r->add(aWholeMatch("two", false));
            check(met.all().size() == 16 && met.all()[0].met && strangers.matches() == 1 && strangers.all().size() == 32, "only who I met, or only who I did not");
            std::mt19937 rng(1);
            const RealTeam* cheap = rounds->draw(true, true, 800, rng);
            const RealTeam* full = rounds->draw(true, false, 3900, rng);
            check(cheap && cheap->pistol && cheap->worth == 500 && full && !full->pistol && full->worth == 3900, "with about that money");
        }

        // I defend, and nobody gets in their way: it goes like the real one
        FullMatch::Setup s;
        s.rank = 5;
        FullMatch game(rounds, s, w, ways);
        game.reset(4);
        Trying t(game, w);
        check(!game.attacks() && game.buys() && game.roundNumber() == 1 && game.crowd()->size() == 5 && game.placesToStart() == 5, "the first round, and time to buy");
        const Vec3 first = game.plan().start;
        game.startsAt(1);
        check(flatDistance(first, game.plan().start) > 50, "another place to start");
        check(game.startLife() == 100 && game.purse.pistol == 3, "with what can be bought");
        game.ready();
        t.run(3.1f);
        check(!game.buys(), "and it begins when I say so");
        t.player.pos = {-2800, 1900, 0};
        float worst = 0;
        const auto compare = [&] {
            Playback real(*game.real()->match);
            real.open(game.real()->round);
            for (size_t k = 0; k < t.bots.list.size(); k++)
                if (t.bots.list[k].alive) worst = std::max(worst, flatDistance(t.bots.list[k].j.pos, real.at(game.seatOf(k), game.ms()).feet));
        };
        // far from all of them and behind them, as if I was not there
        t.player.pos = {2900, -1900, -3000};
        t.run(38, compare);
        check(worst < 15 && !game.spike() && !game.ended(), "nobody gets in their way: they are where they were, " + std::to_string(worst));
        t.run(3);
        check(game.spike() && !game.spike()->ours() && std::fabs(game.ms() - 41000) < 200 && game.spike()->left() > 43, "and plant when they planted");
        check(game.news().text.empty(), "and it goes on");
        t.run(45);
        check(game.ended() && !game.ended()->won && game.ended()->how == "exploded" && *game.score() == std::pair(0, 1) && game.job().find('#') != std::string::npos, "until it explodes");
        const int poor = game.purse.credits;
        t.run(6);
        check(game.roundNumber() == 2 && game.buys() && game.purse.credits <= poor, "the next round");

        // I am in their way
        game.ready();
        t.run(3.1f);
        t.player.pos = {700, 1400, 0};
        int woke = 0;
        t.run(40, [&] { int n = 0; for (size_t k = 0; k < 5; k++) n += game.crowd()->alive(k) && !game.crowd()->scripted(k); woke = std::max(woke, n); });
        check(woke > 0 || game.ended(), "who sees me plays by himself");

        // the whole of it, with all of them dying one after the other: thirteen rounds and the sides
        FullMatch all(rounds, s, w, ways);
        all.reset(9);
        Trying q(all, w);
        bool attacked = false, smoked = false;
        for (int guard = 0; guard < 40 && !all.matchOver(); guard++) {
            all.ready();
            q.run(3.2f);
            attacked |= all.attacks();
            const bool wins = guard % 2 == 0 || guard > 22;
            q.player.pos = wins ? Vec3{2900, -1900, -3000} : q.player.pos;
            if (wins)
                for (size_t k = 0; k < q.bots.list.size(); k++) q.run(.2f), all.died(k), q.bots.list[k].alive = false;
            else q.alive = false, all.playerDied();
            q.run(.1f, [&] { smoked |= !all.veils().empty(); });
            check(all.ended().has_value(), "the round is over");
            q.run(5.2f);
        }
        check(all.matchOver() && all.matchWon() && all.score()->first == 13 && attacked && all.story().size() >= 22, "first to thirteen: " + std::to_string(all.score()->first) + " - " + std::to_string(all.score()->second));

        // I attack: the spike is mine, and they come for it
        FullMatch::Setup on = s;
        on.attacksFirst = true;
        on.enemies = 3;
        on.shoots = false;
        FullMatch mine(rounds, on, w, ways);
        mine.reset(3);
        Trying p(mine, w);
        mine.ready();
        p.run(3.1f);
        check(mine.attacks() && mine.carries() && mine.crowd()->size() == 3 && !mine.canPlant({0, 0, 0}) && mine.canPlant({2000, 1500, 0}), "where I can plant");
        p.player.pos = {2000, 1500, 0};
        p.run(4.2f, [&] { mine.plants(true); });
        check(mine.spike() && mine.spike()->ours(), "planted");
        p.player.pos = {-2900, -1900, 0};
        for (int k = 0; k < 44 && !mine.ended(); k++) p.run(1);
        check(mine.ended() && mine.ended()->how == "defused", "and they defuse it when nobody is there: " + std::string(mine.ended() ? mine.ended()->how : "nothing"));

        // with four teammates and everybody of the match, and I do nothing: it is the match
        auto fought = std::make_shared<RealRounds>();
        const auto real = aWholeMatch("real", true, true);
        fought->add(real);
        FullMatch::Setup again = s;
        again.again = real;
        again.mates = 4;
        FullMatch same(fought, again, w, ways);
        same.reset(1);
        Trying r(same, w);
        check(same.attacks() && same.crowd()->size() == 9 && same.real()->match == real && same.real()->round == 0 && same.carries(), "my place in the same match");
        same.ready();
        r.run(3.1f);
        r.run(20);
        check(same.crowd()->living(0) == 4 && same.crowd()->living(1) == 5, "everybody is there");
        r.alive = false;
        same.playerDied();
        check(!same.ended() && same.canSkip(), "my team goes on without me");
        same.skips();
        check(same.ended().has_value(), "and I do not have to wait");
    }
}

int main() {
    std::string texts;
    check(readWholeFile(CONTENT_FILE, texts) && loadContent(texts, "nowhere").empty(), "the texts of the program");
    playing();
    drills();
    again();
    habits();
    knowing();
    shooting();
    fighting();
    fullMatch();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures;
}
