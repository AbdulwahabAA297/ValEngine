// The pages of the trainings: what there is for a map, the one being played, and the lessons.
#include "app/app.h"
#include "trainer/lesson.h"
#include "trainer/room.h"
#include "trainer/route_drill.h"
#include <algorithm>
#include <shellapi.h>

using namespace trainer;

namespace {
    std::string plural(int n, const char* one) { return std::to_string(n) + ' ' + one + (n == 1 ? "" : "s"); }
}

// Wherever it has to be played.
void App::open(const Order& order) {
    if (!follow(order)) notify(matchNotice);
}

// What shows while one trains, and how hard it is.
void App::guideRows() {
    kit.section("HELP");
    int help = int(settings.help), level = int(settings.trainLevel);
    if (kit.dropdown("Help", help, {"Learn: the guides show", "Play: no guides", "Test: no guides, and it counts"}, "One switch for every guide. Results with the guides on are kept apart from the others.")) settings.help = float(help);
    if (kit.dropdown("Level", level, {"By itself, from my results", "Learn", "Fade", "Test"}, "By itself: an angle moves up after three right ones in a row, and down after two wrong ones.")) settings.trainLevel = float(level);
    kit.enabled(settings.help == 0);
    kit.onOff("Line at Head Height", settings.guideLine, "On the walls, where the middle of the head of somebody standing there would be. It follows stairs, ramps and boxes.");
    kit.onOff("Mark of the Next Angle", settings.guideMarker);
    kit.onOff("Degrees to It", settings.guideDegrees);
    kit.onOff("Where My Dash Lands", settings.dashGuide, "With the keys you are holding. Green: at most one place can see you there. Yellow: two. Red: three or more, or a wall in the way. In the spots it always shows while you learn.");
    kit.onOff("Where My Smoke Goes", settings.smokeGuide, "At its real size. With a smoke up: red places still see you, gray ones do not.");
    kit.onOff("Also in Drills and on the Empty Map", settings.guidesEverywhere, "Off, the drills never show a guide.");
    kit.enabled(true);
    kit.onOff("Card Before It Starts", settings.showCards, "What to do, step by step, and the easy mistake. F1 brings it back.");
    kit.onOff("My Marks", settings.showPixels, "F8 keeps where you stand and where you aim. The ring shows it again, and in it the point.");
    kit.section("SPEED");
    kit.slider("Speed of Everything", settings.gameSpeed, 50, 100, 0, "You, the enemies and the bullets slow down together, and your mouse does not. Only full speed counts in your results.", nullptr, "%");
    kit.onOff("Faster by Itself", settings.speedGrows, "A clean round brings it 10% closer to the real speed.");
}

// What this version trains on a map. From here it opens in place, or in that map.
void App::trainRows(const std::string& map) {
    if (!guides.notice.empty() && time - guides.noticeAt < 8) kit.note(guides.notice);
    const bool here = textOf(level.name) == map;
    guides.routes.poll(rootFolder() / L"routes", L".route", time, [](Route& r, const std::filesystem::path& f, std::string& e) { return loadRoute(r, f, e); });
    std::optional<Order> opens;
    std::filesystem::path doomed;
    const auto unfolds = [&](const char* name, bool first) {
        bool& is = program.folds.try_emplace(name, first).first->second;
        kit.fold(name, is);
        return is;
    };
    if (unfolds("PREAIM: EVERY PART OF THIS MAP", true)) preaimRows(map, opens);
    bool any = false;
    const bool routes = unfolds("ROUTES", true);
    if (routes) kit.note("Crosshair on him before the angle opens: your own routes, and the ones Sightline makes from your deaths.");
    if (routes) for (const auto* item : guides.routes.items()) {
        const Route& r = item->thing;
        if (!item->error.empty() && here) {
            kit.actions(item->name, kit.shortened(HudArt::Regular, 11, item->error, 420), {});
            continue;
        }
        if (r.map != map || r.attack) continue;
        any = true;
        ImGui::PushID(item->name.c_str());
        const auto& known = levelsFor("angle", item->name, "angle");
        const int learned = int(std::count_if(known.begin(), known.end(), [](const auto& k) { return k.second.learned; }));
        const int press = kit.actions(r.title, plural(int(r.angles.size()), "angle") + (learned ? ", " + std::to_string(learned) + " learned" : ""), {"PLAY", "EDIT", "DELETE"}, here ? 0 : 2);
        if (press == 0) opens = Order{"route", {item->name}};
        if (press == 1) guides.draft = r, guides.draftFile = item->file;
        if (press == 2) doomed = item->file;
        ImGui::PopID();
    }
    if (routes && !any) kit.note("None on this map yet. A drill that is open has AS A ROUTE, Sightline can write them from your deaths, and you can mark one yourself.");
    if (!routes) {
    } else if (here && !guides.draft) {
        if (kit.buttons({"MARK A NEW ROUTE", "OPEN FOLDER"}) == 0) return newRoute();
    } else if (here) {
        Route& r = *guides.draft;
        kit.section("THE ROUTE BEING MARKED");
        kit.note("In the map: stand where you peek from, aim at the floor or the wall where he would stand, and press F9.");
        char title[64]{};
        copyLabel(title, r.title);
        if (kit.text("Name", title, sizeof title)) r.title = title;
        bool changed = kit.settled();
        int gone = -1;
        for (size_t i = 0; i < r.angles.size(); i++) {
            Angle& a = r.angles[i];
            ImGui::PushID(int(i));
            char callout[64]{}, why[161]{};
            copyLabel(callout, a.callout);
            copyLabel(why, a.why);
            if (kit.text(("Angle " + std::to_string(i + 1)).c_str(), callout, sizeof callout, "name of the place")) a.callout = callout;
            changed |= kit.settled();
            if (kit.text("Why", why, sizeof why, "one line, if you like")) a.why = why;
            changed |= kit.settled();
            kit.slider("Somebody Is There", a.chance, 0, 100, nullptr, "Never", "%");
            changed |= kit.settled();
            changed |= kit.onOff("Crouched", a.crouched);
            const int press = kit.buttons({"EARLIER", "DELETE THIS ANGLE"}, {}, i == 0 ? 1u : 0u);
            if (press == 0) std::swap(r.angles[i - 1], r.angles[i]), changed = true;
            if (press == 1) gone = int(i);
            ImGui::PopID();
        }
        if (gone >= 0) r.angles.erase(r.angles.begin() + gone), changed = true;
        if (changed) saveDraft();
        if (kit.buttons({"DONE"}) == 0) guides.draft.reset();
    }
    if (routes) attackRows(map, opens);
    if (unfolds("TRAINING MODES", true)) modeRows(map, opens);
    if (unfolds("DEATHMATCH AND FULL MATCH", true)) gameRows(map, opens), fullRows(map, opens);
    if (unfolds("HOLDING", false)) holdRows(map, opens);
    if (unfolds("JETT", false)) spotRows(map, opens);
    if (here && unfolds("WALLS", false)) wallRows(map, opens);
    if (here && unfolds("MY MARKS", false)) {
        loadPixels();
        if (guides.pixels.empty()) kit.note("Press F8 in the map to keep where you stand and where you aim. Good for Operator places and smokes.");
        for (size_t i = 0; i < guides.pixels.size(); i++) {
            ImGui::PushID(int(i) + 1000);
            char title[64]{};
            copyLabel(title, guides.pixels[i].title);
            if (kit.text("Name", title, sizeof title)) guides.pixels[i].title = title;
            bool changed = kit.settled();
            const int press = kit.buttons({"GO THERE", "DELETE"});
            if (press == 1) guides.pixels.erase(guides.pixels.begin() + std::ptrdiff_t(i)), changed = true;
            else if (press == 0 && !drill) {
                const Pixel& p = guides.pixels[i];
                player.pos = p.feet + Vec3{0, 0, 1};
                player.vel = {};
                previousPlayer = shown = player;
                yaw = p.yaw * kDegree;
                pitch = 0;
                ui.menuOpen = false;
            }
            if (changed) savePixels();
            ImGui::PopID();
            if (press == 1) break;
        }
    }
    if (unfolds("HELP AND SPEED", false)) guideRows();
    if (!doomed.empty()) {
        std::error_code e;
        std::filesystem::rename(doomed, std::filesystem::path(doomed).replace_extension(L".deleted"), e);
        guides.routes.soon();
    }
    if (opens) open(*opens);
}

// The menu over a training.
void App::exercisePage() {
    Exercise* x = exercise();
    if (x && kit.side("WHAT TO DO")) {
        showCard();
        ui.menuOpen = false;
    }
    if (x && level.hasMap && kit.side("LEAVE THE TRAINING")) {
        leaveDrill();
        ui.menuOpen = false;
        return;
    }
    if (daySide()) {
        ui.menuOpen = false;
        return;
    }
    int& sub = subpage[MatchPage];
    sub = std::clamp(sub, 0, 3);
    kit.subtabs({"THIS TRAINING", "OPTIONS", "REPORT", tr("SKIN TEST")}, sub);
    if (sub == 2) return reportPage();
    if (sub == 3) return skinTestRows();
    kit.beginList(sub ? "options" : "training", MenuKit::kUnderSubtabs);
    if (sub == 1) {
        kit.section(tr("DRILLS"));
        drillRows();
        trainerRows();
        return kit.endList();
    }
    if (const auto* route = dynamic_cast<const RouteDrill*>(x)) {
        kit.section("THE ANGLES");
        matchList.poll(matchesFolder(), time);
        kit.note("REAL PLAYER shows somebody of your matches who comes past the same angle, through his eyes. MINE shows you, the last time you did.");
        const auto& tries = route->angles().tries();
        for (size_t i = 0; i < route->route().angles.size(); i++) {
            const Angle& a = route->route().angles[i];
            std::string now = std::string(kLevelNames[size_t(route->levelOf(i))]);
            if (i < tries.size() && tries[i].done)
                now += tries[i].opened ? std::string(tries[i].good ? "    right" : "    not yet") + ", " + std::to_string(int(std::lround(tries[i].heightCm))) + " cm, " + kAimedNames[size_t(tries[i].aimed)] : "    skipped";
            ImGui::PushID(int(i));
            const int press = kit.actions(std::to_string(i + 1) + ".  " + (a.callout.empty() ? "Angle" : a.callout), now, {"REAL PLAYER", "MINE"});
            ImGui::PopID();
            if (press >= 0) {
                matchList.poll(matchesFolder(), time);
                findGhost(a, press == 1);
                ui.menuOpen = false;
                return kit.endList();
            }
            if (!a.why.empty()) kit.note(a.why);
        }
    } else if (const auto* lesson = dynamic_cast<const LessonDrill*>(x)) {
        kit.section("THIS LESSON");
        for (const std::string& t : lesson->card.advice.todo) kit.note(t + ".");
        kit.note("Easy mistake: " + lesson->card.advice.avoid + ".");
        const int press = kit.buttons({"SHOW ME", "PRACTISE", "TAKE THE TEST"});
        const std::string id = lesson->source;
        if (press >= 0) {
            kit.endList();
            return void(startOrder({"lesson", {id, kPartNames[size_t(press)]}}));
        }
    }
    if (level.name == kRoomName) {
        kit.section("THE OTHER LESSONS");
        for (const JettLesson& l : jettLessons()) {
            ImGui::PushID(l.id);
            const int press = kit.actions(l.title, "", {"SHOW ME", "PRACTISE", "TEST"});
            ImGui::PopID();
            if (press < 0) continue;
            kit.endList();
            return void(startOrder({"lesson", {l.id, kPartNames[size_t(press)]}}));
        }
        for (const LessonInfo& l : lessons()) {
            if (x && x->source == l.id) continue;
            ImGui::PushID(l.id);
            const int press = kit.actions(l.title, "", {"SHOW ME", "PRACTISE", "TEST"});
            ImGui::PopID();
            if (press < 0) continue;
            kit.endList();
            return void(startOrder({"lesson", {l.id, kPartNames[size_t(press)]}}));
        }
    }
    guideRows();
    kit.endList();
}

// In the main menu.
void App::lessonsPage() {
    kit.beginList("lessons", MenuKit::kUnderSubtabs);
    kit.section("CROSSHAIR AND PEEKING");
    kit.note("Watch how it is done through your own eyes, then do the same. The test is five tries, without help, and four of them have to be right.");
    std::optional<Order> opens;
    const History& h = past();
    if (std::exchange(guides.passesFrom, h.lines().size() + 1) != h.lines().size() + 1) {
        guides.passes.clear();
        for (const History::Line& q : h.lines())
            if (h.is(q, "mode", "lesson") && h.is(q, "kind", "round")) guides.passes[h.word(q, "source")].first += h.is(q, "result", "won"), guides.passes[h.word(q, "source")].second++;
    }
    for (const LessonInfo& l : lessons()) {
        const auto [right, tries] = guides.passes[l.id];
        ImGui::PushID(l.id);
        const int press = kit.actions(l.title, tries ? std::to_string(right) + " of " + std::to_string(tries) + " right in the tests" : "", {"SHOW ME", "PRACTISE", "TEST"});
        ImGui::PopID();
        kit.note(l.what);
        if (press >= 0) opens = Order{"lesson", {l.id, kPartNames[size_t(press)]}};
    }
    kit.section("JETT");
    for (const JettLesson& l : jettLessons()) {
        const auto [right, tries] = guides.passes[l.id];
        ImGui::PushID(l.id);
        const int press = kit.actions(l.title, tries ? std::to_string(right) + " of " + std::to_string(tries) + " right in the tests" : "", {"SHOW ME", "PRACTISE", "TEST"});
        ImGui::PopID();
        kit.note(l.what);
        if (press >= 0) opens = Order{"lesson", {l.id, kPartNames[size_t(press)]}};
    }
    kit.endList();
    if (opens) open(*opens);
}
