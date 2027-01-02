// Bots with a mind of their own: what they can know, how fast and how well they shoot by the person they are, and that they fight each other.
#include "trainer/crowd.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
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

int main() {
    habits();
    knowing();
    shooting();
    fighting();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures;
}
