// The dash and smoke trainer on the screen: where the dash will land and who sees you there, where the smoke will go and what it hides, the list of the spots
// of a map and finding new ones.
#include "app/app.h"
#include "trainer/jett_room.h"
#include "trainer/room.h"
#include "trainer/spot_drill.h"
#include <algorithm>
#include <cmath>

using namespace trainer;

namespace {
    std::string placesText(int n) { return n == 0 ? "nobody can see you there" : n == 1 ? "1 place can see you there" : std::to_string(n) + " places can see you there"; }
}

std::filesystem::path App::spotsFile() const { return rootFolder() / L"spots" / (level.name + L".spots"); }

bool App::isJett() const { return abilities && std::string(abilities->file()) == "Jett.abilities"; }

// The names of the places, read from the game once; and where people stand, from every drill there is of this map.
void App::pollAreas() {
    JettGuide& j = jett;
    if (!level.hasMap || level.isBackdrop || level.isMenu) return;
    if (!j.asked) {
        j.asked = true;
        const auto file = std::filesystem::path(level.file).replace_extension(L".areas");
        std::error_code e;
        if (!j.areas.load(file) && !std::filesystem::exists(file, e) && !test.on) j.readsAreas = areasReader.init({"areas", textOf(level.name), textOf(file)});
        const std::vector<std::filesystem::path> folders{drillsFolder(), options.exe.parent_path() / L"packs" / L"drills"};
        j.reading = std::async(std::launch::async, [folders, map = textOf(level.name)] { return placesFrom(folders, map); });
    }
    if (j.readsAreas && areasReader.check() != 0) {
        j.readsAreas = false;
        j.areas.load(std::filesystem::path(level.file).replace_extension(L".areas"));
    }
    using namespace std::chrono_literals;
    if (j.reading.valid() && j.reading.wait_for(0s) == std::future_status::ready) j.places = j.reading.get(), j.known = true;
    if (j.known && j.places.defenders.size() < 20 && ways.valid() && ways.wait_for(0s) == std::future_status::ready && !std::exchange(j.spread, true)) {
        j.places.defenders = spreadOver(*ways.get(), 700);
        if (j.places.attackers.size() < 20) j.places.attackers = j.places.defenders;
    }
}

std::string App::calloutAt(const Vec3& feet) const { return jett.areas.nameAt(feet); }

// Once per step: what was just done, to keep it with one key, and what the drill of a spot needs.
void App::followJett() {
    JettGuide& j = jett;
    if (!usesAbilities()) return;
    auto* spot = dynamic_cast<SpotDrill*>(drill.get());
    if (spot) spot->clouds(abilities->clouds);
    JettGuide::Done& d = j.done;
    const float speed = horizontalSpeed(player);
    for (const Thrown& t : abilities->thrown)
        if (t.id > d.lastSmoke) {
            d.lastSmoke = t.id;
            if (time - d.at > 4) d = {.lastSmoke = t.id};
            if (d.smokes.empty()) d.stand = player.pos, d.yaw = yaw, d.pitch = pitch, d.at = time;
            d.waiting++;
        }
    for (const SmokeCloud& c : abilities->clouds)
        if (c.id > d.lastCloud) d.lastCloud = c.id, d.smokes.push_back(c.center);
    if (speed > 850 && !d.dashing) {
        if (time - d.at > 4 && d.smokes.empty()) d = {.lastSmoke = d.lastSmoke, .lastCloud = d.lastCloud};
        if (!d.at || time - d.at > 4) d.stand = previousPlayer.pos, d.yaw = yaw, d.pitch = pitch;
        d.dashing = true;
        d.at = time;
    }
    if (d.dashing && speed < 850 && player.onGround) d.dashing = false, d.land = player.pos;
    d.up |= player.vel.z > 760;
}

// F10: what was just done becomes a spot. In the drill of one, it takes its place.
void App::keepSpot() {
    JettGuide& j = jett;
    JettGuide::Done& d = j.done;
    if (!level.hasMap || (!d.land && d.smokes.empty())) return notify("First do it: throw the smoke, or dash, or both. Then press F10 to keep it.");
    Spots all;
    std::string error;
    all.map = textOf(level.name);
    loadSpots(all, spotsFile(), error);
    const auto* drillOf = dynamic_cast<const SpotDrill*>(drill.get());
    Spot s;
    if (drillOf) s = drillOf->spot();
    else s.id = all.freshId(), s.source = "me";
    s.stand = d.stand;
    s.yaw = d.yaw / kDegree;
    s.pitch = d.pitch / kDegree;
    s.smokes = d.smokes;
    if (s.smokes.size() > 2) s.smokes.resize(2);
    s.dash = d.land;
    s.updraft = d.up;
    s.clear = toClear(level.world(), d.land.value_or(d.stand), j.places.against(s.side == "attack"));
    if (!drillOf) {
        s.from = calloutAt(*s.stand);
        s.to = d.land ? calloutAt(*d.land) : std::string();
        s.title = s.from.empty() || s.to.empty() ? "My spot " + std::to_string(all.all.size() + 1) : s.from + " to " + s.to;
        all.all.push_back(s);
    } else if (const auto at = std::find_if(all.all.begin(), all.all.end(), [&](const Spot& q) { return q.id == s.id; }); at != all.all.end()) *at = s;
    d = {.lastSmoke = d.lastSmoke, .lastCloud = d.lastCloud};
    if (!saveText(spotsFile(), spotsText(all))) return notify("It could not be saved in the folder \"spots\".");
    j.shelf.soon();
    notify(drillOf ? "Moved: this is the place of the spot now." : "Kept: " + s.title + ". It is in TRAIN, DASH AND SMOKE.");
}

// Where a dash would take one now, with the keys being held, and where a smoke would go.
void App::drawJettGuide() {
    JettGuide& j = jett;
    const auto* spot = dynamic_cast<const SpotDrill*>(drill.get());
    const bool helps = spot ? settings.help == 0 && spot->levelNow() == Grade::Learn : settings.help == 0;
    const bool dashes = helps && (spot ? spot->spot().dash.has_value() && !spot->landed() : settings.dashGuide > 0), smokes = helps && (spot ? !spot->spot().smokes.empty() && !spot->landed() : settings.smokeGuide > 0);
    if (!isJett() || life <= 0 || editor || watch || rhythm || (!dashes && !smokes)) return;
    HudArt& art = gameHud.art;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float unit = art.unit();
    const std::vector<Vec3>& places = j.places.against(!drill || drill->attacks());
    const auto line = [&](const std::vector<Vec3>& path, float up, const HudColor& color) {
        for (size_t k = 1; k < path.size(); k++) {
            ImVec2 a, b;
            if (project(path[k - 1] + Vec3{0, 0, up}, a) && project(path[k] + Vec3{0, 0, up}, b)) dl->AddLine(a, b, color.packed(), 2 * unit);
        }
    };
    // running it ahead takes a part of a millisecond: 30 times a second is enough
    const bool looks = time - j.planned > 1. / 30;
    if (looks) {
        j.planned = time;
        Command c;
        c.yaw = yaw;
        c.pitch = pitch;
        c.forward = float(valid[ActForward]) - float(valid[ActBack]);
        c.side = float(valid[ActRight]) - float(valid[ActLeft]);
        MovementSettings mov = settings.mov;
        mov.weaponFactor = weapon.ready() ? weapon.speed() : mov.weaponFactor;
        if (dashes) {
            j.dash = j.plan.dash(level.world(), player, c, mov);
            if (!places.empty()) j.seen = exposure(level.world(), j.dash.land, places, level.world().veils).angles;
        }
        if (smokes) j.smoke = j.plan.smoke(level.world(), player, heading(yaw, pitch), false);
    }
    if (dashes && abilities->slots[AbilityE].charges > 0) {
        const HudColor color = j.dash.wall || j.dash.falls ? MenuKit::red() : places.empty() || j.seen <= 1 ? MenuKit::green() : j.seen == 2 ? HudColor{.95f, .72f, .1f, 1} : MenuKit::red();
        line(j.dash.path, 4, color.faded(.55f));
        drawHint({Hint::Floor, j.dash.land, {}, j.dash.falls ? "nothing to stand on" : j.dash.wall ? "a wall stops the dash" : places.empty() ? "" : placesText(j.seen), 46});
        ImVec2 at;
        if (project(j.dash.land + Vec3{0, 0, 4}, at)) dl->AddCircleFilled(at, 5 * unit, color.packed());
    }
    if (smokes && abilities->slots[AbilityC].charges > 0 && abilities->thrown.empty()) {
        line(j.smoke.path, 0, MenuKit::cream(.35f));
        drawHint({Hint::Smoke, j.smoke.center, {}, {}, JettPlan::kSmokeRadius});
    }
    // with a smoke up: whom it hides, and for how long
    if (abilities->clouds.empty() || !smokes) return;
    const Vec3 eye = camera.eye;
    float left = 0;
    for (const SmokeCloud& c : abilities->clouds) left = std::max(left, c.left());
    for (const Vec3& p : places) {
        const Vec3 head = p + Vec3{0, 0, 155};
        if (flatDistance(eye, head) > 6000 || level.world().raycast(eye, head).found) continue;
        bool hidden = false;
        for (const SmokeCloud& c : abilities->clouds) hidden |= smokeHides(c.center, c.radius(), eye, head);
        drawHint({hidden ? Hint::Clear : Hint::Danger, p, {}, {}, 12});
    }
    constexpr float kWide = 180;
    const float x = art.width() / 2 - kWide / 2;
    art.rect({x - 1, 639}, {kWide + 2, 8}, MenuKit::dark(.6f));
    art.rect({x, 640}, {kWide * std::clamp(left / JettPlan::kSmokeHides, 0.f, 1.f), 6}, left > .8f ? MenuKit::cream() : MenuKit::red());
}

// What is being looked for, a little in each frame.
void App::findSpots() {
    JettGuide& j = jett;
    if (j.finder && j.finder->step(4)) {
        if (!j.finder->error().empty()) notify(j.finder->error());
        else {
            Spots all;
            std::string error;
            all.map = textOf(level.name);
            loadSpots(all, spotsFile(), error);
            Spot s = j.finder->found();
            s.id = all.freshId();
            all.all.push_back(s);
            if (saveText(spotsFile(), spotsText(all))) notify("Found: " + s.title + ". Try it once, and then keep it, move it with F10, or delete it.");
            j.shelf.soon();
        }
        j.finder.reset();
    }
    if (j.ledges && !j.ledgesDone) j.ledgesDone = j.ledges->step(4);
    if (const auto tries = std::exchange(j.tries, {}); !tries.empty())
        startExercise(std::make_unique<SpotDrill>(tries, "updraft", level.world(), waysNow(), j.places.defenders, std::map<std::string, Known>{}, fixedLevel()));
}

// In the page of a map.
void App::spotRows(const std::string& map, std::optional<Order>& opens) {
    JettGuide& j = jett;
    const bool here = textOf(level.name) == map;
    j.shelf.poll(rootFolder() / L"spots", L".spots", time, [](Spots& s, const std::filesystem::path& f, std::string& e) { return loadSpots(s, f, e); });
    kit.section("JETT: DASH AND SMOKE");
    const std::string name = map + ".spots";
    const Spots* mine = nullptr;
    for (const auto* item : j.shelf.items())
        if (item->name == name) {
            if (!item->error.empty()) kit.note(item->name + " cannot be read. " + item->error);
            else mine = &item->thing;
        }
    if (!mine || mine->all.empty()) kit.note(here ? "No spots on this map yet. Take an idea from the list below, or do one yourself and press F10." : "No spots on this map yet. Open it to find the places of the ideas from guides.");
    std::string doomed;
    if (mine) {
        int whole = 0;
        for (const Spot& s : mine->all) {
            whole += s.whole();
            ImGui::PushID(s.id.c_str());
            const auto& known = levelsFor("spot", name + "#" + s.id, "");
            const auto k = known.find("");
            std::string detail = s.from.empty() ? s.source : s.from + (s.to.empty() ? "" : " to " + s.to);
            if (k != known.end()) detail += k->second.learned ? ", learned" : ", " + std::to_string(k->second.good) + " of " + std::to_string(k->second.tries) + " right";
            const int press = kit.actions(s.title, detail, {"SHOW ME", "PLAY", "DELETE"}, s.whole() ? 0 : 3);
            ImGui::PopID();
            if (!s.why.empty()) kit.note(s.why + ".");
            if (press == 0) opens = Order{"spots", {name + "#" + s.id, "demo"}};
            if (press == 1) opens = Order{"spots", {name + "#" + s.id}};
            if (press == 2) doomed = s.id;
        }
        if (whole > 1 && kit.buttons({"PLAY ALL OF THEM"}) == 0) opens = Order{"spots", {name}};
    }
    if (!doomed.empty()) {
        Spots all = *mine;
        std::erase_if(all.all, [&](const Spot& s) { return s.id == doomed; });
        saveText(rootFolder() / L"spots" / std::filesystem::path(name), spotsText(all));
        j.shelf.soon();
    }
    if (!here) return;
    kit.section("IDEAS FROM GUIDES");
    if (j.finder) kit.note("Trying Jett's real dash and smoke from everywhere there: " + std::to_string(int(j.finder->part() * 100)) + "%");
    else if (j.readsAreas) kit.note("Reading the names of the places of this map from your VALORANT.");
    else if (!j.areas.any()) kit.note("The names of the places of this map are not here yet, so the ideas have no place. They are read from your VALORANT the next time the map opens with it installed.");
    for (const Idea* i : ideasFor(map)) {
        if (mine && std::any_of(mine->all.begin(), mine->all.end(), [&](const Spot& s) { return s.title == i->title; })) continue;
        ImGui::PushID(i);
        const auto w = waysNow();
        if (kit.actions(i->title, i->side, {"FIND THE PLACE"}, j.areas.any() && !j.finder && w ? 0 : 1) == 0)
            j.finder = std::make_unique<SpotFinder>(*i, level.world(), w, j.areas, j.places.against(std::string(i->side) == "attack"));
        ImGui::PopID();
        kit.note(std::string(i->why) + ".");
    }
    kit.section("WHERE TO UPDRAFT");
    if (!j.ledges) {
        kit.note("Every box and ledge you get on with one Updraft, with what you see from there and from how many sides you are seen. VALORANT blocks some places that are open here: try each one once in the real game.");
        if (kit.buttons({"FIND THEM"}) == 0)
            if (const auto w = waysNow()) j.ledges = std::make_unique<LedgeFinder>(level.world(), w, j.places.defenders), j.ledgesDone = false;
    } else if (!j.ledgesDone) kit.note("Looking everywhere on the map: " + std::to_string(int(j.ledges->part() * 100)) + "%. You can play meanwhile.");
    else {
        constexpr size_t kShown = 14;
        if (j.ledges->found().empty()) kit.note("There is nothing to get on with one Updraft.");
        for (size_t i = 0; i < std::min(kShown, j.ledges->found().size()); i++) {
            const Ledge& l = j.ledges->found()[i];
            const std::string where = calloutAt(l.from);
            ImGui::PushID(int(i) + 5000);
            const int press = kit.actions((where.empty() ? "Ledge " + std::to_string(i + 1) : where) + ", " + written(l.high / 100) + " m up", std::to_string(l.sees) + " places in sight, seen from " + std::to_string(l.seen) + (l.seen == 1 ? " side" : " sides"), {"TRY IT"});
            ImGui::PopID();
            if (press != 0) continue;
            Spot s;
            s.id = "ledge" + std::to_string(i + 1);
            s.title = where.empty() ? "Ledge " + std::to_string(i + 1) : where;
            s.stand = l.from;
            s.dash = l.top;
            s.updraft = true;
            s.yaw = l.yaw / kDegree;
            s.clear = toClear(level.world(), l.top, j.places.defenders, 2);
            j.tries = {s};
        }
    }
}

// From a file, or one of the lessons of the room.
bool App::startSpots(const Order& o) {
    const Target t = targetOf(o, rootFolder());
    Spots all;
    std::string error;
    if (!loadSpots(all, t.file, error)) return notify("The spots cannot be read. " + error), false;
    std::vector<Spot> chosen;
    for (const Spot& s : all.all)
        if (s.whole() && (t.item.empty() || s.id == t.item) && (o.words.size() < 2 || o.words[1] != "updraft" || s.updraft)) chosen.push_back(s);
    if (chosen.empty() && o.words.size() > 1 && o.words[1] == "updraft") return notify("There is no ledge among the spots of this map yet. JETT, in the TRAIN of this map, looks for them."), false;
    if (chosen.empty()) return notify("This spot has no place yet."), false;
    for (Spot& s : chosen)
        if (const auto feet = rest(level.world(), *s.stand, 45, 60)) s.stand = feet;
    if (!isJett()) notify("Choose Jett in the COLLECTION: this is made with her abilities.");
    std::map<std::string, Known> known;
    const std::string file = textOf(t.file.filename());
    for (const Spot& s : chosen) {
        const auto& k = levelsFor("spot", file + "#" + s.id, "");
        if (const auto at = k.find(""); at != k.end()) known[file + "#" + s.id] = at->second;
    }
    const bool shown = o.words.size() > 1 && o.words[1] == "demo";
    const std::vector<Vec3> places = jett.places.against(chosen.front().side == "attack");
    auto x = std::make_unique<SpotDrill>(std::move(chosen), file, level.world(), waysNow(), places, std::move(known), shown ? std::optional(Grade::Learn) : fixedLevel());
    x->demo = shown;
    x->counts = !shown;
    startExercise(std::move(x));
    return true;
}
