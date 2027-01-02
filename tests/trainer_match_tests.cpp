// Real matches: reading the file, seeing any of its moments and checking it on a map. The match here is made up.
#include "game/bots/bots.h"
#include "trainer/belongings.h"
#include "trainer/film.h"
#include "trainer/passes.h"
#include "trainer/utility.h"
#include "trainer/viewer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

using namespace trainer;

namespace {
    int failures = 0;
    void check(bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL %s\n", what);
            failures++;
        }
    }
    bool near(float a, float b, float off = .1f) { return std::fabs(a - b) <= off; }

    struct Maker {
        std::string text;
        int samples = 0;
        void line(const std::string& l) { text += l + "\n"; }
        void sample(int ms, float x, float y, float z, float yaw, float pitch = 0, int flags = 0) {
            char t[160];
            std::snprintf(t, sizeof t, "%d %.2f %.2f %.2f %.2f %.2f %d", ms, double(x), double(y), double(z), double(yaw), double(pitch), flags);
            line(t);
            samples++;
        }
        std::string end() { return text + "end " + std::to_string(samples) + "\n"; }
    };

    // Two rounds on a flat floor at 0. In the first one player 1 stands at the origin looking at player 6, who walks along x = 1000 and dies.
    Maker madeUp() {
        Maker m;
        for (const char* l : {"match 1", "id test1", "map Range", "mode other", "date 2027-01-02", "player 1 1 Jett 1 Jett 1", "player 2 1 Sova 0 Sova 1",
                 "player 3 1 Sage 0 Sage 1", "player 4 1 Omen 0 Omen 1", "player 5 1 KAY/O 0 KAY/O 1", "player 6 2 Jett 0 Jett 2", "player 7 2 Breach 0 Breach 1",
                 "player 8 2 Raze 0 Raze 1", "player 9 2 Viper 0 Viper 1", "player 10 2 Cypher 0 Cypher 1"})
            m.line(l);
        m.line("round 1 2 20000");
        m.line("score 0 0");
        m.line("track 1");
        for (int t = -5000; t <= 20000; t += 50) m.sample(t, 0, 0, 100.3f, 0);
        m.line("track 6");
        for (int t = -5000; t <= 8000; t += 50) m.sample(t, 1000, float(t) / 10 - 800, 100.3f, 180);
        m.line("track 7");
        // stands, crouches at 2000 and stands again at 4000, as in the replays: the middle comes down little by little
        for (int t = -5000; t <= 20000; t += 50) {
            const float down = std::clamp(std::min(float(t - 2000), float(4275 - t)) / 275, 0.f, 1.f);
            m.sample(t, -900, 300, 100.3f - 20 * down, t < 1000 ? 170.f : -170.f, 0, t >= 2000 && t < 4000 ? 1 : 0);
        }
        m.line("track 8");
        for (int t = -5000; t <= 20000; t += 50) m.sample(t, t < 3000 ? 2000.f : 3000.f, 0, 100.3f, 0, 0, t == 3000 ? 16 : 0);
        m.line("weapon -5000 1 Vandal");
        m.line("weapon 1000 1 Knife");
        m.line("weapon 5000 1 Vandal");
        m.line("weapon 9000 1 SomethingNew");
        m.line("life -5000 1 100 50");
        m.line("life 6000 1 60 10");
        m.line("shot 8000 1 Vandal 0.00 0.00");
        m.line("shot 7900 1 Vandal - -");
        m.line("hit 8000 1 6 Vandal head 156 0");
        m.line("kill 8000 1 6 Vandal 1 0");
        m.line("revive 11000 6");
        m.line("somethinglater 5 6 7");
        m.line("cast 31200 7 E Dark Cover");
        m.line("carry -5000 7");
        m.line("carry 5000 0");
        m.line("carry 6000 7");
        m.line("weapon 9000 7 Spike");
        m.line("plantstart 9000 7");
        m.line("plant 13000 7 -860.0 300.0 0.5 - A");
        m.line("defusestart 15000 1");
        m.line("defusestop 16000 1");
        m.line("won 2 time");
        m.line("round 2 2 5000");
        m.line("score 0 1");
        m.line("won 2 elimination");
        return m;
    }

    std::string errorOf(const std::string& text) {
        Match m;
        std::string e;
        return readMatch(m, text, e) ? "" : e.empty() ? "no reason" : e;
    }
    std::string with(std::string text, const std::string& from, const std::string& to) {
        const size_t at = text.find(from);
        check(at != text.npos, from.c_str());
        return at == text.npos ? text : text.replace(at, from.size(), to);
    }

    void reading() {
        const std::string text = madeUp().end();
        Match m;
        std::string e;
        check(readMatch(m, text, e), e.c_str());
        check(m.map == "Range" && m.rounds.size() == 2 && m.me() == 0, "the top of the file");
        check(m.fighters[4].agent == "KAY/O" && m.fighters[4].label == "KAY/O 1" && m.fighters[9].team == 2, "the players");
        const Round& r = m.rounds[0];
        check(r.attackers == 2 && r.length == 20000 && r.winner == 2 && r.how == "time", "the round");
        check(r.shots.size() == 2 && r.shots[0].ms == 7900 && !r.shots[0].known && r.shots[1].known, "the shots, by time");
        check(r.blows.size() == 1 && r.blows[0].region == 1 && r.blows[0].damage == 156, "the hits");
        check(r.planted && r.plant.site == "A" && r.plant.who == 6 && near(r.plant.at.z, .5f), "the plant");
        check(r.held.size() == 5 && r.held[3].thing + r.held[4].thing == kAbilityThing + kSpikeThing, "a weapon nobody knows is an ability");
        check(thingOf("Operator") == 17 && std::string(thingName(13)) == "Vandal" && thingOf("-") == kNothing && isGun(0) && !isGun(kKnifeThing), "the weapons");
        std::string crlf = "\xef\xbb\xbf";
        for (const char c : text) crlf += c == '\n' ? "\r\n" : std::string(1, c);
        check(errorOf(crlf).empty(), "the ends of the lines of Windows");
        const MatchHead h = headOf(text);
        check(h.whole && h.error.empty() && h.map == "Range" && h.agent == "Jett" && h.score[1] == 2 && h.rounds == 2 && h.date == "2027-01-02", "the head");
    }

    void refusing() {
        const std::string text = madeUp().end();
        check(errorOf("drill 1\n").starts_with("Line 1:"), "another file");
        check(errorOf(with(text, "match 1", "match 2")).find("newer") != std::string::npos, "a newer file");
        check(errorOf(text.substr(0, text.find('\n', text.size() / 2) + 1)).find("not whole") != std::string::npos, "half a file");
        check(!errorOf(with(text, "\nend ", "\nend 1")).empty(), "another number of places");
        check(!errorOf(text + "round 3 1 5\n").empty(), "something after the end");
        check(!errorOf(with(text, "kill 8000 1 6", "kill 8000 1 11")).empty(), "a player 11");
        check(!errorOf(with(text, "kill 8000 1 6 Vandal 1 0", "kill 8000 1 6")).empty(), "a kill with something missing");
        check(!errorOf(with(text, "player 9 2 Viper 0 Viper 1\n", "")).empty(), "nine players");
        check(!errorOf(with(text, "map Range", "map ../Range")).empty(), "a map that is a way out of the folder");
        check(!errorOf(with(text, "-5000 0.00 0.00", "-5000 nan 0.00")).empty(), "a place that is no number");
        check(!errorOf(with(text, "round 2 2", "round 3 2")).empty(), "a round that is missing");
        std::vector<std::string> every;
        Match ignored;
        std::string first;
        check(!readMatch(ignored, with(with(text, "kill 8000 1 6", "kill 8000 1 11"), "shot 7900 1", "shot 7900 99"), first, &every) && every.size() == 2 && first == every[0], "all that is wrong, and not only the first thing");
        every.clear();
        check(readMatch(ignored, text, first, &every) && every.empty(), "nothing is wrong with a good one");
        check(headOf("match 1\nmap Range\n").error.find("whole") != std::string::npos, "the head of half a file");
        check(!headOf("").error.empty() && !headOf("hello").error.empty(), "the head of another file");
    }

    void seeing() {
        Match m;
        std::string e;
        readMatch(m, madeUp().end(), e);
        Playback p(m);
        p.open(0);
        check(p.first() == Playback::kBefore && p.last() == 20000, "where a round starts and ends");
        const Seen a = p.at(5, 4025);
        check(a.there && near(a.feet.y, 402.5f - 800) && near(a.feet.z, 0) && near(a.vel.y, 100, 1), "between two places");
        check(near(a.eye(), 175) && near(a.height, 196), "standing");
        check(near(p.at(6, 975).yaw, 3.14159f, .01f) || near(p.at(6, 975).yaw, -3.14159f, .01f), "the short way round");
        const Seen down = p.at(6, 3000), middle = p.at(6, 2137.5), up = p.at(6, 5000);
        check(near(down.height, 156) && near(down.eye(), 135) && near(down.feet.z, 0), "crouched");
        check(middle.height > 166 && middle.height < 186 && near(middle.feet.z, 0, 2), "on the way down the feet stay on the floor");
        check(near(up.height, 196) && near(up.feet.z, 0), "and up again");
        check(near(p.at(7, 2990).feet.x, 2000) && near(p.at(7, 3000).feet.x, 3000), "a leap is not a walk");
        check(p.alive(5, 7999) && !p.alive(5, 8000) && !p.at(5, 9000).there, "dies");
        check(p.alive(5, 11000) && p.living(2, 9000) == 2 && p.living(2, 11000) == 3, "comes back");
        check(p.lastDeath(5, 9000) && p.lastDeath(5, 9000)->killer == 0 && !p.lastDeath(0, 9000), "who killed it");
        check(!p.at(1, 0).there && !p.alive(1, 0), "somebody without places");
        check(p.holds(0, 0) == 13 && p.holds(0, 1000) == kKnifeThing && p.holds(0, 5000) == 13 && p.holds(0, 9500) == kAbilityThing, "what is in the hands");
        check(p.life(0, 5999)[1] == 50 && p.life(0, 6000)[0] == 60, "the life");
        check(p.spike(0).state == SpikeNow::Carried && p.spike(0).who == 6, "the spike in the hands of somebody");
        const SpikeNow fallen = p.spike(5500);
        check(fallen.state == SpikeNow::Dropped && near(fallen.at.x, -900) && near(fallen.at.z, 0), "on the floor, where it fell");
        check(p.spike(10000).state == SpikeNow::Planting && near(p.spike(10000).since, 1), "being planted");
        check(p.spike(14000).state == SpikeNow::Planted && p.spike(14000).who == kNobody, "planted");
        check(p.spike(15500).who == 0 && p.spike(17000).who == kNobody, "being defused, and not any more");
        int shots = 0;
        Playback::between(p.round().shots, 7900, 8000, [&](const trainer::Shot& s) { shots += s.ms; });
        check(shots == 8000, "each thing that happens is seen once");
        p.open(7);
        check(p.index() == 1 && !p.at(0, 0).there, "the last round, which nobody played");
        check(near(turned(170, -170, .5f), 180) && near(turned(-170, 170, .5f), -180) && near(turned(10, 20, .5f), 15), "turning");
    }

    void checking() {
        Match m;
        std::string e;
        readMatch(m, madeUp().end(), e);
        World open;
        open.add(Box{{-5000, -5000, -50}, {5000, 5000, 0}});
        open.prepare();
        std::atomic<bool> stop{false};
        const Measures good = measure(m, open, stop);
        check(good.done && good.standing > 20 && good.onFloor == good.standing && good.inWalls == 0 && good.throughWalls == 0, "on the floor of the map");
        check(good.gunKills == 1 && good.aimed == 1 && good.clear == 1 && good.plantsOnFloor == 1 && good.plantsNear == 1, "the kill and the plant");
        check(good.defuses == 1 && good.defusesNear == 0, "somebody cannot defuse from so far");
        World wrong;
        wrong.add(Box{{-5000, -5000, -70}, {5000, 5000, -20}});
        wrong.add(Box{{400, -3000, -20}, {450, 3000, 400}});
        wrong.add(Box{{2500, -500, -20}, {2550, 500, 400}});
        wrong.prepare();
        const Measures bad = measure(m, wrong, stop);
        check(bad.onFloor == 0 && near(bad.floorMiddle, 20, .5f) && bad.clear == 0, "20 cm over the floor, with a wall between them");
        check(!wrongIn(bad).empty() && wrongIn(bad).size() >= 3, "it says what is wrong");
        stop = true;
        check(!measure(m, open, stop).done, "it stops when asked");

        const std::vector<Moment> all = momentsOf(m);
        bool kill = false, plant = false, crouch = false;
        for (const Moment& x : all) {
            check(!x.title.empty() && !x.question.empty() && x.round == 0 && x.seat >= 0 && x.seat < kSeats, "a moment is whole");
            kill |= x.ms == 7991 && x.seat == 0;
            plant |= x.title == "Breach 1 plants on A";
            crouch |= x.title == "Breach 1 crouches";
        }
        check(kill && plant && crouch, "the moments to look at");
        std::vector<int> said(all.size(), NotYet);
        said[0] = Yes, said[1] = No;
        const std::string report = reportOf(m, "test1.match", "2.0", all, said, good);
        check(saidIn(report, all) == said, "the answers come back from the file");
        std::vector<Moment> others = all;
        others[0].title = "Something else";
        check(saidIn(report, others)[0] == NotYet && saidIn("", all)[1] == NotYet, "the answers are of the same moments");
        check(report.find("Jett 1") == report.npos && report.find("Your own eyes") != report.npos, "the report names nobody");
    }
}

namespace {
    void watching() {
        Match m;
        std::string e;
        readMatch(m, madeUp().end(), e);
        Viewer v(m, "test1.match");
        World open;
        open.add(Box{{-5000, -5000, -50}, {5000, 5000, 0}});
        open.add(Box{{-1500, -2000, 0}, {-1000, 2000, 500}});
        open.prepare();
        const auto go = [&](auto change, float seconds = 1.f / 64) {
            Viewer::Input in;
            in.dt = seconds;
            change(in);
            v.update(in, open);
        };
        const auto wait = [&](float seconds) { for (float t = 0; t < seconds; t += 1.f / 64) go([](auto&) {}); };
        check(v.seat == 0 && v.ms == -4000 && v.jumped && !v.flies, "it starts in my eyes, a little before the round");
        wait(1);
        check(near(float(v.ms), -3000, 20), "the time runs");
        go([](auto& i) { i.pause = true; });
        const double stopped = v.ms;
        wait(1);
        check(v.ms == stopped && v.pace() == 0, "and stops");
        go([](auto& i) { i.pause = true; });
        v.jumped = false;
        go([](auto& i) { i.on = true; });
        check(near(float(v.ms), float(stopped) + 5000, 40) && v.jumped, "five seconds on");
        go([](auto& i) { i.back = true; });
        go([](auto& i) { i.back = true; });
        check(near(float(v.ms), -4000, 40), "back, not before the start");
        for (int k = 0; k < 9; k++) go([](auto& i) { i.slower = true; });
        check(near(v.pace(), .1f, .001f), "the slowest");
        for (int k = 0; k < 9; k++) go([](auto& i) { i.faster = true; });
        check(near(v.pace(), 4, .001f), "the fastest");
        for (int k = 0; k < 2; k++) go([](auto& i) { i.slower = true; });
        go([](auto& i) { i.seat = 5; });
        check(v.seat == 5, "the eyes of an enemy");
        go([](auto& i) { i.nextSeat = true; });
        check(v.seat == 6, "the next one");
        go([](auto& i) { i.nextSeat = true; });
        go([](auto& i) { i.nextSeat = true; });
        check(v.seat == 0, "who has no places is skipped");
        go([](auto& i) { i.seat = 5; });
        v.seek(7990);
        wait(1);
        check(v.seat == 5 && !v.play.at(5, v.ms).there, "stays a moment with who died");
        wait(1);
        check(v.seat == 6, "and goes on with one of its team");
        go([](auto& i) { i.free = true; });
        check(v.flies && near(v.eye.x, -900) && near(v.eye.z, 175, 1), "flies from the eyes it had");
        go([](auto& i) { i.forward = 1; i.yaw = 1.5707963f; }, 1);
        check(near(v.eye.y, 300 + 900, 2), "and flies ahead");
        go([](auto& i) { i.free = true; });
        check(!v.flies && v.seat == 6, "and comes back");
        go([](auto& i) { i.nextRound = true; });
        check(v.play.index() == 1, "the next round");
        go([](auto& i) { i.previousRound = true; });
        check(v.play.index() == 0, "and the one before");

        const auto all = momentsOf(m);
        const auto kill = std::find_if(all.begin(), all.end(), [](const Moment& x) { return x.ms == 7991; });
        v.show(*kill, open);
        check(near(float(v.ms), 5491) && v.seat == 0 && v.pace() == 1, "a moment starts before it");
        wait(4);
        check(v.ms == 7991 && v.stopped && v.paused && v.play.at(5, v.ms).there, "and stops when the one who dies is still there");
        go([](auto& i) { i.pause = true; });
        wait(1);
        check(v.ms > 8900 && !v.stopped, "from there it can go on");
        const auto crouch = std::find_if(all.begin(), all.end(), [](const Moment& x) { return x.title == "Breach 1 crouches"; });
        v.show(*crouch, open);
        const Vec3 target{-900, 300, 70}, d = target - v.eye;
        check(v.flies && !open.raycast(v.eye, target).found && std::sqrt(dot(d, d)) > 200, "looked at from outside, with no wall in the way");

        SpikeReplay s;
        v.play.open(0);
        s.set(v.play, 12000);
        check(!s.spike(), "no spike before it is planted");
        s.step(v.play, 14000);
        check(s.spike() && near(s.spike()->elapsed(), 1, .05f) && s.spike()->beeps() > 0, "planted for a second");
        s.set(v.play, 15500);
        check(s.spike() && s.spike()->holder() == 0 && near(s.spike()->progress(), .5f, .05f), "being defused");
        s.set(v.play, 17000);
        check(s.spike()->holder() == Spike::kNobody && s.spike()->state() == Spike::Planted, "and given up");
        check(sameName("KAY/O", "KAYO") && !sameName("Jett", "Sage"), "the names of the agents");
        check(clockText(67400) == "1:07" && clockText(-5) == "0:00", "the clock");
    }
}

namespace {
    // For looking at: ten players in the training room, which walk, aim at each other, shoot, die, and plant and defuse the spike.
    std::string demo() {
        Maker m;
        m.line("match 1\nid demo\nmap Range\nmode other\ndate 2027-01-02");
        const char* agents[]{"Jett", "Sova", "Sage", "Omen", "KAY/O", "Jett", "Breach", "Raze", "Viper", "Cypher"};
        for (int k = 0; k < 10; k++)
            m.line("player " + std::to_string(k + 1) + (k < 5 ? " 1 " : " 2 ") + agents[k] + (k ? " 0 " : " 1 ") + agents[k] + (k == 5 ? " 2" : " 1"));
        const auto place = [](int k, int t) {
            const float s = float(std::clamp(t, -3000, 20000)) / 1000;
            return k < 5 ? Vec3{-1700 + 60 * s, -1200.f + 600 * float(k), 0} : Vec3{2700 - 50 * s, -1200.f + 600 * float(k - 5) + 120 * std::sin(s + float(k)), 0};
        };
        for (int round = 1; round <= 2; round++) {
            m.line("round " + std::to_string(round) + " 1 30000");
            m.line(round == 1 ? "score 0 0" : "score 1 0");
            for (int k = 0; k < 10; k++) {
                m.line("track " + std::to_string(k + 1));
                for (int t = -6000; t <= (k == 6 ? 6000 : 30000); t += 16) {
                    // each one looks at the one in front; the third crouches for a while
                    const Vec3 a = place(k, t), b = place((k + 5) % 10, t);
                    const float down = k == 2 ? std::clamp(std::min(float(t - 3000), float(9275 - t)) / 275, 0.f, 1.f) : 0;
                    m.sample(t, a.x, a.y, 100.3f - 20 * down, std::atan2(b.y - a.y, b.x - a.x) * 57.29578f, 0, k == 2 && t >= 3000 && t < 9000 ? 1 : 0);
                }
                m.line("weapon -6000 " + std::to_string(k + 1) + (k % 5 == 1 ? " Operator" : k % 5 == 3 ? " Knife" : " Vandal"));
                m.line("life -6000 " + std::to_string(k + 1) + " 100 50");
            }
            for (int q = 0; q < 6; q++) m.line("shot " + std::to_string(5400 + 110 * q) + " 2 Vandal - -");
            m.line("hit 5510 2 7 Vandal body 39 0\nlife 5510 7 74 37\nhit 6000 2 7 Vandal head 156 0\nlife 6000 7 0 0\nkill 6000 2 7 Vandal 1 0");
            m.line("cast 1500 4 E Dark Cover\nobject 1 2500 17500 4 smoke - 300 -600 75 Dark Cover\npath 1 1500 -1600 600 160\npath 1 2400 200 -560 300");
            m.line("cast 2000 9 C Snake Bite\nobject 2 3000 9500 9 molly - 200 300 1 Snake Bite\npath 2 2000 2400 600 160\npath 2 2900 260 320 40");
            m.line("cast 2500 3 C Barrier Orb");
            for (int q = 0; q < 4; q++) m.line("object " + std::to_string(3 + q) + " 2500 29000 3 wall - 900 " + std::to_string(700 + 260 * q) + " 0 Barrier Orb");
            m.line("cast 3200 7 Q Flashpoint\nobject 7 3200 4300 7 flash - 1500 0 180 Flashpoint\npath 7 3200 1500 0 180\npath 7 4200 700 0 200");
            m.line("cast 1000 2 E Recon Bolt\nobject 8 2600 20000 2 recon - 1200 -900 230 Recon Bolt\npath 8 1000 -1600 -600 160\npath 8 2500 1150 -890 230");
            m.line("object 9 -3000 28000 10 trap - 1500 -1400 48 Turret\ncast 1200 1 C Cloudburst\nobject 10 2200 27000 1 smoke 335 -300 -1100 166 Cloudburst\ncast 2100 1 E Tailwind");
            if (round == 1) m.line("situation S1 5000 6000 2 sightline Killed Breach 1, Vandal");
            m.line("carry -6000 4\nplantstart 20500 4\nplant 24500 4 -450.0 600.0 0.5 - A\nwon 1 elimination");
        }
        return m.end();
    }
}

namespace {
    // The bodies, when where they are comes from a match and not from the bots themselves.
    void moving() {
        World floor;
        floor.add(Box{{-5000, -5000, -50}, {5000, 5000, 0}});
        floor.prepare();
        BotSkeleton e;
        e.names = {"Root"};
        e.parents = {-1};
        e.boxes = {{0, Body, {0, 0, 100}, {0, 0, 130}, 20}, {0, Head, {0, 0, 165}, {0, 0, 165}, 12}};
        const Bone o{{}, {}, {1, 1, 1}};
        for (auto& body : e.base) body = {o};
        e.add("Idle_LB", {0, 1, {0}, {{{o}}, {{o}}}});
        Bots bots;
        bots.init(e, {});
        bots.list.resize(1);
        Bot& b = bots.list[0];
        b.alive = b.exists = true;
        const MovementSettings mov;
        const auto run = [&](float speed, int steps, bool quiet) {
            for (int k = 0; k < steps; k++) {
                Player p = b.j;
                p.vel = {speed, 0, 0};
                p.pos = b.j.pos + p.vel * kStep;
                p.onGround = true;
                bots.follow(b, floor, p, mov, quiet);
            }
        };
        run(540, 128, false);
        check(bots.steps.size() >= 2 && bots.steps.size() <= 5, "the steps of somebody running are heard");
        check(near(b.j.pos.x, 540, 1) && near(b.j.pos.x - b.ant.pos.x, 540 * kStep, .01f) && b.motion.stride > 1, "and the legs move");
        bots.steps.clear();
        run(540, 128, true);
        run(200, 128, false);
        check(bots.steps.empty(), "not the ones of who walks");
        bots.flinch(b, Head, {1, 0, 0});
        check(b.motion.hit == 0 && std::string(b.motion.hitClip).starts_with("HitReact_Head"), "a hit");
        bots.drop(b, Body, {1, 0, 0});
        check(!b.alive && std::string(b.motion.deathClip).starts_with("Death_Body_Back"), "falls away from the bullet");
        const Vec3 at = b.j.pos;
        run(540, 400, false);
        check(near(b.j.pos.x, at.x, .01f) && b.motion.death > 3 && b.exists, "and stays there");
        bots.drop(b, Leg, {0, 1, 0}, 20);
        check(near(b.motion.death, 20), "one that died before");
    }
}

// Written and read again, it is the same match.
static void writing() {
    Match a, b;
    std::string error;
    check(readMatch(a, demo(), error), "the match to write");
    check(readMatch(b, matchText(a), error), "what was written can be read");
    if (!error.empty()) std::printf("  %s\n", error.c_str());
    check(matchText(b) == matchText(a) && a.samples == b.samples, "and says the same");
    float worst = 0;
    for (size_t k = 0; k < a.rounds[0].tracks[0].size(); k++) {
        const Sample &p = a.rounds[0].tracks[0][k], &q = b.rounds[0].tracks[0][k];
        worst = std::max({worst, std::fabs(p.feet.x - q.feet.x), std::fabs(p.feet.z - q.feet.z), std::fabs(p.yaw - q.yaw)});
    }
    check(worst < .11f, "to the millimetre");

    Film f;
    f.start("Ascent", "Jett");
    Film::Body me, one, two;
    me.thing = 13;
    one.thing = two.thing = 12;
    one.agent = "Sova";
    one.feet = {500, 0, 0};
    two.feet = {900, 0, 0};
    for (int k = 0; k < 128 * 4; k++) {
        me.feet.x = float(k) * .5f;
        me.yaw = float(k) * .001f;
        me.height = k > 300 ? 156.f : 196.f;
        if (k == 200) f.shot(Film::kMe, 13, me.yaw, 0), f.hit(Film::kMe, 0, 13, 1, 160, false), f.died(0, Film::kMe, 13, true, false), one.alive = false;
        if (k == 260) one.alive = true, one.feet = {700, 0, 0};  // another one, in the same place of the list
        if (k == 400) f.shot(0, 12, 3, 0), f.hit(0, Film::kMe, 12, 1, 156, false), f.died(Film::kMe, 0, 12, true, false), me.alive = false;
        f.step(me, {one, two}, 1.f / 128);
    }
    const auto m = f.finish(false, "died");
    check(m && m->rounds.size() == 1 && m->me() == 0, "a film of a round");
    if (!m) return;
    const Round& r = m->rounds[0];
    check(r.deaths.size() == 2 && r.deaths[0].killer == 0 && r.deaths[1].victim == 0 && r.deaths[1].killer > 0 && r.deaths[0].victim != r.deaths[1].killer, "with who killed whom, and who came back as somebody else");
    check(r.blows.size() == 2 && r.shots.size() == 2, "and every shot");
    check(Film::seatOf(f.whos, 0, 1000) == r.deaths[0].victim && Film::seatOf(f.whos, 0, 2800) == r.deaths[1].killer && Film::seatOf(f.whos, 1, 1000) > 0, "one finds who was who");
    Playback play(*m);
    play.open(0);
    const Seen s = play.at(0, 1500);
    check(s.there && near(s.feet.x, 96, 2) && s.thing == 13, "played again, everybody is where they were");
    check(!play.at(0, 3500).there && play.alive(Film::seatOf(f.whos, 1, 1000), 3500), "and the dead are dead");
    check(readMatch(b, matchText(*m), error), "and it can be kept in a file");
    if (!error.empty()) std::printf("  %s\n", error.c_str());
}

namespace {
    // What the abilities leave, the bullets that are left, and real players at an angle.
    void using_() {
        Match m;
        std::string e;
        check(readMatch(m, demo(), e), e.c_str());
        const Round& r = m.rounds[0];
        check(r.casts.size() == 7 && r.objects.size() == 10 && r.situations.size() == 1 && r.situations[0].id == "S1" && r.situations[0].who == 1 && !r.situations[0].mine, "the abilities and the fights");
        check(r.casts[0].key == 'E' && r.casts[0].name == "Recon Bolt", "in order");
        const auto named = [&](const char* n) { return *std::find_if(r.objects.begin(), r.objects.end(), [&](const Object& o) { return o.name == n; }); };
        const Object smoke = named("Dark Cover");
        check(near(smoke.place(1950).x, -700, 1) && near(smoke.place(3000).x, 300, 1) && near(smoke.place(2450).x, 250, 5), "a smoke flies to its place");
        const auto props = [&](double ms, Prop::Shape shape) {
            int n = 0;
            for (const Prop& p : propsAt(r.objects, ms)) n += p.shape == shape;
            return n;
        };
        check(props(0, Prop::Cloud) == 0 && props(5000, Prop::Cloud) == 2 && props(18000, Prop::Cloud) == 1, "two smokes, and then one");
        const auto veils = veilsAt(r.objects, 5000);
        check(veils.size() == 2 && near(veils[0].radius + veils[1].radius, 410 + 335), "as big as they are");
        World w;
        w.add(Box{{-5000, -5000, -50}, {5000, 5000, 0}});
        w.prepare();
        check(w.sees({-1000, -600, 150}, {1500, -600, 150}), "nothing in between");
        w.veils = veils;
        check(!w.sees({-1000, -600, 150}, {1500, -600, 150}), "and then a smoke hides it");
        size_t which = 0;
        while (r.objects[which].name != "Barrier Orb") which++;
        const auto wall = wallOf(r.objects, which);
        check(wall.size() == 1 && near(std::fabs(std::sin(wall[0].yaw)), 1, .01f) && wall[0].wide == 260, "the pieces of a wall are in line");
        check(props(4000, Prop::Ball) >= 2 && props(6000, Prop::Box) >= 5, "a flash, the arrow, the wall and what burns");
        check(!propsAt(r.objects, 4400).empty() && abilityNamed("Cloudburst")->radius == 335 && !abilityNamed("Nothing"), "and it goes off");
        Match again;
        check(readMatch(again, matchText(m), e) && matchText(again) == matchText(m) && again.rounds[0].objects[3].path.size() == r.objects[3].path.size(), "all of it can be written again");
        const std::string text = demo();
        check(!errorOf(with(text, "cast 1500 4 E", "cast 1500 4 K")).empty(), "a key there is not");
        check(!errorOf(with(text, "path 1 1500", "path 77 1500")).empty(), "a path of nothing");
        check(!errorOf(with(text, "object 2 3000", "object 1 3000")).empty(), "twice the same number");

        // my marks
        Marks k;
        k.match = "demo";
        Situation mine;
        mine.id = k.nextId(), mine.from = 100, mine.until = 2000, mine.who = 0, mine.mine = true, mine.title = "Lost this one on A Main";
        k.all.push_back({2, mine});
        check(mine.id == "M1" && k.nextId() == "M2", "marks have their own numbers");
        Marks back;
        check(readMarks(back, marksText(k), e) && marksText(back) == marksText(k) && back.all[0].what.title == mine.title, "and their file");
        addMarks(m, back);
        addMarks(m, back);
        check(m.rounds[1].situations.size() == 1 && m.rounds[1].situations[0].mine, "they go with the match, once");
        check(matchText(m).find("M1") == std::string::npos, "and never in its file");
        check(!readMarks(back, "marks 2\n", e) && !readMarks(back, "marks 1\nmark 1 M1 5\n", e), "a wrong one is refused");

        // the bullets left: 25 in the gun, 20 shots, time for a reload, and 8 more
        Maker g = madeUp();
        g.text = with(g.text, "shot 8000 1 Vandal 0.00 0.00", "shot 8000 1 Vandal 0.00 0.00\nweapon 12000 1 Vandal");
        for (int q = 0; q < 20; q++) g.text = with(g.text, "won 2 time", "shot " + std::to_string(12500 + 100 * q) + " 1 Vandal - -\nwon 2 time");
        for (int q = 0; q < 8; q++) g.text = with(g.text, "won 2 time", "shot " + std::to_string(18500 + 100 * q) + " 1 Vandal - -\nwon 2 time");
        Match gun;
        check(readMatch(gun, g.end(), e), e.c_str());
        Playback play(gun);
        play.open(0);
        Belongings b;
        b.work(play, 0, [](int thing) { return thing == 13 ? Magazine{25, 2.5f} : Magazine{}; });
        check(b.isOf(0, 0) && b.ammo(5500).bullets == 25 && b.ammo(5500).size == 25, "full at the start");
        check(b.ammo(8100).bullets == 23 && b.ammo(8100).reloading < 0, "two shots less");
        check(b.ammo(14450).bullets == 3 && b.ammo(15500).reloading > 0 && b.ammo(18400).bullets == 25 && b.ammo(19300).bullets == 17, "a reload where there was time for one");
        check(b.guns(5500).rifle == 13 && b.guns(5500).inHand == 0 && b.guns(2000).inHand == 2 && b.guns(5500).pistol == 0, "the guns it has");
        Match used;
        check(readMatch(used, demo(), e), e.c_str());
        Playback p(used);
        p.open(0);
        const Charges c(used);
        check(c.at(p, 0, 0)[0].left == 1 && c.at(p, 0, 1300)[0].left == 0 && c.at(p, 0, 1300)[0].inUse && c.at(p, 0, 0)[3].left == 0, "what was used is gone");

        // who came past an angle: player 1 walks along y = -1200, and a wall hides the place until he is at x = -900
        World corner;
        corner.add(Box{{-5000, -5000, -50}, {5000, 5000, 0}});
        corner.add(Box{{-800, -1100, 0}, {-700, 2000, 400}});
        corner.prepare();
        const Vec3 enemy{1800, -300, 0};
        const auto view = [&](const Vec3& a, const Vec3& z) { return !corner.raycast(a, z).found; };
        Match walk;
        check(readMatch(walk, demo(), e), e.c_str());
        // the angle opens where the line from him to the place leaves the end of the wall
        const auto all = passesOf(walk, {-1000, -1200, 0}, enemy, view);
        check(!all.empty() && all[0].seat == 0 && all[0].me && all[0].off < 25, "somebody comes past the angle");
        if (!all.empty()) {
            Playback q(walk);
            q.open(all[0].round);
            const Seen at = q.at(0, all[0].ms), before = q.at(0, all[0].ms - 120);
            check(view(at.feet + Vec3{0, 0, at.eye()}, enemy + Vec3{0, 0, 155}) && !view(before.feet + Vec3{0, 0, before.eye()}, enemy + Vec3{0, 0, 155}), "at the moment it opens");
        }
        check(passesOf(walk, {4000, 4000, 0}, enemy, view).empty(), "and nobody where nobody was");
    }
}

int main(int count, char** words) {
    if (count == 3 && std::string(words[1]) == "--write") {
        std::ofstream f(words[2], std::ios::binary);
        f << demo();
        return f.flush() ? 0 : 1;
    }
    watching();
    moving();
    check(errorOf(demo()).empty(), "the match to look at");
    reading();
    refusing();
    seeing();
    checking();
    writing();
    using_();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures;
}
