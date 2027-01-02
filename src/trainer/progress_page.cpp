// Whether it carries over to my real matches, my maps in colours, what the program still waits for, one file with everything of mine, finding anything by its
// name, and Jett on each map.
#include "app/app.h"
#include "trainer/backup.h"
#include "trainer/content.h"
#include "trainer/jett_room.h"
#include "trainer/lesson.h"
#include <algorithm>
#include <commdlg.h>

using namespace trainer;

namespace {
    std::string plural(int n, const char* what) { return std::to_string(n) + ' ' + what + (n == 1 ? "" : "s"); }
    struct Measure { const char *name, *title; bool share, lower; const char* unit; };  // lower: less is better; neither: the nearest to 0
    constexpr Measure kMeasures[]{
        {"moving", "First bullet shot while moving", true, true, "%"}, {"height_deg", "Crosshair height before the first bullet", false, false, " deg"}, {"side_deg", "Crosshair to the side of him", false, true, " deg"},
        {"first_bullet_ms", "Time to the first bullet", false, true, " ms"}, {"clicked_early", "Clicked before the crosshair was there", true, true, "%"}, {"same_peek_twice", "Peeked the same place twice", true, true, "%"},
        {"open_to_two", "Open to two of them at once", true, true, "%"}, {"crouched", "Crouched in the fight", true, true, "%"}, {"did_not_clear", "Died to a place not cleared", true, true, "%"}, {"dash_unused", "Died with the dash ready", true, true, "%"},
        {"headshot", "Headshots", true, false, "%"}};
    const RealProgress::Value* valueOf(const RealProgress::Block& b, const Measure& m) {
        const auto& all = m.share ? b.shares : b.middles;
        const auto i = all.find(m.name);
        return i == all.end() || i->second.of < 5 ? nullptr : &i->second;
    }
    std::string said(const Measure& m, float v) {
        char b[32];
        std::snprintf(b, sizeof b, m.share || std::string_view(m.unit) == " ms" ? "%.0f%s" : "%.1f%s", double(m.share ? v * 100 : v), m.unit);
        return b;
    }
}

void App::progressPage() {
    HudArt& art = kit.art;
    kit.beginList("progress", MenuKit::kUnderSubtabs);
    const RealProgress* p = realProgress();
    const auto here = weeksHere(past());

    kit.section("DOES IT CARRY OVER?");
    if (!realNumbers.error.empty()) kit.note("progress\\real.progress cannot be used. " + realNumbers.error);
    if (!p) kit.note("Green is what you do in here. Your real matches come in next to it when Sightline writes them, and the numbers of Immortal players too.");
    else kit.note("Green is what you do in here, white is your real matches, and the line is Immortal players.");
    // the weeks of both, the newest 10
    std::vector<std::string> weeks;
    for (const auto& [week, b] : here) weeks.push_back(week);
    const RealProgress::Block* goal = nullptr;
    if (p) {
        for (const auto& b : p->me)
            if (b.mode == "competitive" && std::find(weeks.begin(), weeks.end(), b.week) == weeks.end()) weeks.push_back(b.week);
        for (const auto& b : p->players)
            if (b.rank == "Immortal" && (!goal || b.agent == "Jett")) goal = &b;
    }
    std::sort(weeks.begin(), weeks.end());
    if (weeks.size() > 10) weeks.erase(weeks.begin(), weeks.end() - 10);
    bool any = false;
    for (const Measure& m : kMeasures) {
        std::vector<std::pair<size_t, float>> mine, outside;
        for (size_t k = 0; k < weeks.size(); k++) {
            if (const auto i = here.find(weeks[k]); i != here.end())
                if (const auto* v = valueOf(i->second, m)) mine.push_back({k, v->value});
            if (p)
                for (const auto& b : p->me)
                    if (b.week == weeks[k] && b.mode == "competitive")
                        if (const auto* v = valueOf(b, m)) outside.push_back({k, v->value});
        }
        const auto* want = goal ? valueOf(*goal, m) : nullptr;
        if (mine.empty() && outside.empty()) continue;
        any = true;
        const auto s = kit.space(132);
        if (!s.shows) continue;
        art.rect({s.x, s.y}, {s.wide, s.tall}, MenuKit::dark(.45f));
        art.text(HudArt::Regular, 12, {s.x + 18, s.y + 12}, m.title, MenuKit::cream());
        std::string now;
        if (!mine.empty()) now += "here " + said(m, mine.back().second);
        if (!outside.empty()) now += (now.empty() ? "" : "    ") + std::string("real matches ") + said(m, outside.back().second);
        if (want) now += "    Immortal " + said(m, want->value);
        art.text(HudArt::Regular, 11, {s.x + 18, s.y + 36}, now, MenuKit::cream(.65f));
        float least = 1e9f, most = -1e9f;
        const auto reach = [&](float v) { least = std::min(least, v), most = std::max(most, v); };
        for (const auto& [k, v] : mine) reach(v);
        for (const auto& [k, v] : outside) reach(v);
        if (want) reach(want->value);
        if (m.share) least = std::min(least, 0.f);
        if (most - least < .01f) most = least + 1;
        const float left = s.x + 24, wide = s.wide - 48, top = s.y + 66, tall = 52;
        const auto at = [&](size_t k, float v) { return ImVec2{(left + (weeks.size() < 2 ? wide / 2 : wide * float(k) / float(weeks.size() - 1))) * art.unit(), (top + tall * (1 - (v - least) / (most - least))) * art.unit()}; };
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (want) {
            const ImVec2 a = at(0, want->value);
            dl->AddLine({left * art.unit(), a.y}, {(left + wide) * art.unit(), a.y}, MenuKit::cream(.35f).packed(), 1);
        }
        for (const auto& [line, color] : {std::pair{&outside, MenuKit::cream(.9f)}, std::pair{&mine, MenuKit::green()}})
            for (size_t k = 0; k < line->size(); k++) {
                const ImVec2 b = at((*line)[k].first, (*line)[k].second);
                if (k) dl->AddLine(at((*line)[k - 1].first, (*line)[k - 1].second), b, color.packed(), 2 * art.unit());
                dl->AddCircleFilled(b, 4 * art.unit(), color.packed());
            }
    }
    if (!any) kit.note("It starts with your first training: every fight in here counts.");

    kit.section("THE WEEKLY TEST");
    std::map<std::string, std::array<int, 4>> tests;  // won, rounds, moving and fights, by week
    const History& h = past();
    for (const History::Line& l : h.lines()) {
        const std::string& week = h.word(l, "weekly");
        if (week.empty()) continue;
        auto& t = tests[week];
        if (h.is(l, "kind", "round")) t[0] += h.is(l, "result", "won"), t[1]++;
        else if (h.is(l, "kind", "fight") && h.has(l, "moving")) t[2] += h.number(l, "moving") > 0, t[3]++;
    }
    if (tests.empty()) kit.note("The same twenty fights once a week. It is in TODAY, and each week has a line here.");
    int shown = 0;
    for (auto i = tests.rbegin(); i != tests.rend() && shown < 8; ++i, shown++)
        kit.actions(i->first, std::to_string(i->second[0]) + " of " + std::to_string(i->second[1]) + " won" + (i->second[3] ? ", moving in " + std::to_string(i->second[2]) + " of " + std::to_string(i->second[3]) + " first bullets" : ""), {});

    kit.section("MY MAPS IN COLOURS");
    const auto maps = mapsNow();
    const Mine* mine = mineNow();
    std::vector<std::string> names;
    for (const std::string& map : maps) names.push_back(mapTitle(pathOf(map).wstring()));
    if (!names.empty()) {
        progressView.map = std::clamp(progressView.map, 0, int(names.size()) - 1);
        kit.dropdown("Map", progressView.map, names);
        kit.dropdown("Side", progressView.share, {"Both", "Defense", "Attack"});
        drawColours(maps[size_t(progressView.map)], mine);
    }

    kit.section("WHAT IS MISSING");
    for (const Need& n : needs()) {
        const std::string what = n.what == "habits" ? "Fights of " + n.of + " players, for the enemies" : n.what == "strafes" ? "Real strafes of " + n.of : n.what == "holds" ? "Places to hold on " + mapTitle(pathOf(n.of).wstring()) : n.what == "matches" ? "Your matches, for WHAT I NEED" : n.what + " " + n.of;
        kit.actions(what, n.has >= n.wants ? "here" : std::to_string(n.has) + " of " + std::to_string(n.wants), {});
    }
    kit.note(sightlineFile().empty() ? "Sightline writes all of it. It was not found in the folder around this one." : "Sightline writes all of it, and it is next to this program.");

    kit.section("ONE FILE WITH EVERYTHING OF MINE");
    kit.note("Your results, levels, routes, drills, plans, scenarios and settings in one file. Your matches and what was read from VALORANT stay out of it.");
    const int press = kit.buttons({"SAVE IT", "BRING ONE BACK"});
    if (press >= 0 && !ui.unattended && !backup.choice.valid()) {
        backup.saves = press == 0;
        backup.choice = std::async(std::launch::async, [owner = window, saves = press == 0, day = dateOf(dayOf(wallNow()))]() -> std::filesystem::path {
            wchar_t name[MAX_PATH]{};
            const std::wstring first = L"Trainer " + std::wstring(day.begin(), day.end()) + L".zip";
            if (saves) std::copy(first.begin(), first.end(), name);
            OPENFILENAMEW o{};
            o.lStructSize = sizeof o;
            o.hwndOwner = owner;
            o.lpstrFilter = L"Everything of mine (*.zip)\0*.zip\0";
            o.lpstrFile = name;
            o.nMaxFile = MAX_PATH;
            o.lpstrDefExt = L"zip";
            o.Flags = OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (saves ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
            return (saves ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o)) ? name : L"";
        });
    }
    if (backup.choice.valid() && backup.choice.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        if (const auto file = backup.choice.get(); !file.empty()) {
            if (backup.saves) {
                saveSettings(settings, settingsFile);
                const Backup b = saveBackup(rootFolder(), file);
                backup.notice = b.error.empty() ? std::to_string(b.files) + " files saved." : b.error;
            } else {
                std::string when = timeNow().substr(0, 16);
                std::replace(when.begin(), when.end(), ':', '.');
                const Backup b = bringBack(rootFolder(), file, when);
                backup.notice = b.error.empty() ? std::to_string(b.files) + " files came back." + (b.replaced ? " The " + std::to_string(b.replaced) + " they took the place of are in the folder \"backups\"." : "") : b.error;
                if (b.error.empty()) {
                    loadSettings(settings, settingsFile);
                    program.history = {};
                    drillLists.clear();
                }
            }
        }
    if (!backup.notice.empty()) kit.note(backup.notice);
    kit.endList();
}

// A map from above, made of the parts that have a name, each one as green as I win there and as red as I die there.
void App::drawColours(const std::string& map, const Mine* mine) {
    if (!mine) return kit.note("Reading your matches.");
    const auto a = mine->areas.find(map);
    if (a == mine->areas.end()) return kit.note("Open this map once: the names of its parts are read then.");
    struct Count { int won = 0, lost = 0; };
    std::map<const Area*, Count> of;
    std::vector<std::pair<Vec3, bool>> dots;
    const auto add = [&](const Vec3& me, bool won) {
        if (const Area* in = a->second.at(me)) (won ? of[in].won : of[in].lost)++;
        dots.push_back({me, won});
    };
    for (const MyFight& f : mine->all.fights)
        if (f.map == map && (progressView.share == 0 || f.attack == (progressView.share == 2))) add(f.me, f.won);
    const size_t real = dots.size();
    const History& h = past();
    if (progressView.share == 0)
        for (const History::Line& l : h.lines())
            if (h.is(l, "kind", "fight") && h.is(l, "map", map) && h.has(l, "my_x") && h.counts(l) && !h.is(l, "result", "broke_off")) add({h.number(l, "my_x"), h.number(l, "my_y"), h.number(l, "my_z")}, h.is(l, "result", "won"));
    const auto s = kit.space(640);
    if (s.shows) {
        HudArt& art = kit.art;
        art.rect({s.x, s.y}, {s.wide, s.tall}, MenuKit::dark(.45f));
        Vec3 least{1e9f, 1e9f, 0}, most{-1e9f, -1e9f, 0};
        for (const Area& q : a->second.all()) {
            const float r = std::hypot(q.half.x, q.half.y);
            least.x = std::min(least.x, q.middle.x - r), least.y = std::min(least.y, q.middle.y - r);
            most.x = std::max(most.x, q.middle.x + r), most.y = std::max(most.y, q.middle.y + r);
        }
        const float scale = std::min((s.wide - 40) / std::max(1.f, most.y - least.y), (s.tall - 40) / std::max(1.f, most.x - least.x));
        const Vec3 middle = (least + most) * .5f;
        const auto at = [&](const Vec3& p) { return ImVec2{(s.x + s.wide / 2 + (p.y - middle.y) * scale) * art.unit(), (s.y + s.tall / 2 - (p.x - middle.x) * scale) * art.unit()}; };
        ImDrawList* dl = ImGui::GetWindowDrawList();
        std::vector<const Area*> all;
        for (const Area& q : a->second.all()) all.push_back(&q);
        std::stable_sort(all.begin(), all.end(), [](const Area* x, const Area* y) { return x->half.x * x->half.y > y->half.x * y->half.y; });
        for (const Area* q : all) {
            const auto i = of.find(q);
            const int n = i == of.end() ? 0 : i->second.won + i->second.lost;
            HudColor c = MenuKit::cream(.1f);
            if (n) {
                const float win = float(i->second.won) / float(n), strong = .25f + .45f * std::min(1.f, float(n) / 8);
                c = win >= .5f ? MenuKit::green(strong * (.35f + (win - .5f) * 1.3f)) : MenuKit::red(strong * (.35f + (.5f - win) * 1.3f));
            }
            const Vec3 x{std::cos(q->yaw) * q->half.x, std::sin(q->yaw) * q->half.x, 0}, y{-std::sin(q->yaw) * q->half.y, std::cos(q->yaw) * q->half.y, 0};
            dl->AddQuadFilled(at(q->middle + x + y), at(q->middle + x - y), at(q->middle - x - y), at(q->middle - x + y), c.packed());
            dl->AddQuad(at(q->middle + x + y), at(q->middle + x - y), at(q->middle - x - y), at(q->middle - x + y), MenuKit::cream(.16f).packed(), 1);
        }
        for (size_t k = dots.size() > 500 ? dots.size() - 500 : 0; k < dots.size(); k++) dl->AddCircleFilled(at(dots[k].first), (k < real ? 3.2f : 2.2f) * art.unit(), (dots[k].second ? MenuKit::green(.8f) : MenuKit::red(.8f)).packed());
        for (const Area* q : all) {
            const ImVec2 p = at(q->middle);
            const std::string name = q->title();
            const ImVec2 size = art.measure(HudArt::Regular, 8.5f, name);
            const auto i = of.find(q);
            art.text(HudArt::Regular, 8.5f, {p.x / art.unit() - size.x / 2, p.y / art.unit() - size.y / 2}, name, MenuKit::cream(i == of.end() ? .35f : .9f), {0, 0, 0, .5f});
        }
    }
    kit.note(dots.empty() ? "No fights of yours on this map yet." : "Each dot is a fight: green when you won it, red when you died. The big ones are from your " + plural(int(real), "real fight") + ".");
    // the three worst ones, in words
    std::vector<std::pair<float, const Area*>> worst;
    for (const auto& [q, c] : of)
        if (c.won + c.lost >= 3) worst.push_back({float(c.lost) / float(c.won + c.lost) * std::min(1.f, float(c.won + c.lost) / 6), q});
    std::stable_sort(worst.rbegin(), worst.rend(), [](const auto& x, const auto& y) { return x.first < y.first; });
    for (size_t k = 0; k < worst.size() && k < 3; k++) {
        const Count& c = of[worst[k].second];
        if (c.lost > c.won) kit.note(worst[k].second->title() + ": you won " + std::to_string(c.won) + " of " + std::to_string(c.won + c.lost) + ".");
    }
}

// ---- anything by its name

void App::findRows(std::optional<Order>& opens) {
    kit.text("Find Anything", progressView.find, sizeof progressView.find, "retake, dash, Haven, strafe...");
    const auto low = [](std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    std::vector<std::string> words;
    std::string word;
    for (const char c : low(progressView.find) + " ")
        if (c != ' ') word += c;
        else if (!word.empty()) words.push_back(std::exchange(word, {}));
    if (words.empty()) return;
    int shown = 0;
    const auto row = [&](const std::string& title, const std::string& detail, const Order& o) {
        const std::string all = low(title + " " + detail);
        if (shown >= 12 || !std::all_of(words.begin(), words.end(), [&](const std::string& w) { return all.find(w) != all.npos; })) return;
        ImGui::PushID(shown++);
        if (kit.actions(title, detail, {o.kind == "page" ? "OPEN" : "PLAY"}) == 0) opens = o;
        ImGui::PopID();
    };
    for (const auto& [name, title] : std::initializer_list<std::pair<const char*, const char*>>{{"need", "What I need"}, {"preaim", "Preaim every map"}, {"progress", "Progress, my maps in colours, backup"}, {"matches", "My matches"}, {"jett", "Jett on each map"}, {"files", "My files, updates, read everything"}, {"lessons", "Lessons"}, {"aim", "Aim training"}})
        row(title, "page", {"page", {name}});
    for (const Scenario& s : scenarios()) row(s.title, "aim", {"aim", {s.id}});
    for (const AimSet& s : aimSets()) row(s.title, "aim set", {"aim", {s.id}});
    for (const LessonInfo& l : lessons()) row(l.title, "lesson", {"lesson", {l.id, "practice"}});
    for (const JettLesson& l : jettLessons()) row(l.title, "lesson, Jett", {"lesson", {l.id, "practice"}});
    const Mine* mine = mineNow();
    for (const std::string& map : mapsNow()) {
        const std::string title = mapTitle(pathOf(map).wstring());
        row("Full match", title, {"training", {map, "full-match"}});
        row("Deathmatch", title, {"deathmatch", {map, "free"}});
        for (const ModeInfo& m : trainer::modes()) row(m.title, title, {"training", {map, m.id}});
        if (mine)
            if (const auto i = mine->entries.find(map); i != mine->entries.end())
                for (const Entry& e : i->second) row("Preaim " + e.title, title, {"training", {map, "preaim", e.id()}});
    }
    guides.routes.poll(rootFolder() / L"routes", L".route", time, [](Route& q, const std::filesystem::path& f, std::string& e) { return loadRoute(q, f, e); });
    for (const auto* item : guides.routes.items())
        if (item->error.empty()) row(item->thing.title, "route, " + mapTitle(pathOf(item->thing.map).wstring()), {"route", {item->name}});
    if (!shown) kit.note("Nothing has that name.");
}

// ---- Jett

void App::jettPage() {
    kit.beginList("jett", MenuKit::kUnderSubtabs);
    std::optional<Order> opens;
    const auto maps = mapsNow();
    if (progressView.jett.empty() && !maps.empty()) progressView.jett = maps[0];
    std::vector<std::string> names;
    int at = 0;
    for (size_t k = 0; k < maps.size(); k++) {
        names.push_back(mapTitle(pathOf(maps[k]).wstring()));
        if (maps[k] == progressView.jett) at = int(k);
    }
    kit.section("JETT ON EACH MAP");
    if (!names.empty() && kit.dropdown("Map", at, names)) progressView.jett = maps[size_t(at)];
    if (names.empty()) kit.note("Add a map first, in MAPS.");
    else {
        for (const MapGuide& g : content().guides)
            if (g.map == progressView.jett) {
                const auto lines = [&](const char* title, const std::vector<std::string>& all) {
                    if (all.empty()) return;
                    kit.section(title);
                    for (const std::string& l : all) kit.note(l + ".");
                };
                lines("ON ATTACK", g.attack);
                lines("ON DEFENSE", g.defense);
            }
        const std::string& map = progressView.jett;
        kit.section("TRAIN IT");
        const std::string title = mapTitle(pathOf(map).wstring());
        const auto row = [&](const char* name, const Order& o) {
            ImGui::PushID(name);
            if (kit.actions(name, title, {"PLAY"}) == 0) opens = o;
            ImGui::PopID();
        };
        row("Entry", {"training", {map, "entry"}});
        row("First kill of the round", {"training", {map, "first-kill"}});
        row("Beat the Operator", {"training", {map, "beat-operator"}});
        row("Kit rounds", {"training", {map, "kit-rounds"}});
        row("Blade Storm round", {"training", {map, "blade-storm-round"}});
        spotRows(map, opens);
    }
    kit.section("JETT LESSONS");
    for (const JettLesson& l : jettLessons()) {
        ImGui::PushID(l.id);
        const int press = kit.actions(l.title, "", {"SHOW ME", "PRACTISE", "TEST"});
        ImGui::PopID();
        kit.note(l.what);
        if (press >= 0) opens = Order{"lesson", {l.id, kPartNames[size_t(press)]}};
    }
    kit.endList();
    if (opens) open(*opens);
}
