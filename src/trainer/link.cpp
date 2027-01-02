// The Trainer and Sightline as one program: what Sightline asks for while this one is open or not (ValEngine.exe --open ...), what it can always read about what
// goes on here (shared/now.txt), and going from here to a moment of a match in Sightline.
#include "app/app.h"
#include "trainer/content.h"
#include <algorithm>
#include <shellapi.h>

using namespace trainer;

namespace {
    struct PageName { const char* name; int sub; };
    constexpr PageName kPagesByName[]{{"maps", 0}, {"modes", 1}, {"matches", 2}, {"files", 3}, {"lessons", 4}, {"aim", 5}, {"today", 6}, {"need", 7}, {"preaim", 8}, {"progress", 9}, {"jett", 10}};
}

int App::playSubOf(const std::string& name) {
    for (const PageName& p : kPagesByName)
        if (name == p.name) return p.sub;
    return -1;
}

// An order that does not open a file or a training. Nothing: it is another kind.
std::optional<bool> App::command(const Order& o) {
    Day& d = program.day;
    const std::string first = o.words.empty() ? "" : o.words[0];
    if (o.kind == "page") {
        const int sub = playSubOf(first);
        if (sub < 0) return matchNotice = "There is no page called " + first + ".", false;
        if (!level.isMenu) {
            go(L"Menu");
            program.next->order = o.text();
            return true;
        }
        page = MatchPage;
        subpage[MatchPage] = sub;
        ui.menuOpen = true;
        return true;
    }
    if (o.kind == "do") {
        if (first == "skip" && d.run && d.goes) return dayNext(true), true;
        if (first == "stop" || first == "menu") {
            d.goes = false;
            if (!level.isMenu) go(L"Menu");
            return true;
        }
        if (first == "pause") return ui.menuOpen = true, true;
        if (first == "go") return ui.menuOpen = false, true;
        if (first == "again" && !level.isMenu) return drill ? restartDrill() : restartMatch(), true;
        if (first == "continue" && d.run && !d.run->over()) return d.goes = true, dayGo(), true;
        return matchNotice = "There is nothing to " + first + " now.", false;
    }
    if (o.kind == "set") {
        const std::string value = o.words.size() > 1 ? o.words[1] : "";
        const auto one = [&](float& setting, std::initializer_list<const char*> names) {
            int k = 0;
            for (const char* n : names) {
                if (value == n) return setting = float(k), true;
                k++;
            }
            return false;
        };
        bool is = false;
        if (first == "help") is = one(settings.help, {"learn", "play", "test"});
        else if (first == "level") is = one(settings.trainLevel, {"auto", "learn", "fade", "test"});
        else if (first == "stop") is = one(settings.stopTrainer, {"off", "lock", "show", "test", "auto"});
        else if (first == "speed") {
            const int n = std::atoi(value.c_str());
            if (n >= 50 && n <= 100) settings.gameSpeed = float(n), is = true;
        } else if (first == "rank") {
            for (size_t k = 0; k < kRanks.size(); k++)
                if (value == kRanks[k].name) settings.botsRank = float(k), is = true;
        }
        if (!is) return matchNotice = "\"" + first + " " + value + "\" is not something to set.", false;
        notify("From Sightline: " + first + ", " + value + ".");
        return true;
    }
    if (o.kind == "session") {
        const Target t = targetOf(o, rootFolder());
        DayPlan p;
        std::string error, text;
        if (t.ended != Opened) return matchNotice = t.why, false;
        if (!readWholeFile(t.file, text) || !readPlan(p, text, error)) return matchNotice = "This session cannot be used. " + error, false;
        if (p.title.empty()) p.title = textOf(t.file.stem());
        dayStart(std::move(p), 0);
        return true;
    }
    if (o.kind == "today") {
        // "today", or "today 60 ranked"
        bool starts = false;
        for (const std::string& w : o.words) {
            if (const int n = std::atoi(w.c_str()); n >= 10 && n <= 600) settings.dayMinutes = float(n), starts = true;
            if (w == "ranked") settings.dayRanked = 1;
            if (w == "normal") settings.dayRanked = 0;
            if (w == "start") starts = true;
        }
        if (!starts) return command(Order{"page", {"today"}});
        makeDay();
        if (d.plan.items.empty()) return command(Order{"page", {"today"}});
        dayStart(d.plan, 0);
        return true;
    }
    if (o.kind == "ready") return open(Order{"aim", {"ready"}}), true;
    if (o.kind == "weekly") {
        const auto maps = mapsNow();
        // always on the same one: the first of them by its name
        const auto i = std::min_element(maps.begin(), maps.end());
        if (i == maps.end()) return matchNotice = "The weekly test needs a map.", false;
        return follow(Order{"training", {*i, "weekly"}});
    }
    return std::nullopt;
}

// ---- shared/now.txt

// What goes on, in lines, for Sightline to show. It is written again only when something changed, and never more than twice per second.
void App::tellNow(bool closes) {
    if (test.on) return;
    if (!closes && time - toldAt < .5) return;
    toldAt = time;
    const Exercise* x = exercise();
    const Day& d = program.day;
    std::string t = "now 1\n";
    const auto say = [&](const char* what, const std::string& value) { if (!value.empty()) t += std::string(what) + " " + value + "\n"; };
    say("state", closes ? "closed" : watch ? "watching" : level.isMenu ? "menu" : ui.menuOpen ? "paused" : drill ? "training" : "walking");
    if (!closes && !level.isMenu) {
        say("map", level.hasMap ? textOf(level.name) : "");
        say("title", watch ? "A match" : drillTitle);
        if (drill) {
            std::string order = d.started;
            std::replace(order.begin(), order.end(), '\n', ' ');
            say("order", order);
            if (x) say("mode", x->mode), say("source", x->source), say("round", std::to_string(x->round()));
            if (const auto s = drill->score()) say("score", std::to_string(s->first) + " " + std::to_string(s->second));
            if (!training.ends.empty()) {
                const Mistake m = training.reports.back().mistake();
                say("last", std::string(training.ends.back().won ? "won" : "lost") + " " + std::to_string(training.ends.size()) + " " + (m == NoMistake ? "-" : mistakeName(m)) + (m == NoMistake ? "" : " " + std::string(mistakeText(m))));
            }
            if (const AimDrill* a = aimDrill()) say("points", std::to_string(int(a->points())));
        }
    }
    if (d.run && !d.run->over()) {
        say("plan", std::to_string(d.run->at() + 1) + " " + std::to_string(d.run->plan().items.size()) + " " + (d.goes ? "on" : "waits") + " " + d.run->now().title);
        say("left", std::to_string(int(d.run->left())) + (d.run->now().minutes ? " seconds" : " rounds"));
    }
    t += "end\n";
    if (t == told) return;
    told = t;
    saveText(sharedFolder() / L"now.txt", t);
}

// ---- going to Sightline

// Where it says it is (shared/sightline.txt), or around the folder of the Trainer, which can be inside the one of Sightline. Empty: it was not found.
std::filesystem::path App::sightlineFile() {
    if (sightline.empty() && (sightlineAskedAt < 0 || time - sightlineAskedAt > 10)) {
        sightlineAskedAt = time;
        std::error_code e;
        std::string said;
        if (readWholeFile(sharedFolder() / L"sightline.txt", said)) said = said.substr(0, said.find_first_of("\r\n"));
        for (const auto& file : {pathOf(said), rootFolder().parent_path() / L"Sightline.exe"})
            if (sightline.empty() && _wcsicmp(file.filename().c_str(), L"Sightline.exe") == 0 && file.is_absolute() && std::filesystem::is_regular_file(file, e)) sightline = file;
    }
    return sightline;
}

void App::seeInSightline(const std::string& match, int round, double ms) {
    const auto file = sightlineFile();
    if (file.empty() || !isId(match) || test.on) return;
    const std::wstring words = L"--open match " + std::wstring(pathOf(match).wstring()) + L" " + std::to_wstring(round) + L" " + std::to_wstring(int(ms));
    AllowSetForegroundWindow(ASFW_ANY);
    if (INT_PTR(ShellExecuteW(nullptr, L"open", file.c_str(), words.c_str(), file.parent_path().c_str(), SW_SHOWNORMAL)) <= 32) notify("Sightline did not open.");
}
