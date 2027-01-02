// What my matches say, the levels of preaiming, the plan of the day, the progress files and the backup.
#include "trainer/backup.h"
#include "trainer/content.h"
#include "game/drills/attack_drill.h"
#include "game/drills/drill_code.h"
#include "trainer/day.h"
#include "trainer/drill_extra.h"
#include "trainer/results.h"
#include "trainer/today.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

using namespace trainer;
namespace fs = std::filesystem;

namespace {
    int failures = 0;
    void check(bool ok, const std::string& what) {
        if (ok) return;
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }

    // Two teams of five on a flat place. I am the first one; in every round the sixth one kills me from the same place.
    Match madeUp(int rounds, bool lowAim) {
        Match m;
        m.id = "abc123", m.map = "Ascent", m.date = "2027-01-01T20:00:00", m.mode = "competitive";
        for (size_t k = 0; k < kSeats; k++) {
            m.fighters[k].team = k < 5 ? 1 : 2;
            m.fighters[k].me = k == 0;
            m.fighters[k].agent = "Jett";
        }
        for (int n = 1; n <= rounds; n++) {
            Round r;
            r.number = n, r.attackers = 2, r.winner = n % 3 ? 2 : 1, r.length = 60000, r.how = "elimination";
            for (size_t k = 0; k < kSeats; k++)
                for (int ms = 0; ms <= 60000; ms += 250) {
                    if (k == 0 && ms > 20000) break;
                    Sample s;
                    s.ms = ms;
                    const bool him = k == 5;
                    s.feet = k == 0 ? Vec3{} : him ? Vec3{2000, 0, 0} : Vec3{float(k) * 300, 9000, 0};
                    s.yaw = k == 0 ? 0.f : 180.f;
                    s.pitch = k == 0 && lowAim ? -4.f : 0.f;
                    r.tracks[k].push_back(s);
                }
            Death d;
            d.ms = 20000, d.killer = 5, d.victim = 0, d.thing = 13;
            r.deaths.push_back(d);
            m.rounds.push_back(std::move(r));
        }
        return m;
    }

    void weak() {
        MyMatches all;
        all.add(madeUp(9, true));
        check(all.matches == 1 && all.deaths.size() == 9 && all.fights.size() == 9, "one death in every round: " + std::to_string(all.deaths.size()));
        check(all.rounds["Ascent"][0].played == 9 && all.rounds["Ascent"][0].lost == 6 && all.rounds["Ascent"][0].died == 9 && all.rounds["Ascent"][1].played == 0, "the rounds of each side");
        const auto w = weakPlaces(all);
        check(w.size() == 1 && w[0].deaths.size() == 9 && w[0].lost == 6 && !w[0].attack, "one weak place");
        if (w.empty()) return;
        check(w[0].low == 9 && w[0].high == 0 && w[0].behind == 0, "and the crosshair was too low in all of them: " + std::to_string(w[0].low));
        const Route r = routeOf(w[0]);
        check(r.angles.size() == 1 && flatDistance(r.angles[0].enemy, {2000, 0, 0}) < 1 && std::fabs(r.angles[0].enemy.z) < 5, "its route goes to who killed me, on the floor");
        const Hold h = holdOf(w[0]);
        check(h.watch.size() == 1 && std::fabs(h.yaw) < 1, "its place to hold looks at where he came from");
        const auto habits = habitsOf(all);
        check(!habits.empty() && habits[0].id == "too_low" && habits[0].times == 9, "the worst habit comes first");
        Match stranger = madeUp(2, false);
        stranger.fighters[0].me = false;
        all.add(stranger);
        check(all.matches == 1, "a match without me says nothing of me");
    }

    std::string line(const std::string& more) { return "{\"v\":1,\"time\":\"2027-01-02T20:00:00+02:00\",\"retry\":false,\"game_speed\":100,\"help\":\"play\",\"mode\":\"route\",\"map\":\"Ascent\"," + more + "}"; }

    void levels() {
        check(angleScore(true, "before", 0, 0) > 95 && angleScore(false, "", 0, 0) < 5 && angleScore(true, "before", -3, 0) < angleScore(true, "before", -.5f, 0), "an angle is as good as the crosshair was near the head");
        for (int k = 0; k < PreaimLevel::kTop; k++) check(PreaimLevel::needs(k + 1) > PreaimLevel::needs(k), "each level asks for more");
        check(PreaimLevel::needs(9) <= 90, "and the last one can be reached");
        Entry e;
        e.title = "C Main";
        e.files[0] = {"Ascent-common-places-from-c-main.drill"};
        e.files[1] = {"Ascent-pre-aim-from-c-main.drill"};
        e.files[2] = {"Ascent-rare-corners-from-c-main.drill"};
        check(e.id() == "c-main" && stageAt(e, 0) == 0 && stageAt(e, 5) == 1 && stageAt(e, 10) == 2, "the harder places come with the levels");
        History h;
        const auto round = [&](const std::string& source, int n, float height) {
            for (int k = 0; k < 5; k++) h.add(line("\"kind\":\"angle\",\"run\":\"r\",\"source\":\"" + source + "\",\"round\":" + std::to_string(n) + ",\"aimed\":\"before\",\"height_deg\":" + std::to_string(height) + ",\"side_deg\":0"));
            h.add(line("\"kind\":\"round\",\"run\":\"r\",\"source\":\"" + source + "\",\"round\":" + std::to_string(n) + ",\"result\":\"won\""));
        };
        const std::string one = "Ascent-common-places-from-c-main.drill";
        check(preaimLevel(e, preaimRounds(h)).level == 0, "everybody starts at 0");
        round(one, 1, 0);
        check(preaimLevel(e, preaimRounds(h)).level == 0 && preaimLevel(e, preaimRounds(h)).inARow == 1, "one good round is not enough");
        round(one, 2, 0);
        check(preaimLevel(e, preaimRounds(h)).level == 1, "two in a row go up");
        round(one, 3, 0), round(one, 4, -9), round(one, 5, 0);
        check(preaimLevel(e, preaimRounds(h)).level == 1, "a bad one in the middle starts the count again");
        for (int n = 6; n < 30; n++) round(one, n, 0);
        check(preaimLevel(e, preaimRounds(h)).level == 4, "the usual places go up to level 4: " + std::to_string(preaimLevel(e, preaimRounds(h)).level));
        for (int n = 30; n < 40; n++) round("Ascent-pre-aim-from-c-main.drill", n, 0);
        check(preaimLevel(e, preaimRounds(h)).level == 7, "more of them up to level 7");
        for (int n = 40; n < 50; n++) round("Ascent-rare-corners-from-c-main.drill", n, 0);
        check(preaimLevel(e, preaimRounds(h)).level == 10, "and the corners nobody expects to the top");
        check(mapLevel({PreaimLevel{.level = 10}, PreaimLevel{}}) == 5, "the level of a map is the middle of its ways in");
    }

    Choice choice(DayPart part, const std::string& what, float need, bool due = false, bool fresh = true) {
        Choice c;
        c.item.kind = part == DayPart::Aim ? "aim" : "training", c.item.what = what, c.item.title = what, c.item.part = part;
        c.need = need, c.due = due, c.fresh = fresh;
        return c;
    }

    void plans() {
        std::vector<Choice> all;
        for (size_t p = 0; p < kDayCount; p++)
            for (int k = 0; k < 4; k++) all.push_back(choice(DayPart(p), std::string(kDayIds[p]) + "-" + std::to_string(k), .1f * float(k + 1)));
        for (unsigned seed = 1; seed <= 60; seed++) {
            std::mt19937 rng(seed);
            DayWish w;
            w.parts.fill(true);
            w.minutes = 120, w.each = 10;
            w.habit = DayPart::Stopping, w.habitWhy = "Because of it.";
            const DayPlan p = planDay(all, w, rng);
            int habit = 0, breaks = 0, minutes = 0;
            bool twice = false;
            std::optional<DayPart> last;
            std::set<std::string> what;
            for (const PlanItem& i : p.items) {
                if (i.kind == "break") {
                    breaks++;
                    continue;
                }
                minutes += i.amount;
                habit += i.part == DayPart::Stopping;
                twice |= last && *last == i.part;
                last = i.part;
                check(what.insert(i.what).second, "nothing comes twice while there is something else");
            }
            check(minutes == 120 && breaks == 1, "two hours and one break: " + std::to_string(minutes) + ", " + std::to_string(breaks));
            check(habit == 4, "the main habit gets a third: " + std::to_string(habit));
            check(!twice, "and no kind comes twice in a row");
        }
        std::mt19937 rng(3);
        DayWish w;
        w.parts.fill(true);
        w.minutes = 30, w.each = 10, w.ranked = true;
        all.push_back(choice(DayPart::Preaim, "due", .1f, true, false));
        const DayPlan p = planDay(all, w, rng);
        check(p.items.size() == 3 && p.items.back().title == "Warm-up", "the last one before ranked is easy");
        check(p.items[0].what == "due", "what comes back today goes first");
        // after two hours, only what I know
        w = {};
        w.parts.fill(true);
        w.minutes = 180, w.each = 10;
        std::vector<Choice> known = all;
        for (size_t k = 0; k < known.size(); k++) known[k].fresh = k % 2;
        const DayPlan longOne = planDay(known, w, rng);
        int at = 0;
        for (const PlanItem& i : longOne.items) {
            if (i.kind == "break") continue;
            if (at++ >= 12)
                for (const Choice& c : known)
                    if (c.item.what == i.what) check(!c.fresh || std::any_of(longOne.items.begin(), longOne.items.begin() + 13, [&](const PlanItem& q) { return q.what == i.what; }), "nothing new after two hours: " + i.what);
        }
        w.parts.fill(false);
        check(planDay(all, w, rng).items.empty(), "without anything ticked there is no plan");

        // written and read
        DayPlan again;
        std::string e;
        check(readPlan(again, planText(longOne), e) && again.items.size() == longOne.items.size(), "a plan is the same once read: " + e);
        for (size_t k = 0; k < again.items.size() && k < longOne.items.size(); k++) check(again.items[k].what == longOne.items[k].what && again.items[k].amount == longOne.items[k].amount && again.items[k].part == longOne.items[k].part, "each part of it too");
        const char* one = "session 1\ntitle Tuesday\nsource sightline\ngoal Head height\nitem route 2 auto a-main.route\nbecause Too low\nitem aim 5m - head-line\nitem deathmatch 9 free Ascent\nitem training 4 auto Ascent#retake\nitem break 5m - -\nend 5\n";
        check(readPlan(again, one, e), "one of Sightline: " + e);
        check(again.items.size() == 5 && !again.items[0].minutes && again.items[0].amount == 2 && again.items[1].minutes && again.items[2].minutes, "its amounts");
        check(again.items[3].order().words == std::vector<std::string>{"Ascent", "retake"} && again.items[2].order().words == std::vector<std::string>{"Ascent", "free"} && again.items[1].order().words[0] == "head-line", "and what each one opens");
        check(!readPlan(again, "session 1\ntitle a\nitem aim 5m - x\nend 2\n", e) && !readPlan(again, "session 1\ntitle a\nitem aim 5m - x\n", e) && !readPlan(again, "session 9\nend 0\n", e), "a broken one is refused");

        DayPlan two;
        two.items.resize(2);
        two.items[0].amount = 1, two.items[0].minutes = true;
        two.items[1].amount = 3, two.items[1].minutes = false;
        DayRun run(two);
        run.played(59);
        check(!run.enough(), "a minute is not over yet");
        run.played(2);
        check(run.enough() && run.at() == 0, "and then it waits for the round to end");
        run.next();
        run.roundEnded(), run.roundEnded();
        check(!run.enough() && run.left() == 1, "rounds are counted");
        run.roundEnded();
        check(run.enough(), "up to how many it said");
        run.next();
        check(run.over(), "and that is all");
    }

    void progress() {
        RealProgress p;
        std::string e;
        const char* text = "progress 1\ndate 2027-01-02\nhabit shot_moving Stop before the first bullet\nme 2026-W52 competitive 9 184\nshare moving 61 166\nmiddle height_deg -1.9 166\nplayers Immortal Jett 14 402\nshare moving 38 377\nend 2\n";
        check(readProgress(p, text, e), e);
        check(p.habit == "shot_moving" && p.habitText == "Stop before the first bullet" && p.me.size() == 1 && std::fabs(p.me[0].shares["moving"].value - 61.f / 166) < .001f && p.players[0].agent == "Jett", "the real numbers");
        check(!readProgress(p, "progress 1\nend 3\n", e) && !readProgress(p, "progress 1\nshare moving 1 2\nend 0\n", e), "a broken one is refused");
        check(partOfHabit("shot_moving") == DayPart::Stopping && !partOfHabit("-"), "which training is for a habit");
        History h;
        for (int k = 0; k < 10; k++) h.add("{\"v\":1,\"kind\":\"fight\",\"time\":\"2027-01-02T20:00:00+02:00\",\"retry\":false,\"game_speed\":100,\"help\":\"play\",\"first_bullet_ms\":400,\"moving\":" + std::string(k < 4 ? "true" : "false") + ",\"height_deg\":" + std::to_string(-k) + "}");
        const auto weeks = weeksHere(h);
        check(weeks.size() == 1 && weeks.begin()->first == "2026-W53", "the week of it");
        if (!weeks.empty()) check(std::fabs(weeks.begin()->second.shares.at("moving").value - .4f) < .001f && weeks.begin()->second.middles.at("height_deg").of == 10, "and its numbers, with the same names");
    }

    // What is new in the drills.
    void drills() {
        DrillPlan p;
        p.map = "Ascent", p.title = "Old one", p.site = "A";
        for (int k = 0; k < 3; k++) {
            DrillSpot s;
            s.pos = {float(k) * 1000, 0, 100};
            p.spots.push_back(s);
        }
        check(writeDrillCode(p).starts_with("VALDRILL1-"), "a code without anything new is the one of always");
        const fs::path file = fs::temp_directory_path() / "trainer-drill-test.drill";
        savePlan(p, file);
        std::string text;
        readWholeFile(file, text);
        for (const char* w : {"weak", "rank", "ladder", "also", "utility"}) check(text.find(w) == text.npos, std::string("an old drill is written as always: ") + w);
        p.weak = p.ladder = true, p.rank = 4;
        p.also = {{{10, 20, 30}, 1.5f}, {{-10, 20, 30}, -1.5f}};
        p.uses = {{DrillUse::Flash, {100.5f, 200, 300}, 6, 3, 1.5f, 2}, {DrillUse::Smoke, {1, 2, 3}, 2, 0, 15, -1}};
        p.notes = {"goal Clear it", "todo One side first", "avoid Both at once"};
        p.spots[1].often = 7;
        savePlan(p, file);
        DrillPlan q, r;
        std::string e;
        check(loadPlan(q, file) && readDrillCode("look: " + writeDrillCode(p) + " nice", r, e), "both can be read: " + e);
        check(writeDrillCode(p).starts_with("VALDRILL101-"), "its code says that it is new");
        for (const DrillPlan* x : {&q, &r}) {
            check(x->weak && x->ladder && x->rank == 4 && x->also.size() == 2 && std::fabs(x->also[1].yaw + 1.5f) < .01f && std::fabs(x->also[0].pos.y - 20) < .1f, "places to start from, and the rank");
            check(x->uses.size() == 2 && x->uses[0].kind == DrillUse::Flash && std::fabs(x->uses[0].pos.x - 100.5f) < .1f && std::fabs(x->uses[0].lasts - 1.5f) < .02f && x->uses[0].spot == 2 && x->uses[1].spot == -1, "what they use");
            check(x->notes == p.notes && x->spots[1].often == 7 && x->spots[0].often == 1, "its words, and how often each place has somebody");
        }
        const Advice a = adviceOf(q, Advice{"other", "other", {"other"}});
        check(a.goal == "Clear it" && a.todo == std::vector<std::string>{"One side first"} && a.avoid == "Both at once", "the card says what the file says");
        // one of Sightline, with what it cannot have
        {
            std::ofstream(file) << "drill 1\ntitle You\nmap Ascent\nsite A\nrank 99\nalso 1 2\nutility bomb 1 2 3 4 5 6 -\nutility flash 1 2 3 6 3 1.5 50\nutility smoke 1 2 3 6 3 1.5 -\nstart 0 0 0 0\nspot 1 2 3 0 13 0 0\n";
        }
        check(loadPlan(q, file) && q.rank == 8 && q.also.empty() && q.uses.size() == 2 && q.uses[0].spot == -1, "what is wrong in it is left out");
        fs::remove(file);

        History h;
        const auto fight = [&](float x, bool lost) { h.add("{\"v\":1,\"kind\":\"fight\",\"time\":\"2027-01-02T20:00:00+02:00\",\"mode\":\"drill\",\"source\":\"a.drill\",\"retry\":false,\"game_speed\":100,\"enemy_x\":" + std::to_string(x) + ",\"enemy_y\":5,\"enemy_z\":100,\"result\":\"" + (lost ? "lost" : "won") + "\"}"); };
        for (int k = 0; k < 6; k++) fight(0, true), fight(1000, k % 2);
        DrillPlan w = p;
        w.spots[1].often = 1;
        favourWeak(w, h, "a.drill");
        check(w.spots[0].often == 40 && w.spots[1].often == 25 && w.spots[2].often == 10, "the worst one four times as often, and none is gone: " + std::to_string(w.spots[0].often) + " " + std::to_string(w.spots[1].often) + " " + std::to_string(w.spots[2].often));

        History l;
        const auto round = [&](const char* rank, bool won) { l.add(std::string("{\"v\":1,\"kind\":\"round\",\"time\":\"2027-01-02T20:00:00+02:00\",\"mode\":\"drill\",\"source\":\"a.drill\",\"retry\":false,\"game_speed\":100,\"rank\":\"") + rank + "\",\"result\":\"" + (won ? "won" : "lost") + "\"}"); };
        check(ladderOf(l, "a.drill", 3).rank == 3, "where it begins");
        for (int k = 0; k < 10; k++) round("Gold", k >= 2);
        check(ladderOf(l, "a.drill", 3).rank == 4 && ladderOf(l, "a.drill", 3).won == 0, "8 of 10 go up, and it counts again");
        for (int k = 0; k < 9; k++) round("Platinum", false);
        check(ladderOf(l, "a.drill", 3).rank == 4, "nine are not ten");
        round("Platinum", false);
        check(ladderOf(l, "a.drill", 3).rank == 3, "and 8 lost go down");

        // the same round again
        World world;
        world.add({{-4000, -4000, -50}, {4000, 4000, 0}});
        world.prepare();
        DrillPlan many;
        many.map = "Ascent";
        for (int k = 0; k < 12; k++) {
            DrillSpot s;
            s.pos = {500 + float(k % 4) * 600, float(k / 4) * 700 - 700, 0};
            many.spots.push_back(s);
        }
        many.few = 30, many.many = 70;
        AttackDrill d(many, world);
        d.reset(5);
        for (int k = 0; k < 8; k++) {
            const auto was = d.drawn();
            check(d.replay() && d.drawn() == was, "the same bots in the same places");
            d.playerBack();
        }
    }

    void readyForIt() {
        History h;
        const auto add = [&](int k, float ms, int moving, const char* verdict) {
            char b[400];
            std::snprintf(b, sizeof b, "{\"v\":1,\"kind\":\"ready\",\"time\":\"2027-01-%02dT20:00:00+02:00\",\"verdict\":\"%s\",\"first_bullet_ms\":%.0f,\"height_deg\":-0.5,\"side_deg\":2.0,\"first_bullets\":20,\"first_bullets_moving\":%d}", k, verdict, double(ms), moving);
            check(h.add(b), "a line of it");
        };
        const int day = dayOf(wallSeconds("2027-01-20T20:00:00+02:00"));
        check(readyOf(h, {400, 0, 2, 20, 2}, day).verdict == Ready::Unknown, "nothing is normal yet");
        for (int k = 1; k <= 6; k++) add(k, 400 + float(k % 3) * 5, 2, "play");
        check(readyOf(h, {405, -.4f, 2, 20, 2}, day).verdict == Ready::Play && readyOf(h, {405, -.4f, 2, 20, 2}, day).before == 6, "as always: play");
        check(readyOf(h, {480, -.4f, 2, 20, 2}, day).verdict == Ready::WarmUp, "slower than usual: warm up");
        check(readyOf(h, {480, -.4f, 2, 20, 9}, day).verdict == Ready::WarmUp, "two things: warm up, the first time of the day");
        add(20, 480, 9, "warm_up");
        check(readyOf(h, {480, -.4f, 2, 20, 9}, day).verdict == Ready::Later, "and the second time, later");
        check(readyOf(h, {500, -2.5f, 5, 20, 12}, day).why.size() == 3, "all that is worse");
        check(readyLine("t", {}, {405, 0, 2, 20, 2}, readyOf(h, {405, 0, 2, 20, 2}, day)).find("\"verdict\":\"play\"") != std::string::npos, "its line");
        // after 45 minutes I start losing, every day
        History tired;
        check(!goodMinutes(tired), "not known without fights");
        for (int d = 1; d <= 6; d++)
            for (int k = 0; k < 90; k++) {
                char b[300];
                std::snprintf(b, sizeof b, "{\"v\":1,\"kind\":\"fight\",\"time\":\"2027-01-%02dT%02d:%02d:00+02:00\",\"retry\":false,\"game_speed\":100,\"help\":\"play\",\"result\":\"%s\",\"moving\":false}", d, 18 + k / 60, k % 60, k < 46 || k % 4 == 0 ? "won" : "lost");
                tired.add(b);
            }
        check(goodMinutes(tired) == 45, "my shots get worse after 45 minutes: " + std::to_string(goodMinutes(tired).value_or(-1)));
    }

    void backups() {
        check(goesInBackup("results/2027-01.jsonl") && goesInBackup("play/settings.ini") && goesInBackup("matches/a.marks") && goesInBackup("beatmaps/a/b.txt"), "what is mine goes in it");
        for (const char* bad : {"matches/a.match", ".env", "local/mappings.usmap", "data/Ascent.map", "play/ValEngine.exe", "results/../../x.jsonl", "/results/a.jsonl", "results\\a.jsonl", "C:/results/a.jsonl", "results/a.exe"}) check(!goesInBackup(bad), std::string("and not ") + bad);
        std::error_code e;
        const fs::path root = fs::temp_directory_path() / "trainer-backup-test";
        fs::remove_all(root, e);
        const auto write = [](const fs::path& f, const std::string& text) {
            fs::create_directories(f.parent_path());
            std::ofstream(f, std::ios::binary) << text;
        };
        const auto read = [](const fs::path& f) {
            std::string t;
            readWholeFile(f, t);
            return t;
        };
        write(root / "a/results/2027-01.jsonl", "one\ntwo\n"), write(root / "a/routes/x.route", "route 1\n"), write(root / "a/matches/m.match", "secret"), write(root / "a/.env", "key"), write(root / "a/play/settings.ini", "help=1\n");
        Backup b = saveBackup(root / "a", root / "all.zip");
        check(b.error.empty() && b.files == 3, "three files: " + std::to_string(b.files) + b.error);
        const std::string zip = read(root / "all.zip");
        check(zip.find("secret") == zip.npos && zip.find("key") == zip.npos, "no match and no key in it");
        write(root / "b/routes/x.route", "route 1\nmine\n");
        b = bringBack(root / "b", root / "all.zip", "now");
        check(b.error.empty() && b.files == 3 && b.replaced == 1, "they come back: " + b.error);
        check(read(root / "b/results/2027-01.jsonl") == "one\ntwo\n" && read(root / "b/routes/x.route") == "route 1\n" && read(root / "b/backups/before now/routes/x.route") == "route 1\nmine\n", "and what was there is kept");
        b = bringBack(root / "b", root / "all.zip", "again");
        check(b.error.empty() && b.files == 0, "nothing to do the second time");
        std::string broken = zip;
        broken[broken.find("two")] = 'T';
        write(root / "bad.zip", broken);
        check(!bringBack(root / "b", root / "bad.zip", "x").error.empty(), "a damaged one is refused");
        std::vector<ZipItem> items;
        std::string error;
        check(!readZip(items, zip.substr(0, zip.size() - 30), error) && !readZip(items, "PK", error), "and half of one");
        fs::remove_all(root, e);
    }

    void pool() {
        std::string own;
        check(readWholeFile(CONTENT_FILE, own), "the texts of the program");
        loadContent(own, "nowhere");
        check(content().pool.size() == 7, "seven ranked maps");
        check(content().guides.size() == 13 && std::all_of(content().guides.begin(), content().guides.end(), [](const MapGuide& g) { return g.attack.size() >= 3 && g.defense.size() >= 2; }), "Jett on each of the 13 maps");
        Content c = content();
        std::string e;
        check(readContent(c, "content 1\npool Ascent Triad\nguide Ascent\nattack Go fast\ndefense Hold\n", e) && c.pool == std::vector<std::string>{"Ascent", "Triad"}, "and one line changes them: " + e);
        check(std::any_of(c.guides.begin(), c.guides.end(), [](const MapGuide& g) { return g.map == "Ascent" && g.attack.size() == 1 && g.defense.size() == 1; }), "a guide takes the place of the one there was");
    }
}

int main() {
    weak();
    levels();
    plans();
    progress();
    drills();
    readyForIt();
    backups();
    pool();
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures != 0;
}
