// The places of a map, for the program: the training modes, where to hold, the whole ways of real players, and the walls worth shooting through.
#include "app/app.h"
#include "trainer/hold_drill.h"
#include "trainer/modes.h"
#include "trainer/plan_drill.h"
#include "trainer/route_drill.h"
#include "trainer/senses.h"
#include "trainer/walls.h"
#include <algorithm>

using namespace trainer;
using namespace std::chrono_literals;

namespace {
    std::string plural(int n, const char* what) { return std::to_string(n) + ' ' + what + (n == 1 ? "" : "s"); }
    std::string percent(float part) { return std::to_string(int(std::lround(part * 100))) + "%"; }
}

std::vector<std::filesystem::path> App::drillFolders() const { return {drillsFolder(), options.exe.parent_path() / L"packs" / L"drills"}; }

PlanDrill::Team App::teamNow() { return {settings.realBots > 0 ? habitsNow() : nullptr, int(settings.botsRank), settings.botsArmor > 0, settings.botsShoot > 0}; }

// Every drill of this map, read once in the background. waits: now, because something needs it.
std::shared_ptr<const MapData> App::mapNow(bool waits) {
    PlaceGuide& p = place;
    if (!level.hasMap || level.isMenu || level.isBackdrop) return nullptr;
    if (!p.asked) {
        p.asked = true;
        p.reading = std::async(std::launch::async, [folders = drillFolders(), map = textOf(level.name)]() -> std::shared_ptr<const MapData> { return std::make_shared<MapData>(mapData(folders, map)); });
    }
    if (p.reading.valid() && (waits || p.reading.wait_for(0s) == std::future_status::ready)) {
        auto d = std::make_shared<MapData>(*p.reading.get());
        if (d->places.defenders.size() < 20 && !jett.places.defenders.empty()) d->places = jett.places;
        p.data = d;
    }
    return p.data;
}

// Once per frame: what is being looked for in the background.
void App::pollPlaces() {
    PlaceGuide& p = place;
    const auto data = mapNow(false);
    const auto w = waysNow();
    if (!data || !w) return;
    if (!p.ownAsked && ways.wait_for(0s) == std::future_status::ready && (jett.areas.any() || !jett.readsAreas)) {
        p.ownAsked = true;
        p.looking = std::async(std::launch::async, [data, w, &world = level.world(), areas = jett.areas, map = textOf(level.name)] {
            Holds h = holdsFrom(data->plans, world, w.get(), areas, data->places);
            h.map = map;
            return h;
        });
    }
    if (p.looking.valid() && p.looking.wait_for(0s) == std::future_status::ready) p.pro = p.looking.get(), p.hasPro = true;
    if (p.finder && p.finder->step(2)) {
        p.walls = p.finder->found();
        p.finder.reset();
        p.wallsDone = true;
        for (WallSpot& s : p.walls) {
            const std::string from = calloutAt(s.stand), to = calloutAt(s.enemy);
            s.title = (from.empty() ? std::string("Here") : from) + " to " + (to.empty() ? std::to_string(int(s.away / 100)) + " m away" : to);
        }
    }
}

// The ones of the file of the map, and then the ones of professionals.
const Holds* App::holdsOfFile(const std::string& map, std::string* error) {
    place.shelf.poll(rootFolder() / L"holds", L".holds", time, [](Holds& h, const std::filesystem::path& f, std::string& e) { return loadHolds(h, f, e); });
    for (const auto* item : place.shelf.items())
        if (item->name == map + ".holds") {
            if (error) *error = item->error;
            return item->error.empty() ? &item->thing : nullptr;
        }
    return nullptr;
}

const std::map<std::string, Known>& App::roundLevelsFor(const std::string& mode) {
    Guides::Worked& w = guides.levels["round/" + mode];
    const size_t n = past().lines().size() + 1;
    if (std::exchange(w.from, n) != n) w.levels = roundLevels(past(), mode);
    return w.levels;
}

bool App::startHold(const Order& o) {
    const auto tell = [&](const std::string& why) { return notify(why), false; };
    const std::string word = o.words.empty() ? "" : o.words[0], id = word.find('#') == word.npos ? "" : word.substr(word.find('#') + 1);
    const std::string file = textOf(level.name) + ".holds";
    std::vector<Hold> chosen;
    std::string error;
    place.shelf.soon();
    if (const Holds* h = holdsOfFile(textOf(level.name), &error))
        for (const Hold& q : h->all)
            if (!q.mineOnly() && (id.empty() ? q.side == "defense" : q.id == id)) chosen.push_back(q);
    if (!error.empty()) return tell("The places cannot be read. " + error);
    for (const Hold& q : place.pro.all)
        if (id.empty() ? q.side == "defense" : q.id == id) chosen.push_back(q);
    for (Hold& h : chosen)
        if (const auto feet = rest(level.world(), h.stand, 45, 100)) h.stand = *feet;
    if (chosen.empty()) return tell(id.empty() ? "There is no place to hold on this map yet." : "This place is not there any more.");
    const auto data = mapNow(true);
    std::map<std::string, Known> known;
    const auto& all = roundLevelsFor("hold");
    for (const Hold& h : chosen)
        if (const auto i = all.find("hold " + h.id + "@" + textOf(level.name)); i != all.end()) known[h.id] = i->second;
    const auto& who = chosen.front().side == "attack" ? data->places.defenders : data->places.attackers;
    startExercise(std::make_unique<HoldDrill>(std::move(chosen), file, level.world(), waysNow(), who.empty() ? data->places.defenders : who, teamNow(), std::move(known), fixedLevel()));
    return true;
}

// Holding an angle on this map: every place there is to hold on defense, with what I carry.
bool App::startAngles(bool sound) {
    const auto data = mapNow(true);
    std::vector<Hold> chosen;
    if (const Holds* h = holdsOfFile(textOf(level.name)))
        for (const Hold& q : h->all)
            if (!q.mineOnly() && q.side == "defense") chosen.push_back(q);
    for (const Hold& q : place.pro.all)
        if (q.side == "defense") chosen.push_back(q);
    for (Hold& h : chosen)
        if (const auto feet = rest(level.world(), h.stand, 45, 100)) h.stand = *feet;
    if (!data || chosen.empty()) return notify("The places to hold on this map are not worked out yet. Try again in a moment."), false;
    const auto& who = data->places.attackers;
    auto people = who.empty() ? data->places.defenders : who;
    if (sound) startExercise(std::make_unique<SoundDrill>(std::move(chosen), "", level.world(), waysNow(), std::move(people), teamNow(), std::map<std::string, Known>{}, fixedLevel(), HoldDrill::Sound));
    else startExercise(std::make_unique<HoldDrill>(std::move(chosen), "", level.world(), waysNow(), std::move(people), teamNow(), std::map<std::string, Known>{}, fixedLevel(), HoldDrill::Angles));
    return true;
}

bool App::startMode(const Order& o) {
    const std::string id = o.words.size() > 1 ? o.words[1] : o.words.empty() ? "" : o.words[0];
    const auto tell = [&](const std::string& why) { return notify(why), false; };
    if (id == "full-match") return startFull(o.words.size() > 2 ? o.words[2] : "");
    if (id == "preaim") return startPreaim(o.words.size() > 2 ? o.words[2] : "");
    if (id == "weak" || id == "at") return startWeak(o);
    const auto data = mapNow(true);
    if (!data) return tell("This is trained on a map.");
    if (id == "angle-trainer" || id == "think") {
        // the places of one drill as a way, and nobody in some of them
        std::vector<const DrillPlan*> all;
        for (const DrillPlan& p : data->plans)
            if (!p.defense && p.spots.size() >= 3) all.push_back(&p);
        const auto w = waysNow();
        if (all.empty() || !w) return tell("This map has no drill to clear yet. ADD THE PACK in the DRILLS of the main menu brings 470 of them.");
        for (int tries = 0; tries < 8; tries++) {
            Route r = routeFrom(*all[size_t(std::random_device{}()) % all.size()], level.world(), *w);
            std::string error;
            r.map = textOf(level.name);
            for (Angle& a : r.angles) a.chance = 55;
            if (r.angles.empty() || !settleRoute(r, level.world(), error)) continue;
            r.title = id == "think" ? "Think while you aim" : "Angle Trainer";
            if (id == "think") {
                for (Angle& a : r.angles)
                    if (a.callout.empty()) a.callout = calloutAt(a.enemy);
                return startExercise(std::make_unique<ThinkDrill>(std::move(r), level.world(), w, fixedLevel())), true;
            }
            startExercise(std::make_unique<RouteDrill>(std::move(r), "angle-trainer", level.world(), w, std::map<std::string, Known>{}, fixedLevel()));
            return true;
        }
        return tell("No way could be made from the drills of this map.");
    }
    if (id.starts_with("walls#")) {
        const size_t k = size_t(std::atoi(id.c_str() + 6));
        if (k >= place.walls.size()) return tell("Look for the walls of this map again.");
        startExercise(std::make_unique<WallDrill>(place.walls[k], id, level.world(), waysNow(), teamNow()));
        return true;
    }
    if (id == "eliminate-100") return open(Order{"aim", {id}}), true;
    if (id == "angle-holding" || id == "sound") return startAngles(id == "sound");
    const auto gradeOf = [&](const std::string& mode) {
        const auto& known = roundLevelsFor("training");
        const auto i = known.find(mode + "@" + textOf(level.name));
        return fixedLevel().value_or(i == known.end() ? Grade::Learn : i->second.level);
    };
    if (id == "quick-look") {
        if (data->places.defenders.size() < 4) return tell("This one needs the drills of this map. ADD THEM TO MINE in MY FILES brings them.");
        startExercise(std::make_unique<LookDrill>(data, level.world(), waysNow(), gradeOf(id)));
        return true;
    }
    if (id == "updraft") {
        const std::string file = textOf(level.name) + ".spots";
        std::error_code e;
        if (!std::filesystem::exists(rootFolder() / L"spots" / pathOf(file), e)) return tell("First find the boxes and ledges of this map: JETT, in the TRAIN of this map, looks for them.");
        return startSpots(Order{"spots", {file, "updraft"}});
    }
    if (id == "one-try") {
        // only once a day
        const int today = dayOf(wallNow());
        const auto& all = past().lines();
        for (size_t k = all.size(); k-- > 0 && all[k].day() == today;)
            if (past().is(all[k], "source", "one-try")) return tell("You had your try of today. The next one is tomorrow.");
    }
    const ModeInfo* m = modeNamed(id);
    if (!m) return tell("There is no mode called " + id + ".");
    if (data->plans.empty()) return tell("This mode needs the drills of this map. ADD THE PACK in the DRILLS of the main menu brings them.");
    if (m->jett && !isJett()) notify("This one is made for Jett. Choose her in the COLLECTION.");
    PlanDrill::Team team = teamNow();
    if (id == "weekly") team = {nullptr, 5, true, true};  // always the same people
    startExercise(std::make_unique<ModeDrill>(*m, data, team, thingOf(loadout[1].empty() ? "Classic" : loadout[1]), level.world(), waysNow()));
    return true;
}

// The whole way of a real player: he runs ahead when his match is here, and the spots of the map are on it.
void App::dressRoute(RouteDrill& drill) {
    const Route& r = drill.route();
    jett.shelf.poll(rootFolder() / L"spots", L".spots", time, [](Spots& s, const std::filesystem::path& f, std::string& e) { return loadSpots(s, f, e); });
    for (const auto* item : jett.shelf.items())
        if (item->name == textOf(level.name) + ".spots") drill.knows(item->thing.all);
    if (!r.ghost) return;
    auto m = std::make_shared<Match>();
    std::string error;
    if (!isId(r.ghost->match) || !loadMatch(*m, matchesFolder() / std::filesystem::path(r.ghost->match + ".match"), error)) return notify("He does not run ahead: his match is not in the folder \"matches\".");
    if (r.ghost->round >= 1 && size_t(r.ghost->round) <= m->rounds.size()) drill.runsAhead(m, r.ghost->round - 1, r.ghost->player - 1);
}

// ---- the page

void App::modeRows(const std::string& map, std::optional<Order>& opens) {
    const auto& known = roundLevelsFor("training");
    const auto row = [&](const char* id, const char* title) {
        ImGui::PushID(id);
        std::string detail;
        if (const auto k = known.find(std::string(id) + "@" + map); k != known.end()) detail = std::to_string(k->second.good) + " of " + std::to_string(k->second.tries) + " won";
        if (kit.actions(title, detail, {"PLAY"}) == 0) opens = Order{"training", {map, id}};
        ImGui::PopID();
    };
    kit.section("TRAINING MODES: ATTACK");
    row("angle-trainer", "Angle Trainer");
    for (const ModeInfo& m : modes())
        if (m.side == ModeInfo::Attack) row(m.id, m.title);
    kit.section("TRAINING MODES: DEFENSE");
    for (const ModeInfo& m : modes())
        if (m.side == ModeInfo::Defense) row(m.id, m.title);
    kit.section("TRAINING MODES: BOTH SIDES");
    for (const ModeInfo& m : modes())
        if (m.side == ModeInfo::Both) row(m.id, m.title);
}

void App::holdRows(const std::string& map, std::optional<Order>& opens) {
    const bool here = textOf(level.name) == map;
    std::string error;
    const Holds* file = holdsOfFile(map, &error);
    kit.section("PLACES TO HOLD");
    if (!error.empty()) kit.note(map + ".holds cannot be read. " + error);
    const auto& known = roundLevelsFor("hold");
    const auto rows = [&](const Holds& all, bool pro) {
        for (const Hold& h : all.all) {
            if (h.mineOnly()) continue;
            ImGui::PushID(h.id.c_str());
            std::string detail = (h.site.empty() ? "" : h.site + ", ") + (h.side == "attack" ? "after the plant" : "defense") + ", " + plural(int(h.watch.size()), "way") + " to be seen";
            if (const auto k = known.find("hold " + h.id + "@" + map); k != known.end()) detail += ", " + std::to_string(k->second.good) + " of " + std::to_string(k->second.tries) + " right";
            const int press = kit.actions(h.title.empty() ? "Place " + h.id : h.title, detail, {"PLAY"});
            ImGui::PopID();
            std::string why = h.why;
            if (!pro && h.used[0]) why += (why.empty() ? "" : " ") + std::string("Held ") + std::to_string(h.used[0]) + " times by " + plural(h.used[1], "good player") + ".";
            if (!pro && h.used[0] >= 20) why += " First kill in " + percent(float(h.ended[0]) / float(h.used[0])) + ", died first in " + percent(float(h.ended[1]) / float(h.used[0])) + ".";
            if (h.mine) why += " You held it " + std::to_string((*h.mine)[0]) + " times: first kill " + std::to_string((*h.mine)[1]) + ", died first " + std::to_string((*h.mine)[2]) + ".";
            if (!why.empty()) kit.note(why);
            if (press == 0) opens = Order{"hold", {map + ".holds#" + h.id}};
        }
    };
    if (file) {
        // mine first: where I stand and good players do not, and where they stand near it
        for (const Hold& h : file->all) {
            if (!h.mineOnly() || !h.mine) continue;
            const Hold* instead = nullptr;
            float least = 1e9f;
            for (const Holds* all : std::initializer_list<const Holds*>{file, here ? &place.pro : nullptr})
                if (all)
                    for (const Hold& q : all->all)
                        if (!q.mineOnly() && q.side == h.side)
                            if (const float d = flatDistance(q.stand, h.stand) + (q.site == h.site ? 0.f : 3000.f); d < least) least = d, instead = &q;
            kit.note("You held " + (h.title.empty() ? std::string("this place") : h.title) + " " + std::to_string((*h.mine)[0]) + " times and died first in " + std::to_string((*h.mine)[2]) + "." + (instead ? " Good players stand in " + (instead->title.empty() ? instead->id : instead->title) + " instead." : ""));
        }
        rows(*file, false);
    }
    if (here && place.hasPro) rows(place.pro, true);
    else if (here) kit.note(mapNow(false) ? "Working out how many places can see each one." : "Reading the drills of this map.");
    if (!here && !file) kit.note("Open this map to see where professionals stand on it.");
    if ((file && !file->all.empty()) || (here && !place.pro.all.empty()))
        if (kit.buttons({"PLAY ALL OF THE DEFENSE"}) == 0) opens = Order{"hold", {map + ".holds"}};
}

void App::attackRows(const std::string& map, std::optional<Order>& opens) {
    kit.section("ATTACK ROUTES: THE WHOLE WAY TO THE SITE");
    std::vector<const trainer::Shelf<Route>::Item*> all;
    for (const auto* item : guides.routes.items())
        if (item->error.empty() && item->thing.map == map && item->thing.attack) all.push_back(item);
    std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) { return a->thing.alone.value_or(false) > b->thing.alone.value_or(false); });
    for (const auto* item : all) {
        const Route& r = item->thing;
        ImGui::PushID(item->name.c_str());
        std::string detail = (r.site.empty() ? "" : "site " + r.site + ", ") + plural(int(r.angles.size()), "angle") + (r.alone.value_or(false) ? ", alone" : "");
        if (r.used) detail += ", taken " + std::to_string((*r.used)[0]) + " times";
        if (kit.actions(r.title, detail, {"PLAY"}) == 0) opens = Order{"route", {item->name}};
        ImGui::PopID();
    }
    if (all.empty()) kit.note("None yet: they come from matches of Immortal players, through Sightline. Until then, the routes above and the spots of Jett are the ways in.");
}

void App::wallRows(const std::string& map, std::optional<Order>& opens) {
    if (textOf(level.name) != map) return;
    PlaceGuide& p = place;
    kit.section("THROUGH WALLS");
    const auto data = mapNow(false);
    if (p.finder) kit.note("Trying every wall between the places where people stand: " + percent(p.finder->part()));
    else if (!p.wallsDone) {
        kit.note("Where a bullet of a Vandal still does at least 40% of its damage to somebody behind a wall.");
        if (kit.buttons({"LOOK FOR THEM"}, {}, data && bots.crosses ? 0u : 1u) == 0) {
            std::vector<Vec3> mine = data->places.attackers;
            mine.insert(mine.end(), data->places.defenders.begin(), data->places.defenders.end());
            p.finder = std::make_unique<WallFinder>(level.world(), mine, data->places.defenders, [this](const World& w, const Vec3& from, const Vec3& dir, float range) { return bots.crosses(w, from, dir, range, BotGun::Vandal); });
        }
    } else if (p.walls.empty()) kit.note("None on this map.");
    for (size_t k = 0; k < p.walls.size(); k++) {
        const WallSpot& s = p.walls[k];
        ImGui::PushID(int(k) + 7000);
        if (kit.actions(s.title, percent(s.left) + " gets through, " + std::to_string(int(s.away / 100)) + " m", {"PLAY"}) == 0) opens = Order{"training", {map, "walls#" + std::to_string(k)}};
        ImGui::PopID();
    }
}
