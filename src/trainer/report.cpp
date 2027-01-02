// The fight report on the screen: what the recorder sees in each step, the lines of the results, the stop trainer, the graph of the error and the page of the
// menu that tells what happened.
#include "app/app.h"
#include "game/drills/attack_drill.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace trainer;

namespace {
    constexpr float kGraphSeconds = 5;
    constexpr float kDashes = 850, kFlies = 760;  // cm per second: nothing else in the game goes that fast

    float middle(std::vector<float> v) {
        if (v.empty()) return 0;
        std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
        return v[v.size() / 2];
    }
}

bool App::records() const { return drill && !editor && !watch && botsActive(); }

StopTrainer::Mode App::stopMode() const { return rhythm || watch || editor || level.isMenu ? StopTrainer::Off : StopTrainer::Mode(int(settings.stopTrainer)); }

bool App::tooFast() const { return !player.onGround || horizontalSpeed(player) > training.accurate; }

// Before the weapon of this frame: how accurate it is now, and whether it may fire.
bool App::stopAllows(bool wants) {
    Training& t = training;
    if (const std::string& name = weapon.name(); weapon.ready() && t.accurateOf != name) {
        t.accurateOf = name;
        t.accurate = accurateSpeed(weapon.num(), settings.mov.maxSpeed);
    }
    if (weapon.ready()) {
        const auto e = weapon.aimError();
        t.own = e.shot;
        t.moving = e.movement;
    }
    const bool may = hand == 2 || t.stop.allows(stopMode(), wants, tooFast());
    if (std::exchange(t.stop.changed, false)) {
        settings.stopLevel = float(t.stop.level);
        static constexpr const char* kLevels[]{"", "LOCK", "SHOW", "TEST"};
        t.notice = std::string("Stop trainer: now ") + kLevels[size_t(t.stop.level)];
        chat.say(ChatLog::Channel::System, t.notice, time);
    }
    return may;
}

// A new round: nothing of the one before goes on.
void App::freshRound() {
    training.starts = true;
    training.ended = false;
}

void App::recordStep() {
    Training& t = training;
    if (!records()) return;
    if (drill->wait() > 0) return;
    if (t.starts) {
        t.starts = false;
        std::vector<Vec3> places;
        if (const auto* attack = dynamic_cast<const AttackDrill*>(drill.get()))
            for (const DrillSpot& s : attack->plan().spots) places.push_back(s.pos);
        Bot b;
        b.j.height = 196;
        t.recorder.heads.standing = bots.head(b);
        b.j.height = 156;
        t.recorder.heads.crouched = bots.head(b);
        t.recorder.start(std::move(places));
        t.context.round++;
    }
    if (!t.recorder.isGoing()) return;
    Recorder::Me me;
    me.feet = player.pos;
    me.vel = player.vel;
    me.eye = player.eye;
    me.height = player.height;
    me.yaw = yaw;
    me.pitch = pitch;
    me.onGround = player.onGround;
    me.alive = life > 0;
    me.reloading = hand != 2 && weapon.ready() && weapon.reloading();
    me.bullets = weapon.ready() ? weapon.bullets : 0;
    me.dashing = horizontalSpeed(player) > kDashes;
    me.updrafting = player.vel.z > kFlies;
    if (usesAbilities()) me.dashReady = abilities->slots[AbilityE].charges > 0;
    me.accurate = t.accurate;
    me.fov = camera.fovH;
    std::vector<Recorder::Enemy> them;
    them.reserve(bots.list.size());
    for (const Bot& b : bots.list) them.push_back({b.j.pos, b.j.height, b.alive, int(b.gun)});
    t.recorder.step(level.world(), me, them, kStep);
}

// One pull of the trigger. False: its bullets do no damage.
bool App::recordShot() {
    Training& t = training;
    const bool fast = tooFast(), first = time - std::exchange(t.lastBullet, time) > .2;
    t.graph.push_back({time, t.moving, t.own, fast});
    if (records()) t.recorder.shot(t.own, t.moving);
    return t.stop.bullet(stopMode(), first, fast);
}

// Once per frame: a round that ended is told and written.
void App::pollRounds() {
    Training& t = training;
    while (!t.graph.empty() && time - t.graph.front().at > kGraphSeconds) t.graph.pop_front();
    while (!t.marks.empty() && time - t.marks.front().at > 4) t.marks.pop_front();
    if (!records() || t.ended) return;
    const Drill::News news = drill->news();
    if (news.text.empty() || t.starts) return;
    t.ended = true;
    t.endedAt = time;
    RoundEnd e;
    e.won = news.good;
    const Spike* s = drill->spike();
    e.ended = life <= 0 || news.text == "YOU DIED" ? "died" : s && s->state() == Spike::Defused ? "defused" : s && s->state() == Spike::Exploded ? "exploded" : news.good ? "cleared" : "time";
    if (const auto* attack = dynamic_cast<const AttackDrill*>(drill.get())) e.bots = int(attack->drawn().size());
    else e.bots = int(bots.list.size());
    const RoundReport r = t.recorder.finish();
    Context& c = t.context;
    c.map = textOf(level.name);
    c.mode = "drill";
    c.source = textOf(drillFile.filename());
    c.retry = std::exchange(t.retry, false);
    c.rank = kRanks[size_t(settings.botsRank)].name;
    c.weapon = hand == 2 ? "Knife" : weapon.name();
    c.ammo = settings.drillAmmo == 0 ? "magazine" : settings.drillAmmo == 1 ? "reserve" : "match";
    c.abilities = !usesAbilities() ? "off" : settings.endlessAbilities > 0 ? "unlimited" : "match";
    static constexpr const char* kModes[]{"", "lock", "show", "test"};
    c.stopTrainer = kModes[size_t(t.stop.now(stopMode()))];
    c.agent = agentName();
    if (c.run.empty()) c.run = newRun();
    const std::string now = timeNow();
    std::vector<std::string> lines;
    for (const Fight& f : r.fights) lines.push_back(fightLine(now, c, f));
    lines.push_back(roundLine(now, c, r, e));
    if (!test.on && !addResults(rootFolder() / L"results", now, lines)) chat.say(ChatLog::Channel::Warning, "The results could not be written in the folder \"results\"", time);
    if (test.on) addResults(test.folder / L"results", now, lines);
    t.reports.push_back(r);
    t.ends.push_back(e);
    if (t.reports.size() > 60) t.reports.erase(t.reports.begin()), t.ends.erase(t.ends.begin());
    t.shown = 0;
}

// Another drill, or the same one from the start: another visit.
void App::freshVisit() {
    training.context.run = newRun();
    training.context.round = 0;
    training.reports.clear();
    training.ends.clear();
    freshRound();
}

// ---- over the image

void App::drawTraining() {
    Training& t = training;
    HudArt& art = gameHud.art;
    const ImVec2 middle{art.width() / 2, 540};
    const StopTrainer::Mode mode = t.stop.now(stopMode());
    if ((mode == StopTrainer::Lock || mode == StopTrainer::Show) && hand != 2 && weapon.ready() && alive) {
        // how fast I go, and until where it is accurate
        const float most = settings.mov.maxSpeed * weapon.speed(), now = std::min(1.f, horizontalSpeed(player) / most), good = t.accurate / most;
        constexpr float kWide = 130, kHigh = 4;
        const ImVec2 at{middle.x - kWide / 2, middle.y + 46};
        const bool fast = tooFast();
        art.rect({at.x - 1, at.y - 1}, {kWide + 2, kHigh + 2}, MenuKit::dark(.55f));
        art.rect(at, {kWide * good, kHigh}, MenuKit::green(.35f));
        art.rect(at, {kWide * now, kHigh}, fast ? MenuKit::red() : MenuKit::green());
        art.rect({at.x + kWide * good - 1, at.y - 3}, {2, kHigh + 6}, MenuKit::cream(.9f));
    }
    if (mode == StopTrainer::Show && !t.marks.empty()) {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        float m[16];
        cameraMatrix(viewCamera(), renderer.aspect(), m);
        for (const Training::Mark& k : t.marks) {
            const Vec3& p = k.where;
            const float w = m[12] * p.x + m[13] * p.y + m[14] * p.z + m[15];
            if (w < 10) continue;
            const ImVec2 at{(1 + (m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3]) / w) * screen.x / 2, (1 - (m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7]) / w) * screen.y / 2};
            const float big = std::clamp(900 / w, 2.f, 7.f) * art.unit(), left = float(1 - (time - k.at) / 4);
            ImGui::GetBackgroundDrawList()->AddCircleFilled(at, big, MenuKit::red(std::clamp(left, 0.f, 1.f)).packed());
        }
    }
    if (settings.errorGraph > 0) drawErrorGraph();
    if (settings.roundSummary > 0 && t.ended && !t.reports.empty() && time - t.endedAt < 6) drawSummary();
}

// The last five seconds: yellow is the error of the gun itself, and blue what moving adds to it.
void App::drawErrorGraph() {
    const Training& t = training;
    HudArt& art = gameHud.art;
    const bool graph = settings.errorGraph != 1, words = settings.errorGraph != 2;
    constexpr float kWide = 300, kTall = 92, kMost = 6;  // degrees
    const HudColor yellow{.95f, .68f, .06f, .95f}, blue{.1f, .42f, .95f, .95f};
    const float x = art.width() - kWide - 24;
    float y = 214;
    if (words) {
        char own[48], moving[48];
        const Training::Point last = t.graph.empty() ? Training::Point{} : t.graph.back();
        std::snprintf(own, sizeof own, "Firing error %.2f", double(t.graph.empty() ? t.own : last.own));
        std::snprintf(moving, sizeof moving, "Movement error %.2f", double(t.graph.empty() ? t.moving : last.moving));
        art.text(HudArt::Medium, 10.5f, {x, y}, own, yellow, {0, 0, 0, .7f});
        art.text(HudArt::Medium, 10.5f, {x + 142, y}, moving, blue, {0, 0, 0, .7f});
        y += 22;
    }
    if (!graph) return;
    art.rect({x, y}, {kWide, kTall}, MenuKit::dark(.45f));
    for (const float line : {2.f, 4.f}) art.rect({x, y + kTall - kTall * line / kMost}, {kWide, 1}, MenuKit::cream(.14f));
    for (const Training::Point& p : t.graph) {
        const float at = x + kWide * (1 - float(time - p.at) / kGraphSeconds), low = std::min(p.own, kMost) / kMost * kTall, high = std::min(p.moving, kMost - std::min(p.own, kMost)) / kMost * kTall;
        art.rect({at - 2, y + kTall - std::max(low, 2.f)}, {4, std::max(low, 2.f)}, yellow);
        if (high > .5f) art.rect({at - 2, y + kTall - std::max(low, 2.f) - high}, {4, high}, blue);
    }
}

// Between one round and the next: two lines at most. The whole report is in the menu.
void App::drawSummary() {
    const Training& t = training;
    const RoundReport& r = t.reports.back();
    if (r.fights.empty()) return;
    HudArt& art = gameHud.art;
    const int won = int(std::count_if(r.fights.begin(), r.fights.end(), [](const Fight& f) { return f.result == FightEnd::Won; }));
    std::string first = std::to_string(won) + " of " + std::to_string(r.fights.size()) + (r.fights.size() == 1 ? " fight won." : " fights won.");
    if (r.bursts) first += "  " + std::to_string(r.bursts - r.burstsMoving) + " of " + std::to_string(r.bursts) + " first bullets shot standing.";
    const Mistake m = r.mistake();
    const std::string second = m == NoMistake ? "Nothing to correct." : mistakeText(m);
    const float wide = std::max(art.measure(HudArt::Medium, 13, first).x, art.measure(HudArt::Medium, 13, second).x) + 44, x = art.width() / 2 - wide / 2;
    constexpr float kTop = 786;
    art.rect({x, kTop}, {wide, 76}, MenuKit::dark(.62f));
    art.rect({x, kTop}, {3, 76}, m == NoMistake ? MenuKit::green() : MenuKit::red());
    art.text(HudArt::Medium, 13, {x + 20, kTop + 12}, first, MenuKit::cream(.8f));
    art.text(HudArt::Medium, 13, {x + 20, kTop + 40}, second, MenuKit::cream());
}

// ---- the page REPORT of the menu

void App::reportPage() {
    Training& t = training;
    kit.beginList("report", MenuKit::kUnderSubtabs);
    if (t.reports.empty()) {
        kit.note("Play a round, and what happened in it is told here: each fight, where your crosshair was, how fast your first bullet came and whether you were standing.");
        kit.endList();
        return;
    }
    t.shown = std::clamp(t.shown, 0, int(t.reports.size()) - 1);
    const size_t which = t.reports.size() - 1 - size_t(t.shown);
    const RoundReport& r = t.reports[which];
    const RoundEnd& e = t.ends[which];
    const int step = kit.buttons({"THE ROUND BEFORE", "THE NEXT ONE"}, {}, (which == 0 ? 1u : 0u) | (t.shown == 0 ? 2u : 0u));
    if (step == 0) t.shown++;
    if (step == 1) t.shown--;
    char b[160];
    std::snprintf(b, sizeof b, "%s, %s after %.1f seconds. %d %s, %d %s shot.", e.won ? "Won" : "Lost", e.ended.c_str(), r.seconds, r.kills, r.kills == 1 ? "kill" : "kills", r.bullets, r.bullets == 1 ? "bullet" : "bullets");
    kit.section(("ROUND " + std::to_string(which + 1)).c_str());
    kit.note(b);
    if (const Mistake m = r.mistake(); m != NoMistake) kit.note(std::string("Work on this: ") + mistakeText(m));
    for (const Fight& f : r.fights) {
        const std::string how = f.result == FightEnd::Won ? "won" : f.result == FightEnd::Lost ? "lost" : "broke off";
        std::snprintf(b, sizeof b, "Fight %d: %s    %s at %.0f m", f.number, how.c_str(), *gunOf(f.enemyGun) ? gunOf(f.enemyGun) : "enemy", double(f.distance));
        ImGui::PushID(f.number);
        kit.actions(b, peekName(f.peek) == std::string("none") ? "" : peekName(f.peek), {});
        kit.note(fightText(f));
        ImGui::PopID();
    }

    // all of this visit together
    kit.section("THIS VISIT");
    std::vector<float> height, side, first, stopLeft, stopRight;
    int bursts = 0, moving = 0, early = 0, clicks = 0, fights = 0, won = 0;
    for (const RoundReport& q : t.reports) {
        bursts += q.bursts;
        moving += q.burstsMoving;
        for (const Fight& f : q.fights) {
            fights++;
            won += f.result == FightEnd::Won;
            if (f.heightCm) height.push_back(*f.heightCm), side.push_back(std::fabs(*f.side));
            if (f.firstBullet) first.push_back(*f.firstBullet);
            if (f.clickedEarly) clicks++, early += *f.clickedEarly;
            if (f.stop && f.strafe && *f.strafe != Went::Other) (*f.strafe == Went::Left ? stopLeft : stopRight).push_back(*f.stop);
        }
    }
    const auto say = [&](const char* how, auto... v) {
        std::snprintf(b, sizeof b, how, v...);
        kit.note(b);
    };
    say("%d rounds, %d fights, %d won.", int(t.reports.size()), fights, won);
    if (bursts) say("First bullets shot standing: %d of %d (%d%%).", bursts - moving, bursts, 100 * (bursts - moving) / bursts);
    for (const auto& [v, name] : {std::pair{&stopLeft, "left"}, std::pair{&stopRight, "right"}})
        if (!v->empty()) {
            const float m = middle(*v);
            say(m < 0 ? "Going %s, your first bullet comes %.0f ms too early." : "Going %s, your first bullet comes %.0f ms after you can hit.", name, double(std::fabs(m)));
        }
    if (clicks) say("Clicked before the crosshair was on him: %d of %d.", early, clicks);
    if (!height.empty()) say("Crosshair when he came into view: %.0f cm %s his head, %.0f degrees to the side.", double(std::fabs(middle(height))), middle(height) < 0 ? "under" : "over", double(middle(side)));
    if (!first.empty()) say("First bullet: %.0f ms after he came into view.", double(middle(first)));
    kit.endList();
}

// The rows of what trains the habits, in OPTIONS.
void App::trainerRows() {
    kit.section("TRAINER");
    int mode = int(settings.stopTrainer);
    if (kit.dropdown("Stop Trainer", mode, {"Off", "Lock: no shot on the run", "Show: a shot on the run does nothing", "Test: a normal gun, told at the end", "Automatic: by how clean you shoot"},
            "Teaches you to stand still for the first bullet. Let go of the key and wait one beat: you are accurate again in 0.13 seconds.")) {
        settings.stopTrainer = float(mode);
        training.stop = {};
        training.stop.level = int(settings.stopLevel);
    }
    kit.onOff("Summary After Each Round", settings.roundSummary, "Two lines between one round and the next. The whole report is in REPORT.");
}
