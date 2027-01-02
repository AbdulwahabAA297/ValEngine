// The fight report, in made-up fights: what each number has to be is known beforehand.
#include "trainer/results.h"
#include "trainer/stop_trainer.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>

using namespace trainer;

namespace {
    int failures = 0;
    void check(bool ok, const char* what, double got = 0) {
        if (!ok) {
            std::printf("FAIL %s (%g)\n", what, got);
            failures++;
        }
    }
    bool near(double a, double b, double off) { return std::fabs(a - b) <= off; }
    constexpr float kStep = 1.f / 128;

    // A floor, and a wall from x = 500 to 540 that ends at y = 0: on the side of y < 0 one sees past it.
    World corner() {
        World w;
        w.add(Box{{-3000, -3000, -50}, {5000, 3000, 0}});
        w.add(Box{{500, 0, 0}, {540, 3000, 400}});
        w.prepare();
        return w;
    }

    struct Match {
        World world = corner();
        Recorder r;
        Recorder::Me me;
        std::vector<Recorder::Enemy> them;
        explicit Match(std::vector<Recorder::Enemy> enemies, std::vector<Vec3> places = {}) : them(std::move(enemies)) {
            r.start(std::move(places));
        }
        void run(float seconds, const std::function<void()>& each = [] {}) {
            for (int k = 0; k < int(std::lround(seconds * 128)); k++) {
                me.feet = me.feet + me.vel * kStep;
                each();
                r.step(world, me, them, kStep);
            }
        }
        void look(const Vec3& at) {
            const Vec3 d = at - me.feet - Vec3{0, 0, me.eye};
            me.yaw = std::atan2(d.y, d.x);
            me.pitch = std::atan2(d.z, std::hypot(d.x, d.y));
        }
    };

    // I come out from behind the wall, stop, aim and shoot.
    void wide() {
        Match m({{{1500, 100, 0}}}, {{1500, 100, 0}, {2500, 200, 0}, {1500, 2000, 0}});
        m.me.feet = {0, 300, 0};
        m.look({1500, 100, 155 + 50});  // 50 cm over his head
        m.run(1);
        check(m.r.soFar().fights.empty(), "nobody is seen through the wall");
        m.me.vel = {0, -500, 0};
        double seenAt = -1;
        m.run(.85f, [&] {
            m.look({1500, 100, 155 + 50});
            if (seenAt < 0 && !m.r.soFar().fights.empty()) seenAt = m.r.now();
        });
        check(seenAt > 0, "he comes into view");
        m.me.vel = {};
        m.run(.2f);
        m.look({1500, 100, 155});
        m.run(.05f);
        const double shotAt = m.r.now();
        m.r.shot(.25f, 0);
        m.r.hit(0, 1, true, false);
        m.them[0].alive = false;
        m.me.vel = {0, 500, 0};
        m.run(1.2f);
        const RoundReport r = m.r.finish();
        check(r.fights.size() == 1 && r.kills == 1 && r.head == 1, "one fight, won");
        const Fight& f = r.fights.at(0);
        check(f.result == FightEnd::Won && f.number == 1 && f.bullets == 1 && f.movingBullets == 0, "with one bullet");
        check(f.heightCm && near(*f.heightCm, 50, 3), "the crosshair was 50 cm over his head", f.heightCm.value_or(-1));
        check(f.side && std::fabs(*f.side) < .5f && *f.height > 1, "and straight to the side", f.side.value_or(-1));
        check(f.firstBullet && near(*f.firstBullet, (shotAt - seenAt) * 1000, 12), "how long until the first bullet", f.firstBullet.value_or(-1));
        check(f.moving && !*f.moving && f.stop && near(*f.stop, 250, 12), "250 ms after standing", f.stop.value_or(-1));
        check(f.strafe && *f.strafe == Went::Left, "I was going to the left, which is towards lower y");
        check(f.clickedEarly && !*f.clickedEarly && *f.aimOff < .2f, "with the crosshair on him", f.aimOff.value_or(-1));
        check(f.peek == Peek::Wide && f.openTo == 1 && !f.oneAtATime && f.backToCover, "a wide peek, and back behind the wall");
        check(f.distance > 14 && f.distance < 16.5f, "how far he was", f.distance);
        check(f.bodyShown && *f.bodyShown > 90, "all of me was in view", f.bodyShown.value_or(-1));
        check(f.anglesOpen == 2, "another place came into view at the same moment, and the far one did not", f.anglesOpen);
        check(f.mistakes() == std::vector<Mistake>{TooHigh}, "the mistake was the height");
    }

    void moving() {
        Match m({{{1500, -400, 0}}});
        m.me.feet = {0, -400, 0};
        m.look({1500, -400, 155});
        m.run(.5f);
        m.me.vel = {0, 500, 0};  // to the right: higher y, looking along x
        m.run(.3f);
        m.r.shot(.25f, 4);
        m.me.vel = {};
        m.run(.1f);
        m.r.shot(.5f, 0);
        m.r.hurt(0, {1500, -400, 155}, {-1, 0, 0}, 0, true);
        m.me.alive = false;
        m.run(.1f);
        const RoundReport r = m.r.finish();
        const Fight& f = r.fights.at(0);
        check(f.result == FightEnd::Lost && f.bullets == 2 && f.movingBullets == 1 && r.movingBullets == 1 && r.bursts == 1 && r.burstsMoving == 1, "lost, with the first bullet on the run");
        check(f.moving.value_or(false) && near(*f.speed, 500, 1), "how fast", f.speed.value_or(-1));
        check(f.stop && near(*f.stop, -8, 12), "it came just before standing", f.stop.value_or(1));
        check(f.strafe == Went::Right, "going to the right");
        check(r.mistake() == ShotMoving, "and that is the mistake");
        check(r.errors.size() == 2 && r.errors[0].fast && r.errors[0].moving == 4, "for the graph");
    }

    void early() {
        Match m({{{1500, 0, 0}}});
        m.me.feet = {0, -500, 0};
        m.run(.3f);
        // turning fast towards him, and clicking 5 degrees before
        const float target = std::atan2(500.f, 1500.f);
        m.me.yaw = target - .6f;
        m.run(.1f, [&] { m.me.yaw += .04f; });
        m.me.yaw = target - 5 / 57.3f;
        m.r.step(m.world, m.me, m.them, kStep);
        m.r.shot(.25f, 0);
        m.run(.1f);
        const RoundReport r = m.r.finish();
        const Fight& f = r.fights.at(0);
        check(f.clickedEarly.value_or(false) && near(*f.aimOff, 5, .8), "clicked before the crosshair got there", f.aimOff.value_or(-1));
        check(f.result == FightEnd::BrokeOff, "and nobody died");
        check(!f.stop && !f.strafe, "standing all along");
    }

    void surprised() {
        // two of them see me while I look the other way
        Match m({{{1500, -1000, 0}}, {{1500, -900, 0}}});
        m.me.feet = {0, -500, 0};
        m.me.yaw = 2.5f;
        m.me.height = 156;
        m.me.eye = 135;
        m.me.dashReady = true;
        m.me.reloading = true;
        m.me.bullets = 7;
        m.run(1);
        check(m.r.soFar().fights.empty(), "somebody behind me is not a fight yet");
        m.r.shotAtMe(1);
        m.run(.1f);
        // in the head of somebody crouched
        const Vec3 from{1500, -900, 155}, to{0, -500, 115}, d = to - from;
        m.r.hurt(1, from, d * (1 / std::sqrt(dot(d, d))), 1, true);
        m.me.alive = false;
        const RoundReport r = m.r.finish();
        check(r.fights.size() == 1 && r.fights[0].who == 1, "only the one who shot", double(r.fights.size()));
        const Fight& f = r.fights.at(0);
        check(f.result == FightEnd::Lost && f.didNotClear && !f.height && !f.firstBullet && !f.moving, "a place I had not looked at");
        check(f.openTo == 2 && !f.oneAtATime, "open to two", f.openTo);
        check(f.crouchCost && f.reloadBullets == 7 && f.dashReady.value_or(false), "crouched, reloading and with the dash");
        check(f.heSawFirst && near(*f.heSawFirst, 0, 20) && f.bodyShown.value_or(0) > 90, "both lines were there from the start");
        const auto all = f.mistakes();
        check(all.size() == 5 && all[0] == DidNotClear && r.mistake() == DidNotClear, "what went wrong, the worst first", double(all.size()));
    }

    void heldAndPeeks() {
        // he comes out to me
        Match held({{{1500, 900, 0}}});
        held.me.feet = {0, 300, 0};
        held.look({1500, -100, 155});
        held.run(.5f);
        held.run(1.2f, [&] { held.them[0].feet.y -= 900 * kStep; });
        held.r.shot(.25f, 0);
        held.r.hit(0, 0, true, true);
        const RoundReport h = held.r.finish();
        check(h.fights.size() == 1 && h.fights[0].peek == Peek::Held && h.fights[0].through == Fight::Wall, "held");

        // the same place twice without moving: out, a bullet, back, out again
        Match twice({{{1500, 100, 0}}});
        twice.me.feet = {0, 300, 0};
        const auto go = [&](float speed, float seconds) {
            twice.me.vel = {0, speed, 0};
            twice.run(seconds, [&] { twice.look({1500, 100, 155}); });
            twice.me.vel = {};
        };
        go(-500, .85f);
        twice.run(.2f);
        twice.r.shot(.25f, 0);
        go(500, .85f);
        twice.run(1.7f);
        go(-500, .85f);
        twice.run(.2f);
        twice.r.shot(.25f, 0);
        twice.run(.1f);
        const RoundReport t = twice.r.finish();
        check(t.fights.size() == 2 && !t.fights[0].samePeek && t.fights[1].samePeek && t.fights[0].result == FightEnd::BrokeOff, "the same peek twice", double(t.fights.size()));

        // somebody who only crosses the screen
        Match crossing({{{1500, -900, 0}}});
        crossing.me.feet = {0, -500, 0};
        crossing.run(1);
        check(crossing.r.soFar().fights.size() == 1 && crossing.r.finish().fights.empty(), "without a bullet there was no fight");

        // smoke
        Match smoke({{{1500, -500, 0}}});
        smoke.me.feet = {0, -500, 0};
        smoke.look({1500, -500, 155});
        smoke.world.veils.push_back({{750, -500, 150}, 200});
        smoke.run(.5f);
        check(smoke.r.soFar().fights.empty(), "nobody is seen through smoke");
        smoke.r.shot(.25f, 0);
        smoke.r.hit(0, 0, true, false);
        check(smoke.r.finish().fights.at(0).through == Fight::Smoke, "but he can be hit through it");
    }

    void weapons() {
        std::map<std::string, Table> tables;
        std::ifstream f(STATS_FILE);
        for (std::string l; std::getline(f, l);) {
            std::istringstream s(l);
            std::string gun, name;
            s >> gun >> name;
            auto& v = tables[gun][name];
            for (float x; s >> x;) v.push_back(x);
        }
        std::map<std::string, WeaponStats> all;
        for (const auto& [name, t] : tables) all[name] = WeaponStats::assemble(t);
        const float vandal = accurateSpeed(all.at("Vandal"));
        check(near(vandal, 148, 3), "the Vandal is accurate until 148 cm per second", vandal);
        for (const auto& [name, w] : all) {
            const float s = accurateSpeed(w);
            check(s > 20 && s <= 675, name.c_str(), s);
        }
    }
}

namespace {
    void results() {
        Context c;
        c.run = "k3v9";
        c.map = "Ascent";
        c.mode = "drill";
        c.source = "a \"site\".drill";
        c.round = 4;
        c.rank = "Platinum";
        c.weapon = "Vandal";
        c.ammo = "reserve";
        c.agent = "Jett";
        Fight f;
        f.number = 2;
        f.enemy = {6503.6f, -7342.2f, 501};
        f.height = -1.3f;
        f.side = -.04f;
        f.heightCm = -58.3f;
        f.firstBullet = 412.4f;
        f.bullets = 6;
        f.moving = true;
        f.stop = -95.f;
        f.strafe = Went::Right;
        f.clickedEarly = true;
        f.result = FightEnd::Lost;
        f.openTo = 2;
        f.peek = Peek::Wide;
        f.enemyGun = 12;
        f.bodyShown = 64;
        const std::string l = fightLine("2027-01-02T21:13:58+02:00", c, f);
        check(l.starts_with("{\"v\":1,\"kind\":\"fight\",\"time\":\"2027-01-02T21:13:58+02:00\",\"run\":\"k3v9\",\"session\":null,\"map\":\"Ascent\",") && l.back() == '}', "how a line starts");
        for (const char* has : {"\"source\":\"a \\\"site\\\".drill\"", "\"enemy_x\":6503.6", "\"height_deg\":-1.3", "\"side_deg\":0.0", "\"first_bullet_ms\":412", "\"stop_ms\":-95", "\"strafe\":\"right\"",
                 "\"click\":\"early\"", "\"result\":\"lost\"", "\"open_to\":2", "\"stopped\":false", "\"dash_ready\":null", "\"enemy_weapon\":\"Phantom\"", "\"body_shown\":64", "\"through\":null",
                 "\"burst_limit\":null", "\"game_speed\":100", "\"help\":\"play\""}) check(l.find(has) != l.npos, has);
        // the keys of the format, in its own example
        for (const char* key : {"v", "kind", "time", "run", "session", "map", "mode", "source", "round", "retry", "rank", "habits", "weapon", "ammo", "abilities", "burst_limit", "stop_trainer", "weekly", "plan",
                 "help", "game_speed", "agent", "fight", "enemy_x", "enemy_y", "enemy_z", "enemy_crouched", "my_x", "my_y", "my_z", "callout", "distance_m", "height_deg", "side_deg", "height_cm", "first_bullet_ms",
                 "bullets", "moving_bullets", "moving", "speed", "stop_ms", "strafe", "aim_off_deg", "aim_speed", "click", "result", "open_to", "did_not_clear", "same_peek_twice", "one_at_a_time", "peek",
                 "angles_open", "seen_before_shot_ms", "stopped", "back_to_cover", "dash_ready", "enemy_weapon", "he_saw_first_ms", "body_shown", "crouched", "crouch_cost", "reload_bullets_left", "through"})
            check(l.find("\"" + std::string(key) + "\":") != l.npos, key);
        RoundReport r;
        r.fights = {f};
        r.seconds = 18.42;
        r.kills = 2;
        const std::string round = roundLine("2027-01-02T21:14:05+02:00", c, r, {false, "died", 5, "", {}});
        check(round.ends_with("\"result\":\"lost\",\"ended\":\"died\",\"seconds\":18.4,\"bots\":5,\"kills\":2,\"fights\":1,\"job\":null,\"job_done\":null,\"mistake\":\"open_to_two\"}"), "a round");
        const std::string t = timeNow();
        check(t.size() == 25 && t[10] == 'T' && (t[19] == '+' || t[19] == '-') && t[22] == ':', t.c_str());
        check(newRun() != newRun() && newRun().size() == 8, "each visit has its own id");

        const auto folder = std::filesystem::temp_directory_path() / "trainer_results_tests";
        std::error_code e;
        std::filesystem::remove_all(folder, e);
        check(addResults(folder, "2027-01-02T21:14:05+02:00", {"{1}", "{2}"}) && addResults(folder, "2027-01-31T21:14:05+02:00", {"{3}"}) && addResults(folder, "2027-02-01T21:14:05+02:00", {"{4}"}), "they are added");
        const auto read = [&](const char* name) {
            std::stringstream s;
            s << std::ifstream(folder / name, std::ios::binary).rdbuf();
            return s.str();
        };
        check(read("2027-01.jsonl") == "{1}\n{2}\n{3}\n" && read("2027-02.jsonl") == "{4}\n", "to the file of the month");
        std::ofstream(folder / "2027-01.jsonl", std::ios::binary | std::ios::app) << "{cut";
        addResults(folder, "2027-01-31T22:14:05+02:00", {"{5}"});
        check(read("2027-01.jsonl") == "{1}\n{2}\n{3}\n{cut\n{5}\n", "a line that was cut does not spoil the next one");
        std::filesystem::remove_all(folder, e);
        check(fightText(f).find("58 cm under") != std::string::npos && fightText(f).find("95 ms too early") != std::string::npos, fightText(f).c_str());
    }
}

namespace {
    void stopping() {
        StopTrainer t;
        check(t.allows(StopTrainer::Off, true, true) && t.bullet(StopTrainer::Off, true, true) && t.counted() == 0, "off, it is a normal gun");
        check(!t.allows(StopTrainer::Lock, true, true) && !t.allows(StopTrainer::Lock, true, true) && t.counted() == 1 && t.clean() == 0, "locked on the run, and one press is one mistake");
        check(t.allows(StopTrainer::Lock, true, false) && t.bullet(StopTrainer::Lock, true, false) && t.counted() == 1, "it fires once standing, and that press was already counted");
        t.allows(StopTrainer::Lock, false, false);
        check(t.allows(StopTrainer::Lock, true, false) && t.bullet(StopTrainer::Lock, true, false) && t.clean() == 1, "a clean one");
        check(t.allows(StopTrainer::Show, true, true) && !t.bullet(StopTrainer::Show, true, true) && t.bullet(StopTrainer::Show, true, false), "shown: it fires, and does nothing on the run");
        check(t.bullet(StopTrainer::Test, true, true), "in the test it is a normal gun");
        StopTrainer a;
        const auto press = [&](bool fast) {
            a.allows(StopTrainer::Automatic, false, fast);
            if (a.allows(StopTrainer::Automatic, true, fast)) a.bullet(StopTrainer::Automatic, true, fast);
        };
        for (int k = 0; k < 9; k++) press(false);
        check(a.level == StopTrainer::Lock && !a.changed, "not before ten");
        press(true);
        check(a.level == StopTrainer::Show && a.changed && a.counted() == 0, "nine clean ones out of ten, and it goes up");
        for (int k = 0; k < 10; k++) press(false);
        check(a.level == StopTrainer::Test, "up to the test");
        for (int k = 0; k < 10; k++) press(k % 2 == 0);
        check(a.level == StopTrainer::Show, "and down with five");
    }
}

int main() {
    stopping();
    results();
    wide();
    moving();
    early();
    surprised();
    heldAndPeeks();
    weapons();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures;
}
