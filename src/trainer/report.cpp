// The fight report on the screen: what the recorder sees in each step, the lines of the results, the stop trainer, the graph of the error and the page of the
// menu that tells what happened.
#include "app/app.h"
#include "game/drills/attack_drill.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>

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
    if (const Exercise* x = exercise(); x && !x->mayFire()) return false;
    if (hand != 2 && !burstAllows(wants)) return false;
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
    drawUses();
}

void App::recordStep() {
    Training& t = training;
    if (!records()) return;
    if (drill->wait() > 0) return;
    Recorder::Me me = meNow();
    me.dashing = horizontalSpeed(player) > kDashes;
    me.updrafting = player.vel.z > kFlies;
    if (usesAbilities()) me.dashReady = abilities->slots[AbilityE].charges > 0;
    me.accurate = t.accurate;
    me.fov = camera.fovH;
    Exercise* x = exercise();
    if (anyExercise()) anyExercise()->see(me);
    if (t.starts) {
        t.starts = false;
        std::vector<Vec3> places;
        if (x) places = x->places();
        else if (const auto* attack = dynamic_cast<const AttackDrill*>(drill.get()))
            for (const DrillSpot& s : attack->plan().spots) places.push_back(s.pos);
        Bot b;
        b.j.height = 196;
        t.recorder.heads.standing = bots.head(b);
        b.j.height = 156;
        t.recorder.heads.crouched = bots.head(b);
        t.recorder.start(std::move(places));
        t.context.round++;
        t.speed = int(std::lround(settings.gameSpeed));
        if (!x || x->tellsRound()) startFilm();
    }
    if (!t.recorder.isGoing()) return;
    std::vector<Recorder::Enemy> them;
    them.reserve(bots.list.size());
    if (!x || x->tellsRound())
        for (const Bot& b : bots.list) them.push_back({b.j.pos, b.j.height, b.alive && !b.ally, int(b.gun)});
    t.recorder.step(level.world(), me, them, kStep);
    stepFilm();
}

// One pull of the trigger. False: its bullets do no damage.
bool App::recordShot() {
    Training& t = training;
    burstShots++;
    const bool fast = tooFast(), first = time - std::exchange(t.lastBullet, time) > .2;
    t.graph.push_back({time, t.moving, t.own, fast});
    if (records()) {
        t.recorder.shot(t.own, t.moving);
        guides.film.shot(Film::kMe, thingInHand(), yaw, pitch);
        if (Exercise* x = exercise()) x->fired(first, fast);
    }
    return t.stop.bullet(stopMode(), first, fast);
}

namespace {
    int regionOf(int region) { return region == Head ? 1 : region == Leg ? 2 : 0; }
}

void App::noteHit(const Hit& hit, int thing, bool wall) {
    if (!records()) return;
    training.recorder.hit(hit.who, hit.region, hit.killed, wall);
    guides.film.hit(Film::kMe, hit.who, thing, regionOf(hit.region), hit.damage, wall);
    if (hit.killed) guides.film.died(hit.who, Film::kMe, thing, hit.region == Head, wall);
    if (Exercise* x = anyExercise()) x->damaged(hit.who, hit.region, hit.damage), x->hitSomebody(hit.who, hit.region, hit.killed);
}

void App::noteShotAtMe(const BotShot& shot) {
    if (!records()) return;
    training.recorder.shotAtMe(shot.who);
    guides.film.shot(shot.who, int(shot.gun), std::atan2(shot.dir.y, shot.dir.x), std::asin(std::clamp(shot.dir.z, -1.f, 1.f)));
}

void App::noteHurt(const BotShot& shot) {
    if (!records()) return;
    training.recorder.hurt(shot.who, shot.from, shot.dir, shot.region, life <= 0);
    guides.film.hit(shot.who, Film::kMe, int(shot.gun), regionOf(shot.region), shot.damage, shot.wall);
    if (life <= 0) guides.film.died(Film::kMe, shot.who, int(shot.gun), shot.region == Head, shot.wall);
}

// Once per frame: a round that ended is told and written.
void App::pollRounds() {
    Training& t = training;
    pollGhost();
    pollCrowd();
    while (!t.graph.empty() && time - t.graph.front().at > kGraphSeconds) t.graph.pop_front();
    while (!t.marks.empty() && time - t.marks.front().at > 4) t.marks.pop_front();
    if (!records() || t.ended) return;
    const Drill::News news = drill->news();
    if (news.text.empty() || t.starts) return;
    t.ended = true;
    t.endedAt = time;
    dayRound();
    Exercise* x = exercise();
    RoundEnd e;
    e.won = news.good;
    const Spike* s = drill->spike();
    e.ended = life <= 0 || news.text == "YOU DIED" ? "died" : s && s->state() == Spike::Defused ? "defused" : s && s->state() == Spike::Exploded ? "exploded" : news.good ? "cleared" : "time";
    if (x && x->ended()) {
        e.ended = x->ended()->how;
        e.job = x->job();
        e.jobDone = x->jobDone();
    }
    if (const auto* attack = dynamic_cast<const AttackDrill*>(drill.get())) e.bots = int(attack->drawn().size());
    else if (crowd()) e.bots = int(crowd()->crowd() ? std::count_if(bots.list.begin(), bots.list.end(), [](const Bot& b) { return !b.ally; }) : 0);
    else if (x) e.bots = int(x->plan().spots.size());
    else e.bots = int(bots.list.size());
    const RoundReport r = t.recorder.finish();
    Context& c = t.context;
    c.map = textOf(level.name);
    c.mode = x ? x->mode : "drill";
    c.source = x ? x->source : textOf(drillFile.filename());
    if (!level.hasMap) c.map.clear();
    c.retry = std::exchange(t.retry, false);
    c.rank = kRanks[size_t(rankNow())].name;
    c.habits = crowd() && crowd()->usesHabits();
    c.weapon = hand == 2 ? "Knife" : weapon.name();
    c.ammo = settings.drillAmmo == 0 ? "magazine" : settings.drillAmmo == 1 ? "reserve" : "match";
    c.abilities = !usesAbilities() ? "off" : settings.endlessAbilities > 0 ? "unlimited" : "match";
    static constexpr const char* kModes[]{"", "lock", "show", "test"};
    c.stopTrainer = kModes[size_t(t.stop.now(stopMode()))];
    c.agent = agentName();
    c.help = guidesOn() ? "learn" : settings.help == 2 ? "test" : "play";
    c.gameSpeed = t.speed;
    const auto* mode = dynamic_cast<const ModeDrill*>(drill.get());
    c.weekly = mode && mode->weekly() ? weekOf(dayOf(wallNow())) : "";
    if (!c.weekly.empty()) c.help = "test";
    if (settings.burstLimit > 0) c.burstLimit = int(settings.burstLimit);
    else c.burstLimit.reset();
    c.plan = program.day.goes ? "today" : "";
    if (c.run.empty()) c.run = newRun();
    const std::string now = timeNow();
    if (!x || x->counts) {
        std::vector<std::string> lines;
        if (x) lines = x->lines(now, c);
        if (!x || x->tellsFights())
            for (const Fight& f : r.fights) lines.push_back(fightLine(now, c, f));
        if (!x || x->writesRound()) lines.push_back(roundLine(now, c, r, e));
        if (x)
            for (std::string& l : x->report(now, c, r)) lines.push_back(std::move(l));
        writeResults(now, lines);
    }
    climb();
    growSpeed(e.won && r.mistake() == NoMistake);
    if (x && !x->tellsRound()) return;
    t.reports.push_back(r);
    t.ends.push_back(e);
    endFilm(e.won, e.ended == "died" ? "elimination" : e.ended);
    if (t.reports.size() > 60) t.reports.erase(t.reports.begin()), t.ends.erase(t.ends.begin());
    t.shown = 0;
}

// In the file, and for what is worked out from it while the program is open.
void App::writeResults(const std::string& now, const std::vector<std::string>& lines) {
    if (lines.empty()) return;
    const auto folder = test.on ? test.folder / L"results" : rootFolder() / L"results";
    if (!addResults(folder, now, lines)) chat.say(ChatLog::Channel::Warning, "The results could not be written in the folder \"results\"", time);
    past();
    for (const std::string& l : lines) program.history.get()->add(l);
}

// Slow to full speed: every clean round brings it closer to the real one.
void App::growSpeed(bool clean) {
    if (settings.gameSpeed >= 100 || settings.speedGrows <= 0) return;
    const float before = settings.gameSpeed;
    settings.gameSpeed = std::clamp(settings.gameSpeed + (clean ? 10.f : -5.f), 50.f, 100.f);
    if (settings.gameSpeed != before) notify(clean ? "Clean. Now at " + std::to_string(int(settings.gameSpeed)) + "% of the real speed." : "Back to " + std::to_string(int(settings.gameSpeed)) + "%. Clean first, then fast.");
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
    const Exercise* now = exercise();
    const std::string own = now ? now->summary() : std::string();
    if (r.fights.empty() && own.empty()) return;
    HudArt& art = gameHud.art;
    const int won = int(std::count_if(r.fights.begin(), r.fights.end(), [](const Fight& f) { return f.result == FightEnd::Won; }));
    std::string first = std::to_string(won) + " of " + std::to_string(r.fights.size()) + (r.fights.size() == 1 ? " fight won." : " fights won.");
    if (r.bursts) first += "  " + std::to_string(r.bursts - r.burstsMoving) + " of " + std::to_string(r.bursts) + " first bullets shot standing.";
    if (!own.empty()) first = own;
    const Mistake m = r.mistake();
    const std::string second = m != NoMistake ? mistakeText(m) : own.empty() ? "Nothing to correct." : "";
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
        const bool isFilmed = t.reports.size() - which <= guides.films.size();
        const int see = kit.actions(b, peekName(f.peek) == std::string("none") ? "" : peekName(f.peek), {"MY EYES", "HIS EYES"}, isFilmed ? 0 : 3);
        if (see >= 0) {
            ImGui::PopID();
            kit.endList();
            return seeFight(which, f, see == 1);
        }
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
    kit.slider("Burst Limit", settings.burstLimit, 0, 10, 0, "The gun stops after that many bullets until you let go of the trigger. It only works in here.", "No limit", " bullets");
    kit.onOff("Only From 10 m On", settings.burstFar, "Up close you spray, so there is no limit with somebody in sight nearer than that.");
    kit.onOff("Enemies Like Real People", settings.realBots, "Each enemy plays as one real person of the rank you chose, from your file of habits. They only know what they see and hear. Without enough of that rank, the bots stay as they always were.");
    const auto people = habitsNow();
    const int rank = int(settings.botsRank);
    if (!people) kit.note(habits.error.empty() ? "There is no file of habits yet. Sightline writes it from your replays." : "The file of habits is not right: " + habits.error);
    else if (!people->enough(rank)) kit.note(std::string(kRanks[size_t(rank)].name) + " has " + std::to_string(people->ranks[size_t(rank)].fights) + " of " + std::to_string(Habits::kFights) + " fights and " + std::to_string(people->ranks[size_t(rank)].persons.size()) + " of " + std::to_string(Habits::kPersons) + " people.");
    kit.onOff("Summary After Each Round", settings.roundSummary, "Two lines between one round and the next. The whole report is in REPORT.");
}
