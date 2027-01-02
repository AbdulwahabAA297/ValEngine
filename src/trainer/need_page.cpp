// What my own matches say that I need, and preaiming every part of every map with its levels, for the program.
#include "app/app.h"
#include "trainer/content.h"
#include "trainer/hold_drill.h"
#include "trainer/match_play.h"
#include "trainer/route_drill.h"
#include "trainer/situation.h"
#include <algorithm>

using namespace trainer;
using namespace std::chrono_literals;

namespace {
    constexpr size_t kMatches = 40;  // the newest ones that are read
    std::string plural(int n, const char* what) { return std::to_string(n) + ' ' + what + (n == 1 ? "" : "s"); }
    std::string whole(float x) { return std::to_string(int(std::lround(x))); }
    std::string round1(float x) { return std::to_string(int(x)) + "." + std::to_string(int(std::lround(x * 10)) % 10); }
}

// The maps that are here, the ranked ones first.
std::vector<std::string> App::mapsNow() const {
    std::vector<std::string> r;
    std::error_code e;
    const auto add = [&](const std::string& map) {
        if (std::find(r.begin(), r.end(), map) == r.end() && std::filesystem::exists(dataFolder / pathOf(map + ".map"), e)) r.push_back(map);
    };
    for (const std::string& map : content().pool) add(map);
    for (const auto& [file, title] : gameMaps()) add(textOf(file));
    return r;
}

// Once per frame: my matches are read again when there is a new one.
const Mine* App::mineNow() {
    Day& d = program.day;
    matchList.poll(matchesFolder(), time);
    if (matchList.looked() && (!d.mine.valid() || d.mine.wait_for(0s) == std::future_status::ready)) {
        std::vector<std::filesystem::path> of;
        for (const auto& row : matchList.rows())
            if (!row.head.agent.empty() && row.head.whole && of.size() < kMatches) of.push_back(row.file);
        if (!d.mine.valid() || of != d.of) {
            d.of = of;
            std::vector<std::string> maps;
            for (const auto& [file, title] : gameMaps()) maps.push_back(textOf(file));
            d.before = d.mine;
            d.mine = std::async(std::launch::async, [of, data = dataFolder, drills = drillFolders(), maps] { return readMine(of, data, drills, maps); }).share();
        }
    }
    if (d.mine.valid() && d.mine.wait_for(0s) == std::future_status::ready) return d.mine.get().get();
    return d.before.valid() ? d.before.get().get() : nullptr;
}

const std::vector<PreaimRound>& App::preaimNow() {
    const size_t n = past().lines().size() + 1;
    if (std::exchange(need.roundsFrom, n) != n) need.rounds = preaimRounds(past());
    return need.rounds;
}

// "training <Map> preaim c-main", at the level I have there.
bool App::startPreaim(const std::string& id) {
    const auto w = waysNow();
    const std::string map = textOf(level.name);
    for (const Entry& e : entriesOf(drillFolders(), map)) {
        if (e.id() != id && !(id.empty() && !e.files[0].empty())) continue;
        const PreaimLevel now = preaimLevel(e, preaimNow());
        auto r = w ? preaimRoute(e, stageAt(e, now.level), level.world(), *w) : std::nullopt;
        std::string error;
        if (!r) return notify("This way in has no places to preaim."), false;
        r->map = map;
        if (!settleRoute(*r, level.world(), error)) return notify("This way in cannot be played. " + error), false;
        r->title = "Preaim " + e.title + ", level " + std::to_string(now.level);
        startExercise(std::make_unique<RouteDrill>(std::move(*r), e.source(stageAt(e, now.level)), level.world(), w, std::map<std::string, Known>{}, gradeAt(now.level)));
        need.preaim = MyNeed::Preaim{e, now.level, now.times};
        return true;
    }
    return notify("There is no way in called " + id + " on this map."), false;
}

// The weak place of this map that is the nearest to it.
const Weak* App::weakNear(const std::string& map, bool attack, const Vec3& at) {
    const Mine* mine = mineNow();
    const Weak* best = nullptr;
    float least = 2500;
    if (mine)
        for (const Weak& w : mine->weak)
            if (w.map == map && w.attack == attack)
                if (const float d = flatDistance(w.at, at); d < least) least = d, best = &w;
    return best;
}

// "training <Map> weak route|hold attack|defense x y": what killed me there. And "at preaim|hold x y z", a place somebody pointed at.
bool App::startWeak(const Order& o) {
    const auto tell = [&](const std::string& why) { return notify(why), false; };
    const auto number = [&](size_t i) { return i < o.words.size() ? float(std::atof(o.words[i].c_str())) : 0.f; };
    const std::string map = textOf(level.name);
    const auto data = mapNow(true);
    const bool isPlace = o.words[1] == "at";
    const std::string what = o.words.size() > 2 ? o.words[2] : "";
    if (isPlace) {
        const auto feet = rest(level.world(), {number(3), number(4), number(5)}, 60, 200);
        if (!feet) return tell("Nobody can stand in that place.");
        if (what == "preaim") {
            // the way in whose places are the nearest to it
            std::string best;
            float least = 1e9f;
            for (const Entry& e : entriesOf(drillFolders(), map)) {
                DrillPlan p;
                if (e.files[0].empty() || !loadPlan(p, e.files[0][0])) continue;
                for (const DrillSpot& s : p.spots)
                    if (const float d = flatDistance(s.looksFrom(), *feet); d < least) least = d, best = e.id();
            }
            return best.empty() ? tell("This map has no ways in to preaim yet.") : startPreaim(best);
        }
        Hold h;
        h.id = "pointed";
        h.title = calloutAt(*feet).empty() ? "The place you chose" : "Hold " + calloutAt(*feet);
        h.stand = *feet;
        h.side = o.words.size() > 7 ? o.words[7] : "defense";
        for (const Hold& q : place.pro.all)
            if (flatDistance(q.stand, *feet) < 500 && std::fabs(q.stand.z - feet->z) < 150 && h.watch.empty()) h.watch = q.watch, h.yaw = q.yaw;
        if (h.watch.empty() && data)
            for (const Vec3& p : data->places.attackers)
                if (h.watch.size() < 5 && level.world().sees(*feet + Vec3{0, 0, 175}, p + Vec3{0, 0, 155}) && std::none_of(h.watch.begin(), h.watch.end(), [&](const Vec3& q) { return flatDistance(q, p) < 300; })) h.watch.push_back(p);
        if (h.watch.empty()) return tell("Nobody can be seen from that place.");
        if (o.words.size() > 6) h.yaw = number(6);
        else h.yaw = yawTo(h.stand, h.watch[0]) / kDegree;
        startExercise(std::make_unique<HoldDrill>(std::vector<Hold>{h}, map + ".holds", level.world(), waysNow(), data ? data->places.attackers : std::vector<Vec3>{}, teamNow(), std::map<std::string, Known>{}, fixedLevel()));
        return true;
    }
    const bool attack = o.words.size() > 3 && o.words[3] == "attack";
    if (!program.day.mine.valid()) mineNow();
    if (program.day.mine.valid()) program.day.mine.wait();
    const Weak* w = weakNear(map, attack, {number(4), number(5), 0});
    if (!w) return tell("There is nothing of yours near that place any more.");
    const std::string name = calloutAt(w->at);
    if (what == "hold") {
        Hold h = holdOf(*w);
        if (const auto feet = rest(level.world(), h.stand, 60, 120)) h.stand = *feet;
        if (!name.empty()) h.title = "Hold " + name + ", where you die";
        startExercise(std::make_unique<HoldDrill>(std::vector<Hold>{h}, map + ".holds", level.world(), waysNow(), data ? data->places.attackers : std::vector<Vec3>{}, teamNow(), std::map<std::string, Known>{}, fixedLevel()));
        return true;
    }
    Route r = routeOf(*w);
    r.title = name.empty() ? "The angles you died to" : "The angles you died to, " + name;
    std::string error;
    for (Angle& a : r.angles) a.callout = calloutAt(a.enemy);
    std::erase_if(r.angles, [&](Angle& a) {
        const auto me = rest(level.world(), a.stand, 60, 150), him = rest(level.world(), a.enemy, 60, 150);
        if (!me || !him) return true;
        a.stand = *me, a.enemy = *him;
        return false;
    });
    if (r.angles.empty() || !settleRoute(r, level.world(), error)) return tell("This one cannot be played as a route. " + error);
    startExercise(std::make_unique<RouteDrill>(std::move(r), "my-deaths-" + fileNameFor(map + (attack ? "-attack-" : "-defense-") + (name.empty() ? w->site : name)), level.world(), waysNow(), levelsFor("angle", "my-deaths-" + fileNameFor(map + (attack ? "-attack-" : "-defense-") + (name.empty() ? w->site : name)), "angle"), fixedLevel()));
    return true;
}

// After a round of preaiming: its score, and the next level when it is time.
void App::pollPreaim() {
    MyNeed& n = need;
    const auto* x = dynamic_cast<const RouteDrill*>(exercise());
    if (!n.preaim) return;
    if (!x || x->source != n.preaim->entry.source(stageAt(n.preaim->entry, n.preaim->level))) return n.preaim.reset(), void();
    if (!training.ended) return;
    const PreaimLevel now = preaimLevel(n.preaim->entry, preaimNow());
    if (now.times != n.preaim->times) {
        n.preaim->times = now.times;
        n.preaim->told = now;
        n.preaim->toldAt = time;
        if (now.level > n.preaim->level) say(HudArt::MapEntered);
    }
    // the next one is another route, or the same without the marks
    if (now.level > n.preaim->level && time - training.endedAt > 2.2) open(Order{"training", {textOf(level.name), "preaim", n.preaim->entry.id()}});
}

void App::drawPreaim() {
    if (!need.preaim || !need.preaim->told || !training.ended) return;
    const PreaimLevel& p = *need.preaim->told;
    HudArt& art = gameHud.art;
    const bool up = p.level > need.preaim->level;
    const float wants = PreaimLevel::needs(need.preaim->level);
    const std::string score = whole(p.last), text = up ? "LEVEL " + std::to_string(p.level) : p.level >= PreaimLevel::kTop ? "The top level" : p.last >= wants ? "Good. One more like this and it is level " + std::to_string(p.level + 1) : "Level " + std::to_string(p.level) + " needs " + whole(wants) + ", two times in a row";
    std::string height;
    if (std::fabs(p.heightDeg) >= .7f) height = p.heightDeg < 0 ? "Your crosshair is usually too low" : "Your crosshair is usually too high";
    const float wide = std::max(420.f, art.measure(HudArt::Medium, 14, text).x + 170), x = art.width() / 2 - wide / 2, y = 636;
    art.rect({x, y}, {wide, 104}, MenuKit::dark(.75f));
    art.rect({x, y}, {4, 104}, p.last >= wants ? MenuKit::green() : MenuKit::cream(.5f));
    art.text(HudArt::Title, 40, {x + 24, y + 24}, score, p.last >= wants ? MenuKit::green() : MenuKit::cream());
    art.text(HudArt::Medium, 14, {x + 130, y + (height.empty() ? 40.f : 26.f)}, text, MenuKit::cream());
    if (!height.empty()) art.text(HudArt::Medium, 12, {x + 130, y + 58}, height, MenuKit::cream(.7f));
}

// ---- the pages

// The ways in of one map, the one with the lowest level first.
void App::preaimRows(const std::string& map, std::optional<Order>& opens) {
    const Mine* mine = mineNow();
    const auto& rounds = preaimNow();
    const std::vector<Entry>* entries = nullptr;
    if (mine)
        if (const auto i = mine->entries.find(map); i != mine->entries.end()) entries = &i->second;
    if (!entries) return kit.note("Reading the drills of this map.");
    if (entries->empty()) return kit.note("No ways in yet. ADD THEM TO MINE in MY FILES brings 470 drills, and the ways in come from them.");
    std::vector<std::pair<PreaimLevel, const Entry*>> all;
    for (const Entry& e : *entries) all.push_back({preaimLevel(e, rounds), &e});
    std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first.level != b.first.level ? a.first.level < b.first.level : a.first.times > b.first.times; });
    for (const auto& [l, e] : all) {
        ImGui::PushID(e->title.c_str());
        std::string detail = "level " + std::to_string(l.level) + " of 10";
        if (l.times) detail += ", last " + whole(l.last) + ", best " + whole(l.best) + ", " + plural(l.times, "time");
        if (l.times && std::fabs(l.heightDeg) >= .7f) detail += l.heightDeg < 0 ? ", too low" : ", too high";
        if (kit.actions(e->title, detail, {"PLAY"}) == 0) opens = Order{"training", {map, "preaim", e->id()}};
        ImGui::PopID();
    }
}

void App::preaimPage() {
    kit.beginList("preaim", MenuKit::kUnderSubtabs);
    std::optional<Order> opens;
    const Mine* mine = mineNow();
    const auto& rounds = preaimNow();
    const auto maps = mapsNow();
    std::vector<std::pair<std::string, float>> levels;
    int ways_ = 0, done = 0;
    float sum = 0;
    size_t ranked = 0;
    for (const std::string& map : maps) {
        std::vector<PreaimLevel> l;
        if (mine)
            if (const auto i = mine->entries.find(map); i != mine->entries.end())
                for (const Entry& e : i->second) l.push_back(preaimLevel(e, rounds)), ways_++, done += l.back().level >= PreaimLevel::kTop;
        levels.push_back({map, mapLevel(l)});
        if (std::find(content().pool.begin(), content().pool.end(), map) != content().pool.end()) sum += levels.back().second, ranked++;
    }
    kit.section("YOUR PREAIMING");
    kit.note("Level " + round1(ranked ? sum / float(ranked) : 0) + " of 10 on the ranked maps. " + std::to_string(done) + " of " + plural(ways_, "way") + " in at the top.");
    kit.note("Every way into every site starts at level 0. What counts is where your crosshair was before each angle opened. Two good rounds in a row go up one level, and it gets harder: fewer marks, more places, and then the corners nobody expects.");
    for (size_t k = 0; k < levels.size(); k++) {
        const auto& [map, l] = levels[k];
        if (k == 0 && ranked) kit.section("RANKED MAPS NOW");
        if (k == ranked) kit.section("THE OTHER MAPS");
        ImGui::PushID(map.c_str());
        int times = 0;
        if (mine)
            if (const auto i = mine->entries.find(map); i != mine->entries.end())
                for (const Entry& e : i->second) times += preaimLevel(e, rounds).times;
        const bool is = need.map == map;
        const int press = kit.actions(mapTitle(pathOf(map).wstring()), "level " + round1(l) + (times ? ", " + plural(times, "round") : ""), {"PLAY", is ? "LESS" : "WAYS IN"});
        if (press == 1) need.map = is ? "" : map;
        if (press == 0 && mine) {
            // the one that needs it the most
            const Entry* worst = nullptr;
            int least = 99;
            const auto i = mine->entries.find(map);
            if (i != mine->entries.end())
                for (const Entry& e : i->second)
                    if (const int n = preaimLevel(e, rounds).level; n < least) least = n, worst = &e;
            if (worst) opens = Order{"training", {map, "preaim", worst->id()}};
        }
        if (is) preaimRows(map, opens);
        ImGui::PopID();
    }
    kit.endList();
    if (opens) open(*opens);
}

std::string App::weakTitle(const Mine& mine, const Weak& w) const {
    const std::string name = mine.placeOf(w.map, w.at);
    return mapTitle(pathOf(w.map).wstring()) + ", " + (w.attack ? "attack" : "defense") + ": " + (!name.empty() ? name : !w.site.empty() ? "near " + w.site : "one place");
}

// What to train for each habit of my matches.
Order App::cureOf(const std::string& habit) const {
    const auto maps = mapsNow();
    const std::string map = level.hasMap && !level.isMenu && !level.isBackdrop ? textOf(level.name) : maps.empty() ? "Ascent" : maps[0];
    if (habit == "shot_moving" || habit == "clicked_early" || habit == "crouching" || habit == "long_spray") return {"training", {map, "duels"}};
    if (habit == "did_not_clear" || habit == "open_to_two" || habit == "skipped_angle") return {"training", {map, "angle-trainer"}};
    if (habit == "same_peek_twice") return {"training", {map, "repeek"}};
    if (habit == "dash_unused") return {"lesson", {"jett-peek-dash-out", "practice"}};
    if (habit == "stood_too_long") return {"training", {map, "angle-holding"}};
    if (habit == "slow_first_bullet") return {"aim", {"set"}};
    return {"training", {map, "preaim", ""}};
}

void App::needPage() {
    kit.beginList("need", MenuKit::kUnderSubtabs);
    std::optional<Order> opens;
    const Mine* mine = mineNow();
    if (!mine) {
        kit.section("WHAT YOU NEED");
        kit.note("Reading your matches.");
        return kit.endList();
    }
    if (!mine->all.matches) {
        kit.section("WHAT YOU NEED");
        kit.note("This page says what costs you the most, from your own matches. There are none yet in the folder \"matches\". Sightline puts them there.");
        return kit.endList();
    }
    kit.section("WHAT GOES WRONG");
    kit.note("From your newest " + std::to_string(mine->all.matches) + (mine->all.matches == 1 ? " match" : " matches") + ", in the fights you lost.");
    bool any = false;
    for (const MyHabit& h : mine->habits) {
        if (!h.times) continue;
        any = true;
        ImGui::PushID(h.id.c_str());
        if (kit.actions(h.text, std::to_string(h.times) + " of " + std::to_string(h.of), {"TRAIN IT"}) == 0) opens = cureOf(h.id);
        ImGui::PopID();
    }
    if (!any) kit.note("Nothing stands out yet.");
    kit.section("YOUR MAPS");
    std::vector<std::pair<float, std::string>> sides;
    for (const auto& [map, two] : mine->all.rounds)
        for (int s = 0; s < 2; s++) {
            const SideRounds& r = two[size_t(s)];
            if (r.played >= 3) sides.push_back({float(r.lost) / float(r.played), map + (s ? "+" : "-")});
        }
    std::stable_sort(sides.rbegin(), sides.rend());
    if (sides.empty()) kit.note("A side of a map comes in here after three rounds.");
    for (const auto& [share, key] : sides) {
        const std::string map = key.substr(0, key.size() - 1);
        const bool attack = key.back() == '+';
        const SideRounds& r = mine->all.rounds.at(map)[attack];
        ImGui::PushID(key.c_str());
        // the site where it goes worst
        std::string worst;
        float most = 0;
        if (const auto i = mine->all.sites.find(map); i != mine->all.sites.end())
            for (int k = 0; k < 3; k++)
                if (const SideRounds& q = i->second[attack][size_t(k)]; q.played >= 3 && float(q.lost) / float(q.played) > most) most = float(q.lost) / float(q.played), worst = std::string(1, char('A' + k)) + ": " + std::to_string(q.lost) + " of " + std::to_string(q.played);
        const int press = kit.actions(mapTitle(pathOf(map).wstring()) + (attack ? ", attack" : ", defense"), "lost " + std::to_string(r.lost) + " of " + std::to_string(r.played) + ", died in " + std::to_string(r.died) + (worst.empty() ? "" : ", worst " + worst), {"PREAIM", attack ? "ENTRY" : "HOLD", "MATCH"});
        if (press == 0) opens = Order{"training", {map, "preaim", ""}};
        if (press == 1) opens = Order{"training", {map, attack ? "entry" : "angle-holding"}};
        if (press == 2) opens = Order{"training", {map, "full-match"}};
        ImGui::PopID();
    }
    kit.section("WHERE YOU DIE THE MOST");
    kit.note(mine->weak.empty() ? "No death of yours in these matches yet." : "PREAIM walks you through the angles you died to. HOLD puts you back there with enemies who come from where they came. REPLAY IT is the last one of those fights again, and you play it.");
    int shown = 0;
    for (const Weak& w : mine->weak) {
        if (shown >= 15 || (w.deaths.size() < 2 && shown >= 6)) break;
        shown++;
        ImGui::PushID(shown);
        const MyDeath& last = *w.deaths.front();
        const std::string side = w.attack ? "attack" : "defense", x = whole(w.at.x), y = whole(w.at.y);
        std::vector<const char*> does{"PREAIM", "HOLD", "REPLAY IT", "WATCH"};
        if (!sightlineFile().empty()) does.push_back("SIGHTLINE");
        const int press = kit.actions(weakTitle(*mine, w), plural(int(w.deaths.size()), "death") + ", " + std::to_string(w.lost) + " lost", does);
        ImGui::PopID();
        std::string why;
        const auto add = [&](int n, const char* what) { if (n * 3 >= int(w.deaths.size()) && n) why += (why.empty() ? "" : ", ") + std::string(what) + " in " + std::to_string(n); };
        add(w.low, "crosshair too low");
        add(w.high, "crosshair too high");
        add(w.wide, "crosshair beside him");
        add(w.behind, "looking another way");
        add(w.moving, "shooting while moving");
        if (!why.empty()) kit.note(char(std::toupper(why[0])) + why.substr(1) + ".");
        if (press == 0) opens = Order{"training", {w.map, "weak", "route", side, x, y}};
        if (press == 1) opens = Order{"training", {w.map, "weak", "hold", side, x, y}};
        if (press == 2) opens = Order{"situation", {last.match + ".match#at-" + std::to_string(last.round) + "-" + std::to_string(int(last.ms))}};
        if (press == 3) opens = Order{"match", {last.match + ".match", std::to_string(last.round), std::to_string(int(std::max(0., last.ms - 5000)))}};
        if (press == 4) seeInSightline(last.match, last.round, last.ms);
    }
    if (!mine->bad.empty()) kit.note("Could not be read: " + std::to_string(mine->bad.size()) + (mine->bad.size() == 1 ? " match" : " matches") + ".");
    kit.endList();
    if (opens) open(*opens);
}
