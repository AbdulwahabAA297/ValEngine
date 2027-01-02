// The training of today for the program: what it chooses from, its page, and playing it, one thing after the other, also from one map to another.
#include "app/app.h"
#include "trainer/content.h"
#include "trainer/jett_room.h"
#include "trainer/lesson.h"
#include <algorithm>

using namespace trainer;

namespace {
    std::string plural(int n, const char* what) { return std::to_string(n) + ' ' + what + (n == 1 ? "" : "s"); }
    std::string clock(float seconds) { const int s = int(std::ceil(std::max(0.f, seconds))); return std::to_string(s / 60) + ":" + std::to_string(100 + s % 60).substr(1); }
    // Of the same thing, whichever one of a set it is now.
    bool isSame(const Order& a, const Order& b) { return a.kind == b.kind && (a.kind == "aim" ? !a.words.empty() && !b.words.empty() && a.words[0] == b.words[0] : a.words == b.words); }
}

// The habit that costs the most: what Sightline says, or else my own matches, or else what I do in here.
std::pair<std::string, std::string> App::mainHabit() {
    if (const auto* p = realProgress(); p && !p->habit.empty()) return {p->habit, p->habitText.empty() ? "Your main habit now" : p->habitText};
    if (const Mine* mine = mineNow())
        for (const MyHabit& h : mine->habits)
            if (h.of >= 6 && h.share() >= .2f) return {h.id, h.text + " in " + std::to_string(h.times) + " of " + std::to_string(h.of) + " fights you lost"};
    const auto weeks = weeksHere(past());
    if (!weeks.empty())
        if (const auto& last = weeks.rbegin()->second; last.shares.contains("moving") && last.shares.at("moving").of >= 20 && last.shares.at("moving").value >= .2f)
            return {"shot_moving", "You shot while you were moving in " + std::to_string(int(std::lround(last.shares.at("moving").value * 100))) + "% of your fights in here this week"};
    return {};
}

const RealProgress* App::realProgress() {
    const auto file = rootFolder() / L"progress" / L"real.progress";
    std::error_code e;
    const auto when = std::filesystem::last_write_time(file, e);
    if (e) return realNumbers.has = false, nullptr;
    if (when != realNumbers.when) {
        realNumbers.when = when;
        std::string text;
        realNumbers.error.clear();
        realNumbers.has = readWholeFile(file, text) && readProgress(realNumbers.now, text, realNumbers.error);
    }
    return realNumbers.has ? &realNumbers.now : nullptr;
}

// Everything there is to train now, and how badly each thing is needed.
std::vector<Choice> App::dayChoices() {
    std::vector<Choice> r;
    const History& h = past();
    const int today = dayOf(wallNow());
    const auto maps = mapsNow();
    const Mine* mine = mineNow();
    const auto& rounds = preaimNow();
    const auto add = [&](DayPart part, float need, std::string kind, std::string level, std::string what, std::string title, std::string because = {}) -> Choice& {
        Choice c;
        c.item.part = part;
        c.item.kind = std::move(kind), c.item.level = std::move(level), c.item.what = std::move(what), c.item.title = std::move(title), c.item.because = std::move(because);
        c.need = need;
        r.push_back(std::move(c));
        return r.back();
    };
    // two or three maps for one day: the ones that cost the most, the ranked ones first
    std::vector<std::pair<float, std::string>> order;
    for (size_t k = 0; k < maps.size(); k++) {
        const std::string& map = maps[k];
        float cost = std::find(content().pool.begin(), content().pool.end(), map) != content().pool.end() ? 3.f : 0.f;
        if (mine) {
            for (const Weak& w : mine->weak)
                if (w.map == map) cost += std::min(w.cost(), 6.f) * .15f;
            if (const auto i = mine->all.rounds.find(map); i != mine->all.rounds.end())
                for (const SideRounds& s : i->second)
                    if (s.played >= 6) cost += float(s.lost) / float(s.played);
        }
        if (textOf(level.name) == map) cost += .6f;
        cost += float((unsigned(today) * 2654435761u + unsigned(k) * 40503u) % 100) / 100;
        order.push_back({cost, map});
    }
    std::stable_sort(order.rbegin(), order.rend(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::string> now;
    for (const auto& [cost, map] : order)
        if (now.size() < (settings.dayMinutes >= 90 ? 3u : 2u)) now.push_back(map);
    const auto title = [](const std::string& map) { return mapTitle(pathOf(map).wstring()); };
    const auto weeks = weeksHere(h);
    float moving = .35f;
    if (!weeks.empty())
        if (const auto i = weeks.rbegin()->second.shares.find("moving"); i != weeks.rbegin()->second.shares.end() && i->second.of >= 10) moving = i->second.value;
    const auto percent = std::to_string(int(std::lround(moving * 100))) + "%";

    for (const std::string& map : now) {
        const auto mode = [&](DayPart part, float need, const char* id, const char* name, std::string because = {}) -> Choice& {
            const auto& known = roundLevelsFor("training");
            const auto i = known.find(std::string(id) + "@" + map);
            Choice& c = add(part, need, "training", "auto", map + "#" + id, std::string(name) + ", " + title(map), std::move(because));
            if (i != known.end() && i->second.tries) {
                c.fresh = false;
                c.need = need * .6f + .4f * (1 - float(i->second.good) / float(i->second.tries));
                c.due = i->second.learned && i->second.due <= today;
                if (c.item.because.empty()) c.item.because = "You won " + std::to_string(i->second.good) + " of " + std::to_string(i->second.tries) + " here.";
            }
            return c;
        };
        mode(DayPart::Stopping, .3f + moving, "duels", "Strafing duel", "You were moving in " + percent + " of your first bullets lately.");
        mode(DayPart::Holding, .55f, "angle-holding", "Holding angles");
        mode(DayPart::Clearing, .6f, "angle-trainer", "Angle trainer");
        mode(DayPart::Repeek, .45f, "repeek", "Repeek");
        mode(DayPart::Retakes, .45f, "retake", "Retake");
        mode(DayPart::Retakes, .35f, "post-plant", "After the plant");
        mode(DayPart::Retakes, .3f, "clutch", "Clutch");
        mode(DayPart::Operator, .35f, "beat-operator", "Beat the Operator");
        mode(DayPart::Sound, .4f, "sound", "Steps behind a wall");
        mode(DayPart::Fights, .35f, "full-match", "Full match");
        add(DayPart::Deathmatch, .35f, "deathmatch", "free", map, "Deathmatch, " + title(map));
        // the ways in, the lowest level first
        if (mine)
            if (const auto i = mine->entries.find(map); i != mine->entries.end())
                for (const Entry& e : i->second) {
                    const PreaimLevel l = preaimLevel(e, rounds);
                    Choice& c = add(DayPart::Preaim, .75f - .06f * float(l.level), "training", "auto", map + "#preaim#" + e.id(), "Preaim " + e.title + ", " + title(map), "You are at level " + std::to_string(l.level) + " of 10 here." + (l.times && std::fabs(l.heightDeg) > .7f ? l.heightDeg < 0 ? " Your crosshair is usually too low." : " Your crosshair is usually too high." : ""));
                    c.fresh = l.times == 0;
                    for (const auto& [id, k] : levelsFor("angle", e.source(stageAt(e, l.level)), "angle")) c.due |= k.learned && k.due <= today;
                }
        if (const Holds* holds = holdsOfFile(map); holds && !holds->all.empty()) {
            Choice& c = add(DayPart::Holds, .5f, "hold", "auto", map + ".holds", "Places to hold, " + title(map), "Where good players stand on defense.");
            for (const auto& [id, k] : roundLevelsFor("hold"))
                if (id.ends_with("@" + map)) c.fresh = false, c.due |= k.learned && k.due <= today;
        }
        std::error_code e;
        if (std::filesystem::exists(rootFolder() / L"spots" / pathOf(map + ".spots"), e)) {
            Choice& c = add(DayPart::DashSmoke, .5f, "spots", "auto", map + ".spots", "Dash and smoke spots, " + title(map));
            for (const auto& [id, k] : levelsFor("spot", map + ".spots", "spot")) c.fresh = false, c.due |= k.learned && k.due <= today;
        }
    }
    // where I die, on those maps first
    if (mine) {
        int n = 0;
        for (const Weak& w : mine->weak) {
            if (w.deaths.size() < 2 || n >= 6) break;
            n++;
            const std::string side = w.attack ? "attack" : "defense", at = std::to_string(int(w.at.x)) + "#" + std::to_string(int(w.at.y));
            const std::string why = "You died here " + plural(int(w.deaths.size()), "time") + " and lost " + plural(w.lost, "round") + ".";
            const float need = std::min(1.f, .45f + .09f * w.cost());
            add(DayPart::Preaim, need, "training", "auto", w.map + "#weak#route#" + side + "#" + at, "The angles you die to: " + weakTitle(*mine, w), why);
            if (!w.attack) add(DayPart::Holds, need, "training", "auto", w.map + "#weak#hold#" + side + "#" + at, "Hold where you die: " + weakTitle(*mine, w), why);
            const MyDeath& last = *w.deaths.front();
            add(DayPart::Fights, need, "situation", "-", last.match + ".match#at-" + std::to_string(last.round) + "-" + std::to_string(int(last.ms)), "That fight again: " + weakTitle(*mine, w), why);
        }
    }
    guides.routes.poll(rootFolder() / L"routes", L".route", time, [](Route& q, const std::filesystem::path& f, std::string& e) { return loadRoute(q, f, e); });
    for (const auto* item : guides.routes.items()) {
        if (!item->error.empty() || std::find(now.begin(), now.end(), item->thing.map) == now.end()) continue;
        Choice& c = add(item->thing.attack ? DayPart::AttackRoutes : DayPart::Clearing, .55f, "route", "auto", item->name, item->thing.title + ", " + title(item->thing.map), item->thing.source == "sightline" ? "Made from your own matches." : "");
        for (const auto& [id, k] : levelsFor("angle", item->name, "angle")) c.fresh = false, c.due |= k.learned && k.due <= today;
    }
    // the rest is in the room
    const auto lesson = [&](DayPart part, float need, const char* id, const char* name) {
        int right = 0, tries = 0;
        for (const History::Line& l : h.lines())
            if (h.is(l, "mode", "lesson") && h.is(l, "kind", "round") && h.is(l, "source", id)) right += h.is(l, "result", "won"), tries++;
        add(part, need * (tries >= 5 && right * 5 >= tries * 4 ? .4f : 1.f), "lesson", "practice", id, std::string("Lesson: ") + name).fresh = !tries;
    };
    lesson(DayPart::Stopping, .3f + moving, "stop", "stop, then shoot");
    lesson(DayPart::Repeek, .5f, "repeek", "repeeking");
    lesson(DayPart::Clearing, .45f, "slice", "one angle at a time");
    lesson(DayPart::DashSmoke, .5f, "jett-dash-in", "dash in");
    lesson(DayPart::DashSmoke, .55f, "jett-peek-dash-out", "peek and dash out");
    lesson(DayPart::DashSmoke, .5f, "jett-smoke-peek", "peek from the smoke");
    const auto set = [&](DayPart part, float need, const char* id) {
        const auto all = scenariosOf(id);
        float levels = 0;
        int runs = 0;
        for (const std::string& s : all) {
            const AimScores a = aimScores(h, s, aim.back.contains(s));
            levels += float(a.level), runs += a.runs;
        }
        std::string name = id;
        for (const AimSet& a : aimSets())
            if (a.id == id) name = a.title;
        if (!all.empty()) add(part, need + .25f * (1 - levels / float(all.size()) / kAimLevels), "aim", "-", id, "Aim: " + name, runs ? "You are at level " + std::to_string(int(std::lround(levels / float(all.size())))) + " of 5 in this set." : "").fresh = !runs;
    };
    set(DayPart::Stopping, .25f + moving * .8f, "movement");
    set(DayPart::Aim, .4f, "control");
    set(DayPart::Aim, .4f, "dynamic");
    set(DayPart::Aim, .45f, "main");
    set(DayPart::Aim, .4f, "static");
    set(DayPart::Holding, .5f, "holding");
    set(DayPart::Operator, .4f, "oping");
    return r;
}

void App::makeDay() {
    readAimChoices();
    DayWish w;
    w.minutes = int(settings.dayMinutes), w.each = int(settings.dayEach), w.ranked = settings.dayRanked > 0;
    const int parts = int(settings.dayParts);
    for (size_t k = 0; k < kDayCount; k++) w.parts[k] = parts >> k & 1;
    const auto [habit, why] = mainHabit();
    w.habit = partOfHabit(habit);
    if (w.habit) w.habitWhy = why + ".";
    std::mt19937 rng(std::random_device{}());
    // what I locked stays where it was
    const DayPlan old = program.day.plan;
    program.day.plan = planDay(dayChoices(), w, rng);
    auto& items = program.day.plan.items;
    for (size_t k = 0; k < old.items.size() && k < items.size(); k++)
        if (old.items[k].locked) items[k] = old.items[k];
    program.day.plan.date = dateOf(dayOf(wallNow()));
}

// Ten minutes before ranked, all of it on one map.
DayPlan App::warmUp() {
    DayPlan p;
    p.title = "Warm-up";
    std::string map;
    const PlanItem* preaim = nullptr;
    const auto all = dayChoices();
    float most = -1;
    for (const Choice& c : all)
        if (c.item.kind == "training" && c.item.what.find("#preaim#") != std::string::npos && c.need > most) most = c.need, preaim = &c.item, map = c.item.what.substr(0, c.item.what.find('#'));
    const auto add = [&](std::string kind, std::string level, std::string what, std::string title, int minutes) {
        PlanItem i;
        i.kind = std::move(kind), i.level = std::move(level), i.what = std::move(what), i.title = std::move(title), i.amount = minutes;
        i.because = "Easy and slow. The score does not matter.";
        p.items.push_back(std::move(i));
    };
    if (preaim) add("training", "auto", preaim->what, preaim->title, 4);
    add("aim", "-", "set", "Aim: the short set", preaim ? 3 : 10);
    if (preaim) add("deathmatch", "free", map, "A short deathmatch, " + mapTitle(pathOf(map).wstring()), 3);
    return p;
}

// ---- playing it

// The parts of a plan that came without names: "Duels, ASCENT", and not "Ascent#duels".
void App::dayNames(DayPlan& plan) const {
    const auto& all = content();
    for (PlanItem& i : plan.items) {
        if (i.title != i.what) continue;
        const size_t cut = i.what.find('#');
        const std::string first = i.what.substr(0, cut), second = cut == i.what.npos ? "" : i.what.substr(cut + 1), mode = second.substr(0, second.find(' '));
        if (i.kind == "training") i.title = (mode == "preaim" ? "Preaim" : cardFor(mode, mode).title) + ", " + mapTitle(pathOf(first).wstring());
        else if (i.kind == "deathmatch") i.title = "Deathmatch, " + mapTitle(pathOf(first).wstring());
        else if (i.kind == "situation") i.title = "A fight of your own match";
        else if (i.kind == "weekly") i.title = "The weekly test";
        else if (i.kind == "ready") i.title = "Ready for ranked?";
        else if (i.kind == "lesson") i.title = cardFor(first, first).title;
        else if (i.kind == "aim") {
            const auto set = std::find_if(all.sets.begin(), all.sets.end(), [&](const AimSet& s) { return s.id == first; });
            i.title = set != all.sets.end() ? "Aim: " + set->title : cardFor(first, first).title;
        } else if (const Target t = targetOf(Order{i.kind, {first}}, rootFolder()); t.ended == Opened) {
            // what its own file says
            std::string text;
            if (!readWholeFile(t.file, text)) continue;
            size_t from = 0;
            if (!second.empty()) from = text.find("\n" + i.kind.substr(0, 4) + " " + second);  // "spot s1" and "hold h1"
            const size_t at = from == text.npos ? from : text.find("\ntitle ", from);
            if (at != text.npos) i.title = text.substr(at + 7, text.find_first_of("\r\n", at + 7) - at - 7);
        }
    }
}

void App::dayStart(DayPlan plan, size_t at) {
    Day& d = program.day;
    dayNames(plan);
    for (size_t k = 0; k < plan.items.size(); k++) plan.items[k].done = k < at;
    d.run = DayRun(std::move(plan), at);
    d.goes = true;
    d.failed = 0;
    daySave();
    dayGo();
}

void App::daySave() {
    const Day& d = program.day;
    if (!d.run || test.on) return;
    DayPlan p = d.run->plan();
    p.at = d.run->at();
    p.date = dateOf(dayOf(wallNow()));
    saveText(rootFolder() / L"plans" / L"now.session", planText(p));
}

// Opens the one it is at.
void App::dayGo() {
    Day& d = program.day;
    while (d.run && d.goes && !d.run->over()) {
        const PlanItem& i = d.run->now();
        d.lineFrom = past().lines().size();
        if (i.kind == "break") {
            d.breakUntil = wallNow() + double(d.run->left());
            return;
        }
        d.breakUntil = 0;
        d.opening = true;
        if (follow(i.order())) {
            d.failed = 0;
            return;
        }
        // it cannot be played: the next one
        d.opening = false;
        const std::string why = matchNotice.empty() ? guides.notice : matchNotice;
        notify(i.title + " was left out. " + why);
        d.run->next();
        if (++d.failed > 20) break;
    }
    dayDone();
}

void App::dayDone() {
    Day& d = program.day;
    d.goes = false;
    d.breakUntil = 0;
    daySave();
    command(Order{"page", {"today"}});
}

// What came out of the one that was played, in one line.
std::string App::dayResult() {
    const History& h = past();
    int rounds = 0, won = 0, firsts = 0, moving = 0, runs = 0;
    float best = 0;
    for (size_t k = program.day.lineFrom; k < h.lines().size(); k++) {
        const History::Line& l = h.lines()[k];
        if (h.is(l, "kind", "round")) rounds++, won += h.is(l, "result", "won");
        if (h.is(l, "kind", "fight") && h.has(l, "moving")) firsts++, moving += h.number(l, "moving") > 0;
        if (h.is(l, "kind", "aim")) runs++, best = std::max(best, h.number(l, "score", 0)), firsts += int(h.number(l, "first_bullets", 0)), moving += int(h.number(l, "first_bullets_moving", 0));
    }
    std::string r;
    const auto add = [&](const std::string& s) { r += (r.empty() ? "" : ", ") + s; };
    if (rounds) add(std::to_string(won) + " of " + plural(rounds, "round") + " won");
    if (runs) add(plural(runs, "run") + ", best " + std::to_string(int(best)));
    if (firsts >= 3) add(std::to_string(firsts - moving) + " of " + std::to_string(firsts) + " first bullets standing");
    return r;
}

void App::dayNext(bool skipped) {
    Day& d = program.day;
    if (!d.run || d.run->over()) return;
    d.run->says(skipped ? "skipped" : d.run->now().kind == "break" ? "" : dayResult());
    d.run->next();
    daySave();
    dayGo();
}

// Once per frame.
void App::pollDay() {
    Day& d = program.day;
    if (d.started != dayWas) {
        // another thing was opened by hand: today waits for me
        dayWas = d.started;
        if (d.run && d.goes && !d.run->over() && !std::exchange(d.opening, false) && !isSame(orderFrom(d.started), d.run->now().order())) {
            d.goes = false;
            notify("Your training of today waits for you. CONTINUE is in TODAY.");
        }
    }
    if (!d.run || !d.goes || d.run->over()) return;
    if (d.breakUntil > 0) {
        if (wallNow() >= d.breakUntil || (pressed[VK_SPACE] && !ui.menuOpen)) dayNext(false);
        return;
    }
    if (!isSame(orderFrom(d.started), d.run->now().order()) || !drill) return;
    if (playing() && !(drill->wait() > 0)) d.run->played(dt);
    if (!d.run->enough()) return;
    // the round that goes on is finished first, and read
    const AimDrill* a = aimDrill();
    const bool ends = a ? a->ended().has_value() : training.ended;
    if (!ends) dayEndsAt = time;
    if ((ends && time - training.endedAt > 2.4) || (!a && d.run->over90())) dayNext(false);
}

void App::dayRound() {
    Day& d = program.day;
    if (d.run && d.goes && !d.run->over() && isSame(orderFrom(d.started), d.run->now().order())) d.run->roundEnded();
}

void App::drawDay() {
    const Day& d = program.day;
    if (!d.run || !d.goes || d.run->over()) return;
    HudArt& art = gameHud.art;
    const auto& items = d.run->plan().items;
    if (d.breakUntil > 0) {
        art.rect({0, 0}, {art.width(), 1080}, {0, 0, 0, .82f});
        const auto line = [&](float y, float points, HudArt::Face face, const std::string& t, const HudColor& c) { art.text(face, points, {art.width() / 2 - art.measure(face, points, t).x / 2, y}, t, c); };
        line(360, 20, HudArt::Medium, "BREAK", MenuKit::green());
        line(400, 84, HudArt::Title, clock(float(d.breakUntil - wallNow())), MenuKit::cream());
        line(530, 16, HudArt::Medium, d.run->now().because, MenuKit::cream(.85f));
        if (d.run->at() + 1 < items.size()) line(576, 13, HudArt::Regular, "Then: " + items[d.run->at() + 1].title, MenuKit::cream(.6f));
        line(640, 12, HudArt::Regular, "SPACE goes on now", MenuKit::cream(.5f));
        return;
    }
    const std::string first = "TODAY  " + std::to_string(d.run->at() + 1) + " / " + std::to_string(items.size()), second = d.run->now().title;
    const std::string left = d.run->enough() ? "Last round of this one" : d.run->now().minutes ? clock(d.run->left()) : plural(int(d.run->left()), "round") + " left";
    const float x = 40, y = 392;
    art.text(HudArt::Medium, 11, {x, y}, first + "    " + left, MenuKit::green(), {0, 0, 0, .6f});
    art.text(HudArt::Medium, 11, {x, y + 20}, kit.shortened(HudArt::Medium, 11, second, 380), MenuKit::cream(.85f), {0, 0, 0, .6f});
}

// In the menu over what is being played.
bool App::daySide() {
    Day& d = program.day;
    if (!d.run || !d.goes || d.run->over()) return false;
    if (kit.side("SKIP THIS PART")) return dayNext(true), true;
    if (kit.side("STOP TODAY")) return d.goes = false, daySave(), false;
    return false;
}

// ---- its page

void App::todayPage() {
    Day& d = program.day;
    kit.beginList("today", MenuKit::kUnderSubtabs);
    std::optional<Order> opens;
    bool starts = false;
    const auto [habit, why] = mainHabit();
    kit.section("TODAY");
    kit.note(why.empty() ? "You say how long you have, and it plans the training. It gets personal from your matches and your results." : why + ". That gets the most time.");

    // the one that waits, also from before the program was closed
    if (!d.asked) {
        d.asked = true;
        std::string text, error;
        DayPlan p;
        if (!d.run && !test.on && readWholeFile(rootFolder() / L"plans" / L"now.session", text) && readPlan(p, text, error) && p.at < p.items.size() && p.date == dateOf(dayOf(wallNow()))) d.run = DayRun(p, p.at);
    }
    if (d.run && !d.run->over()) {
        const int press = kit.actions("You are at " + std::to_string(d.run->at() + 1) + " of " + std::to_string(d.run->plan().items.size()) + ": " + d.run->now().title, "", {"CONTINUE", "SKIP IT", "LEAVE IT"});
        if (press == 0) d.goes = true, kit.endList(), dayGo();
        if (press == 1) d.goes = true, kit.endList(), dayNext(true);
        if (press == 2) d.run.reset(), saveText(rootFolder() / L"plans" / L"now.session", "");
        if (press == 0 || press == 1) return;
    } else if (d.run && !d.run->plan().items.empty()) {
        kit.section("YOU FINISHED IT");
        for (const PlanItem& i : d.run->plan().items)
            if (i.kind != "break") kit.actions(i.title, i.result, {});
        if (kit.buttons({"DONE"}) == 0) d.run.reset();
    }

    const auto read = [this](DayPlan& p, const std::filesystem::path& f, std::string& e) {
        std::string text;
        if (!readWholeFile(f, text)) return e = "it could not be opened", false;
        if (!readPlan(p, text, e)) return false;
        dayNames(p);
        return true;
    };
    todayView.sessions.poll(rootFolder() / L"sessions", L".session", time, read);
    todayView.saved.poll(rootFolder() / L"plans", L".session", time, read);
    std::filesystem::path doomed;
    DayPlan chosen;
    constexpr const char* kFromMatches = "sightline-today.session";  // the one Sightline makes after each match
    const auto rows = [&](const trainer::Shelf<DayPlan>& all, bool mine, bool first = false) {
        for (const auto* item : all.items()) {
            if (item->name == "now.session" || (!mine && first != (item->name == kFromMatches))) continue;
            ImGui::PushID(item->name.c_str());
            if (!item->error.empty()) kit.note(item->name + " cannot be used. " + item->error);
            else {
                const int p = kit.actions(item->thing.title.empty() ? item->name : item->thing.title, plural(int(item->thing.items.size()), "part") + ", " + std::to_string(item->thing.minutes()) + " min", mine ? std::vector<const char*>{"START", "OPEN", "DELETE"} : std::vector<const char*>{"START", "OPEN"});
                if (!item->thing.advice.goal.empty()) kit.note(item->thing.advice.goal + ".");
                if (p == 0) chosen = item->thing;
                if (p == 1) d.plan = item->thing, todayView.open = -1;
                if (p == 2) doomed = item->file;
            }
            ImGui::PopID();
        }
    };
    const auto has = [&](bool first) { return std::any_of(todayView.sessions.items().begin(), todayView.sessions.items().end(), [&](const auto* i) { return (i->name == kFromMatches) == first; }); };
    if (has(true)) kit.section("FROM YOUR LAST MATCHES"), rows(todayView.sessions, false, true);

    findRows(opens);
    int each = settings.dayEach <= 5 ? 0 : settings.dayEach <= 10 ? 1 : settings.dayEach <= 15 ? 2 : 3;
    kit.slider("How Long I Have", settings.dayMinutes, 10, 240, 0, "The breaks come on top: five minutes after every hour.", nullptr, " min");
    if (kit.dropdown("Each Part", each, {"5 minutes", "10 minutes", "15 minutes", "20 minutes"})) settings.dayEach = float(5 + 5 * each);
    kit.onOff("I Play Ranked After It", settings.dayRanked, "The last part is an easy warm-up.");
    const int press = kit.buttons({d.plan.items.empty() ? "MAKE THE PLAN" : "ANOTHER PLAN", "START", "READY FOR RANKED?", "WARM-UP", "WEEKLY TEST"}, {"", "", "Two minutes, and it says how you shoot today next to your own normal.", "Ten minutes: your worst way in of one map, a little aim, and a short deathmatch. Do it before you open VALORANT, because this program closes next to it.", "The same twenty fights once a week: no guides and no second tries."}, d.plan.items.empty() ? 2u : 0u);
    if (press == 0) makeDay();
    if (press == 1) starts = true;
    if (press == 2) opens = Order{"ready", {}};
    if (press == 4) opens = Order{"weekly", {}};
    DayPlan warm;
    if (press == 3) warm = warmUp();

    if (test.on && d.plan.items.empty() && mineNow()) makeDay();
    if (!d.plan.items.empty()) {
        kit.section(("THE PLAN: " + std::to_string(d.plan.minutes()) + " MINUTES").c_str());
        int up = -1, gone = -1, swaps = -1;
        for (size_t k = 0; k < d.plan.items.size(); k++) {
            PlanItem& i = d.plan.items[k];
            ImGui::PushID(int(k));
            const bool isOpen = todayView.open == int(k);
            const int p = kit.actions(std::to_string(k + 1) + ".  " + i.title, std::to_string(i.amount) + (i.minutes ? " min" : " rounds") + (i.locked ? ", locked" : ""), {"SWAP", "REMOVE", isOpen ? "LESS" : "MORE"}, i.locked || i.kind == "break" ? 1u : 0u);
            if (!i.because.empty()) kit.note(i.because);
            if (p == 0) swaps = int(k);
            if (p == 1) gone = int(k);
            if (p == 2) todayView.open = isOpen ? -1 : int(k);
            if (isOpen) {
                kit.slider("Minutes", i.amount, 1, 60);
                const int q = kit.buttons({"EARLIER", i.locked ? "UNLOCK" : "LOCK", "PLAY ONLY THIS"}, {}, k == 0 ? 1u : 0u);
                if (q == 0) up = int(k);
                if (q == 1) i.locked = !i.locked;
                if (q == 2) opens = i.order();
            }
            ImGui::PopID();
        }
        if (up > 0) std::swap(d.plan.items[size_t(up)], d.plan.items[size_t(up) - 1]), todayView.open = up - 1;
        if (gone >= 0) d.plan.items.erase(d.plan.items.begin() + gone), todayView.open = -1;
        if (swaps >= 0) {
            // the best one that is not in it yet, of another kind if there is one
            auto all = dayChoices();
            PlanItem& i = d.plan.items[size_t(swaps)];
            std::erase_if(all, [&](const Choice& c) { return !(int(settings.dayParts) >> int(c.item.part) & 1) || std::any_of(d.plan.items.begin(), d.plan.items.end(), [&](const PlanItem& p) { return p.kind == c.item.kind && p.what == c.item.what; }); });
            std::shuffle(all.begin(), all.end(), std::mt19937(std::random_device{}()));
            std::stable_sort(all.begin(), all.end(), [&](const Choice& a, const Choice& b) { return a.need + (a.due ? 1.f : 0.f) - (a.item.part == i.part ? .5f : 0.f) > b.need + (b.due ? 1.f : 0.f) - (b.item.part == i.part ? .5f : 0.f); });
            if (!all.empty()) {
                const int amount = i.amount;
                i = all[size_t(std::random_device{}() % std::min<size_t>(all.size(), 5))].item;
                i.amount = amount, i.minutes = true;
            }
        }
        kit.text("Name to Keep It", todayView.name, sizeof todayView.name, "My hour");
        if (kit.buttons({"KEEP THIS PLAN"}) == 0) {
            DayPlan p = d.plan;
            p.title = todayView.name[0] ? todayView.name : "My plan";
            p.date.clear();
            saveText(rootFolder() / L"plans" / pathOf(fileNameFor(p.title) + ".session"), planText(p));
            todayView.saved.soon();
        }
    }

    kit.section("WHAT IT MAY HAVE");
    int parts = int(settings.dayParts);
    if (kit.buttons({todayView.parts ? "HIDE THE LIST" : "CHOOSE"}) == 0) todayView.parts = !todayView.parts;
    if (todayView.parts)
        for (size_t k = 0; k < kDayCount; k++) {
            bool on = parts >> k & 1;
            if (kit.onOff(kDayTitles[k], on)) parts ^= 1 << k;
        }
    settings.dayParts = float(parts);

    if (has(false)) kit.section("FROM SIGHTLINE"), rows(todayView.sessions, false);
    if (std::any_of(todayView.saved.items().begin(), todayView.saved.items().end(), [](const auto* i) { return i->name != "now.session"; })) kit.section("MY PLANS"), rows(todayView.saved, true);
    kit.endList();
    if (!doomed.empty()) {
        std::error_code e;
        std::filesystem::rename(doomed, std::filesystem::path(doomed).replace_extension(L".deleted"), e);
        todayView.saved.soon();
    }
    if (!warm.items.empty()) return dayStart(std::move(warm), 0);
    if (!chosen.items.empty()) return dayStart(std::move(chosen), 0);
    if (starts && !d.plan.items.empty()) return dayStart(d.plan, 0);
    if (opens) open(*opens);
}
