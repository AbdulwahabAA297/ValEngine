// The aim training for the program: the page with every scenario, the sets, the ones somebody makes, and what shows while one runs and when it ends.
#include "app/app.h"
#include "trainer/content.h"
#include "trainer/room.h"
#include <algorithm>

using namespace trainer;

namespace {
    std::string whole(float x) { return std::to_string(int(std::lround(x))); }
    // The rows of the page, in this order; the ones somebody makes come last.
    struct Group { const char* title; bool (*is)(const Scenario&); };
    bool isIn(const Scenario& s, const char* set) {
        for (const AimSet& a : aimSets())
            if (a.id == set) return std::find(a.has.begin(), a.has.end(), s.id) != a.has.end();
        return false;
    }
    const Group kGroups[]{
        {"HOLDING AN ANGLE", [](const Scenario& s) { return isIn(s, "holding"); }},
        {"OPERATOR", [](const Scenario& s) { return s.gun == 17; }},
        {"NYX", [](const Scenario& s) { return s.id.starts_with("nyx-"); }},
        {"YOU MOVE TOO", [](const Scenario& s) { return s.flow == Scenario::Opposite || s.flow == Scenario::Dodge || s.flow == Scenario::StopTap; }},
        {"FLICKS AND TRACKING", [](const Scenario& s) { return s.still && s.flow != Scenario::Timing && s.counts != Scenario::Hurt; }},
        {"REAL FIGHTS", [](const Scenario&) { return true; }},
    };
    constexpr const char* kMoveWords[]{"Stand still", "Strafe", "Drift", "Bounce in the air", "Run past", "Come at you", "Run away when hit", "Dash"};
}

AimDrill* App::aimDrill() const { return watch || editor ? nullptr : dynamic_cast<AimDrill*>(drill.get()); }

// habits/strafes.paths, read once and again when it changes.
std::shared_ptr<const Strafes> App::strafesNow() {
    const auto file = rootFolder() / L"habits" / L"strafes.paths";
    std::error_code e;
    const auto when = std::filesystem::last_write_time(file, e);
    if (e) return aim.strafes = nullptr;
    if (when == aim.strafesWhen) return aim.strafes;
    aim.strafesWhen = when;
    aim.strafes = nullptr;
    aim.strafesError.clear();
    std::string text;
    auto s = std::make_shared<Strafes>();
    if (!readWholeFile(file, text)) aim.strafesError = "it could not be opened";
    else if (readStrafes(*s, text, aim.strafesError)) aim.strafes = s;
    return aim.strafes;
}

// scenarios/choices.txt: who shoots back in which one, and the levels I fixed.
void App::readAimChoices() {
    if (std::exchange(aim.choicesRead, true)) return;
    std::string text;
    if (!readWholeFile(rootFolder() / L"scenarios" / L"choices.txt", text)) return;
    eachLine(text, [&](int, std::string_view l) {
        Words w(l);
        const std::string what = w.word(), id = w.word();
        if (what == "back") aim.back.insert(id);
        else if (what == "level")
            if (const int n = w.number<int>(); w.good()) aim.fixed[id] = std::clamp(n, 1, kAimLevels);
        return true;
    });
}

void App::saveAimChoices() {
    std::string t;
    for (const std::string& id : aim.back) t += "back " + id + "\n";
    for (const auto& [id, n] : aim.fixed) t += "level " + id + " " + std::to_string(n) + "\n";
    saveText(rootFolder() / L"scenarios" / L"choices.txt", t);
}

// A scenario by its id, or by the file of one that I made.
std::optional<Scenario> App::aimNamed(const std::string& name, std::string* file) {
    if (const Scenario* s = scenarioNamed(name)) return *s;
    aim.mine.poll(rootFolder() / L"scenarios", L".scenario", time, [](Scenario& s, const std::filesystem::path& f, std::string& e) {
        std::string text;
        return readWholeFile(f, text) ? readScenario(s, text, e) : (e = "it could not be opened", false);
    });
    for (const auto* item : aim.mine.items())
        if (item->name == name || item->name == name + ".scenario") {
            if (!item->error.empty()) return std::nullopt;
            if (file) *file = item->name;
            Scenario s = item->thing;
            s.id = textOf(item->file.stem());
            return s;
        }
    return std::nullopt;
}

// The order says a scenario or a set, and of a set which one of it: {"oping", "at", "2"}.
std::string App::aimOf(const Order& o, size_t* at) const {
    if (o.words.empty()) return {};
    const auto all = scenariosOf(o.words[0]);
    if (all.empty()) return o.words[0];
    size_t k = 0;
    for (size_t i = 1; i + 1 < o.words.size(); i++)
        if (o.words[i] == "at") k = size_t(std::max(0, std::atoi(o.words[i + 1].c_str())));
    if (at) *at = k;
    return k < all.size() ? all[k] : "";
}

// Where it is played: the room, or for the one on real maps the map that is open, or any.
std::string App::aimPlace(const Order& o) const {
    const Scenario* s = scenarioNamed(aimOf(o));
    if (!s || s->floor != Scenario::OnMap) return "Room";
    if (level.hasMap && !level.isMenu && !level.isBackdrop) return textOf(level.name);
    std::vector<std::string> all;
    std::error_code e;
    for (const auto& f : std::filesystem::directory_iterator(options.exe.parent_path() / L"packs" / L"drills", e)) {
        std::string name = textOf(f.path().stem());
        name = name.substr(0, name.find('-'));
        if (std::filesystem::exists(dataFolder / pathOf(name + ".map"), e) && std::find(all.begin(), all.end(), name) == all.end()) all.push_back(name);
    }
    return all.empty() ? "" : all[std::random_device{}() % all.size()];
}

bool App::startAim(const Order& o) {
    readAimChoices();
    size_t at = 0;
    const std::string id = aimOf(o, &at);
    std::string file;
    const auto s = aimNamed(id, &file);
    if (!s) return notify(id.empty() ? "This set is over." : "There is no aim scenario called " + id + "."), false;
    AimDrill::Choices c;
    c.file = file;
    const std::string key = file.empty() ? id : file;
    c.shootsBack = aim.back.contains(id);
    c.guard = settings.aimGuard > 0;
    c.rank = std::clamp(int(settings.aimRank), 0, 8);
    c.strafes = strafesNow();
    c.level = aim.fixed.contains(id) ? aim.fixed[id] : aimScores(past(), key, c.shootsBack).level;
    for (size_t i = 1; i + 1 < o.words.size(); i++)
        if (o.words[i] == "level") c.level = std::clamp(std::atoi(o.words[i + 1].c_str()), 1, kAimLevels);
    if (s->floor == Scenario::OnMap) {
        c.map = mapNow(true);
        if (!c.map || c.map->places.defenders.empty()) return notify("This one needs a map with drills. ADD THEM TO MINE in MY FILES brings 470 of them."), false;
    }
    if (s->flow == Scenario::DashShot || s->flow == Scenario::Knives)
        if (!isJett()) notify("This one is made for Jett. Choose her in the COLLECTION.");
    aim.set = scenariosOf(o.words[0]).empty() ? "" : o.words[0];
    aim.at = at;
    aim.ended = false;
    startExercise(std::make_unique<AimDrill>(*s, c, level.world(), waysNow()));
    return true;
}

// Once per frame: what it was when it ended, and what comes next.
void App::pollAim() {
    AimDrill* x = aimDrill();
    if (!x) return;
    if (!x->ended()) {
        aim.ended = false;
        return;
    }
    const std::string key = x->source;
    if (!std::exchange(aim.ended, true)) {
        // the line of this run is written already
        aim.scores = aimScores(past(), key, x->choices.shootsBack, x->choices.level);
        aim.next = aimScores(past(), key, x->choices.shootsBack).level;
        aim.keysUp = false;
        rankedCheck = {};
        if (key == "ready") {
            const auto& r = x->result;
            const auto middle = [](std::vector<float> v) {
                if (v.empty()) return 0.f;
                std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
                return v[v.size() / 2];
            };
            const ReadyNow now{middle(r.reactions), middle(r.firstHeights), middle(r.firstSides), r.firsts, r.firstsMoving};
            rankedCheck.now = readyOf(past(), now, dayOf(wallNow()));
            rankedCheck.is = true;
            Context c = training.context;
            c.mode = "ready", c.source = "ready", c.help = "test";
            const std::string when = timeNow();
            writeResults(when, {readyLine(when, c, now, rankedCheck.now)});
        }
        aim.total = aim.at == 0 || aim.set.empty() ? x->points() : aim.total + x->points();
    }
    const bool go = pressed[VK_SPACE] || pressed[VK_RETURN];
    if (!go) aim.keysUp = true;
    if (!go || !std::exchange(aim.keysUp, false) || !playing() || x->played() <= 0) return;
    if (aim.set.empty()) return open(Order{"aim", {key}});
    const std::string set = aim.set;
    if (aim.at + 1 >= scenariosOf(set).size()) return open(Order{"aim", {set, "at", "0"}});
    open(Order{"aim", {set, "at", std::to_string(aim.at + 1)}});
}

void App::drawAim() {
    const AimDrill* x = aimDrill();
    if (!x) return;
    HudArt& art = gameHud.art;
    const float middle = art.width() / 2;
    if (x->black() > 0) art.rect({0, 0}, {art.width(), 1080}, {0, 0, 0, 1});
    if (const auto left = x->rhythm(); left && !x->ended()) {
        // it closes on the crosshair when the gun has settled
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float unit = art.unit();
        dl->AddCircle({screen.x / 2, screen.y / 2}, (18 + 46 * *left) * unit, (*left > 0 ? MenuKit::cream(.8f) : MenuKit::green()).packed(), 0, 2 * unit);
    }
    if (!x->ended()) return;
    const auto line = [&](float y, float points, const std::string& t, const HudColor& c) {
        const ImVec2 s = art.measure(HudArt::Medium, points, t);
        art.text(HudArt::Medium, points, {middle - s.x / 2, y}, t, c, {0, 0, 0, .6f});
    };
    const auto& all = aim.set.empty() ? std::vector<std::string>{} : scenariosOf(aim.set);
    const bool last = all.empty() || aim.at + 1 >= all.size(), hides = settings.aimScore == 2 || (settings.aimScore == 1 && !last);
    const auto& r = x->result;
    std::vector<std::string> facts;
    const int hits = r.head + r.body + r.leg;
    if (r.bullets) facts.push_back(whole(100.f * float(hits) / float(r.bullets)) + "% hit");
    if (r.firsts && !x->scenario.still) facts.push_back(std::to_string(r.firsts - r.firstsMoving) + " of " + std::to_string(r.firsts) + " first bullets standing");
    if (x->scenario.flow == Scenario::Hold)
        if (const auto own = x->reaction()) {
            facts.push_back(whole(*own * 1000) + " ms to react");
            if (const auto e = x->edge()) facts.push_back(whole(*e) + " cm off the edge, yours is " + whole(*own * 540 * x->scenario.pace.at(x->choices.level)));
        }
    if (r.deaths) facts.push_back(std::to_string(r.deaths) + (r.deaths == 1 ? " death" : " deaths"));
    std::string text;
    for (const std::string& f : facts) text += (text.empty() ? "" : "    ") + f;
    constexpr float kWide = 900, kTop = 330, kTall = 262;
    art.rect({middle - kWide / 2, kTop}, {kWide, kTall}, MenuKit::dark(.9f));
    art.rect({middle - kWide / 2, kTop}, {4, kTall}, x->good() >= 1 ? MenuKit::green() : MenuKit::cream(.5f));
    line(kTop + 18, 13, x->card.title + "    level " + std::to_string(x->choices.level) + (all.empty() ? "" : "    " + std::to_string(aim.at + 1) + " of " + std::to_string(all.size())), MenuKit::cream(.7f));
    if (rankedCheck.is) {
        static constexpr const char* kSays[]{"YOUR NORMAL IS NOT KNOWN YET", "PLAY", "WARM UP MORE", "COME BACK LATER"};
        line(kTop + 46, 34, kSays[rankedCheck.now.verdict], rankedCheck.now.verdict == Ready::Play ? MenuKit::green() : rankedCheck.now.verdict == Ready::Later ? MenuKit::red() : MenuKit::cream());
        const auto& why = rankedCheck.now.why;
        line(kTop + 104, 12, rankedCheck.now.verdict == Ready::Unknown ? "Check " + std::to_string(rankedCheck.now.before + 1) + " of the 5 that say what is normal for you" : why.empty() ? "You shoot as you usually do. It says nothing about winning." : why[0] + (why.size() > 1 ? ". " + why[1] : ""), MenuKit::cream(.8f));
        if (rankedCheck.now.goodMinutes) line(kTop + 168, 12, "Your shots usually get worse after " + std::to_string(*rankedCheck.now.goodMinutes) + " minutes of training in one day", MenuKit::cream(.7f));
    } else if (!hides) {
        line(kTop + 46, 34, whole(x->points()), MenuKit::cream());
        const bool best = aim.scores.runs > 1 && x->points() >= aim.scores.best && aim.scores.last.size() > 1;
        line(kTop + 104, 12, best ? "Your best so far" : aim.scores.last.size() > 1 ? "Best " + whole(aim.scores.best) + "    average " + whole(aim.scores.mean) : "The first run of this level", best ? MenuKit::green() : MenuKit::cream(.7f));
    } else line(kTop + 60, 14, "The score is hidden", MenuKit::cream(.5f));
    line(kTop + 136, 12, text, MenuKit::cream(.85f));
    const std::string advice = x->advice();
    if (!rankedCheck.is) line(kTop + 168, 14, advice, MenuKit::cream());
    const auto& again = settings.keys.t[ActRestart];
    std::string keys = all.empty() ? "SPACE: once more" : last ? "SPACE: the whole set again" : "SPACE: next";
    if (!aim.fixed.contains(x->scenario.id) && aim.next != x->choices.level) keys += ", at level " + std::to_string(aim.next);
    if (!all.empty()) keys += "        " + std::string(keyName(again[0] ? again[0] : again[1])) + ": this one again";
    line(kTop + 222, 11.5f, keys, MenuKit::cream(.6f));
}

// ---- the page

void App::aimPage() {
    kit.beginList("aim", MenuKit::kUnderSubtabs);
    std::optional<Order> opens;
    aimRows(opens);
    kit.endList();
    if (opens) open(*opens);
}

void App::aimRows(std::optional<Order>& opens) {
    readAimChoices();
    (void)aimNamed("", nullptr);  // looks at the folder of mine
    if (aim.draft) return makerRows(opens);
    kit.section("SETS");
    for (const AimSet& a : aimSets()) {
        ImGui::PushID(a.id.c_str());
        float seconds = 0;
        for (const std::string& id : a.has)
            if (const Scenario* s = scenarioNamed(id)) seconds += s->seconds;
        if (kit.actions(a.title, std::to_string(a.has.size()) + " scenarios, " + std::to_string(int(seconds) / 60) + ":" + std::to_string(100 + int(seconds) % 60).substr(1), {"PLAY"}) == 0) opens = Order{"aim", {a.id}};
        ImGui::PopID();
    }
    std::vector<const Scenario*> left;
    for (const Scenario& s : scenarios()) left.push_back(&s);
    const auto row = [&](const Scenario& s, const std::string& key) {
        ImGui::PushID(key.c_str());
        const bool back = aim.back.contains(s.id);
        const size_t n = past().lines().size() + 1;
        auto& known = aim.known[key + (back ? "+" : "")];
        if (std::exchange(known.first, n) != n) known.second = aimScores(past(), key, back);
        const AimScores& now = known.second;
        const int lvl = aim.fixed.contains(s.id) ? aim.fixed[s.id] : now.level;
        const std::string detail = "level " + std::to_string(lvl) + (now.runs && settings.aimScore < 2 ? ", best " + whole(now.best) + ", average " + whole(now.mean) : now.runs ? ", " + std::to_string(now.runs) + " runs" : "");
        const int press = kit.actions(s.title, detail, {"PLAY", aim.open == key ? "LESS" : "MORE"});
        if (press == 0) opens = Order{"aim", {key}};
        if (press == 1) aim.open = aim.open == key ? "" : key;
        if (aim.open == key) scenarioRows(s, key, now);
        ImGui::PopID();
    };
    for (const Group& g : kGroups) {
        std::vector<const Scenario*> now, others;
        for (const Scenario* s : left) (g.is(*s) ? now : others).push_back(s);
        left = others;
        if (now.empty()) continue;
        kit.section(g.title);
        for (const Scenario* s : now) row(*s, s->id);
    }
    kit.section("MINE");
    std::filesystem::path doomed;
    for (const auto* item : aim.mine.items()) {
        if (!item->error.empty()) {
            kit.note(item->name + " cannot be used. " + item->error);
            continue;
        }
        Scenario s = item->thing;
        s.id = textOf(item->file.stem());
        row(s, item->name);
        if (aim.open != item->name) continue;
        ImGui::PushID(item->name.c_str());
        const int press = kit.buttons({"CHANGE IT", "DELETE"});
        ImGui::PopID();
        if (press == 0) aim.draft = s, aim.draftFile = item->file;
        if (press == 1) doomed = item->file;
    }
    if (kit.buttons({"MAKE A NEW ONE"}) == 0) {
        Scenario s;
        s.mine = true;
        s.title = "My scenario";
        s.near_ = {12, 12}, s.far_ = {20, 20};
        s.move = Scenario::Strafes;
        s.par = 25;
        aim.draft = s;
        aim.draftFile.clear();
    }
    kit.section("IN ALL OF THEM");
    int rank = int(settings.aimRank), score = int(settings.aimScore);
    std::vector<std::string> ranks;
    for (const auto& r : kRanks) ranks.push_back(r.name);
    if (kit.dropdown("They Strafe Like", rank, ranks, "As real people of that rank, from your file of strafes. Without enough of them there, as a made-up person of that rank.")) settings.aimRank = float(rank);
    const auto real = strafesNow();
    kit.note(!aim.strafesError.empty() ? "strafes.paths cannot be used. " + aim.strafesError : real && real->enough(rank) ? "They use " + std::to_string(real->ranks[size_t(rank)].size()) + " real fights of " + ranks[size_t(rank)] + "." : "There are " + std::to_string(real ? real->ranks[size_t(std::clamp(rank, 0, 8))].size() : 0) + " of 50 real fights of " + ranks[size_t(rank)] + ", so they strafe like a made-up one.");
    if (kit.dropdown("Score", score, {"Show it", "Hide it until the set is over", "Always hide it"})) settings.aimScore = float(score);
    kit.onOff("Spam Click Guard", settings.aimGuard, "After two quick misses the screen goes black for a moment.");
    textRows();
    if (!doomed.empty()) {
        std::error_code e;
        std::filesystem::rename(doomed, std::filesystem::path(doomed).replace_extension(L".deleted"), e);
        aim.mine.soon();
    }
}

// Under one of them: what to do, its level, its scores and who it was made after.
void App::scenarioRows(const Scenario& s, const std::string& key, const AimScores& now) {
    const Card c = cardFor(s.id, s.title);
    std::string todo;
    for (const std::string& t : c.advice.todo) todo += (todo.empty() ? "" : ". ") + t;
    if (!todo.empty()) kit.note(todo + ".");
    if (!c.advice.avoid.empty()) kit.note("Easy mistake: " + c.advice.avoid + ".");
    int level = aim.fixed.contains(s.id) ? aim.fixed[s.id] : 0;
    bool changed = false;
    if (kit.dropdown("Level", level, {"By itself, from my results", "1", "2", "3", "4", "5"}, "By itself: a good run goes up one, and a bad one goes down.")) {
        if (level) aim.fixed[s.id] = level;
        else aim.fixed.erase(s.id);
        changed = true;
    }
    if (s.move == Scenario::Strafes && s.floor == Scenario::Open) {
        bool back = aim.back.contains(s.id);
        if (kit.onOff("He Shoots Back", back, "He fires when he stops. If he kills you it counts a death, and the run goes on.")) {
            if (back) aim.back.insert(s.id);
            else aim.back.erase(s.id);
            changed = true;
        }
    }
    if (changed) saveAimChoices();
    if (!now.last.empty() && settings.aimScore < 2) {
        std::string last = "Your last runs at level " + std::to_string(now.level) + ": ";
        for (size_t k = 0; k < now.last.size(); k++) last += (k ? ", " : "") + whole(now.last[k]);
        kit.note(last + ".");
    }
    if (!s.makers.empty()) kit.note("Made after the KovaaK's scenarios of " + s.makers + ".");
    if (!s.mine && kit.buttons({"MAKE ONE LIKE THIS"}) == 0) {
        aim.draft = s;
        aim.draft->mine = true;
        aim.draft->title = s.title + ", mine";
        aim.draftFile.clear();
    }
    (void)key;
}

// One that I make: every number of it.
void App::makerRows(std::optional<Order>& opens) {
    Scenario& s = *aim.draft;
    kit.section("MY SCENARIO");
    char title[61]{};
    copyLabel(title, s.title);
    if (kit.text("Name", title, sizeof title)) s.title = title;
    int move = int(s.move), counts = int(s.counts), gun = s.gun;
    std::vector<std::string> moves(std::begin(kMoveWords), std::end(kMoveWords)), guns;
    for (int k = 0; k < kBotGuns; k++) guns.push_back(thingName(k));
    const bool pool = s.flow == Scenario::Pool || s.flow == Scenario::Around;
    if (pool && kit.dropdown("They", move, moves)) s.move = Scenario::Move(move);
    if (kit.dropdown("What Counts", counts, {"Time on him", "Damage", "Kills", "Kills, less for every miss"})) s.counts = Scenario::Counts(counts), s.beam = s.counts == Scenario::TimeOn;
    if (kit.dropdown("My Gun", gun, guns)) s.gun = gun;
    kit.slider("Seconds", s.seconds, 10, 300, 0);
    // the first number is of level 1, and the other one of level 5
    const auto both = [&](const char* name, const char* harder, Range& r, float least, float most, int decimals, const char* hint = nullptr) {
        const bool same = r.from == r.to;
        if (kit.slider(name, r.from, least, most, decimals, hint) && same) r.to = r.from;
        if (aim.levels) kit.slider(harder, r.to, least, most, decimals);
    };
    kit.onOff("Harder With Each Level", aim.levels, "Shows a second number for each thing: the one of level 5. Off, all the levels are the same.");
    if (pool) both("Enemies at Once", "At Level 5", s.alive, 1, 10, 0);
    both("Nearest", "At Level 5 ", s.near_, 3, 60, 0, "Metres.");
    both("Farthest", "At Level 5  ", s.far_, 3, 60, 0, "Metres.");
    if (pool) both("To Each Side", "At Level 5   ", s.spread, 2, 180, 0, "Degrees. 180 is all around you.");
    both("Speed", "At Level 5    ", s.pace, .1f, 2, 2, "1 is somebody who runs with a rifle.");
    both("Seconds He Stays", "At Level 5     ", s.shows, 0, 10, 1, "0: until he dies.");
    if (s.flow == Scenario::Hold) {
        both("Shortest Wait", "At Level 5      ", s.waitsLeast, 0, 60, 1, "Seconds before somebody comes.");
        both("Longest Wait", "At Level 5       ", s.waitsMost, 0, 60, 1);
        static constexpr const char* kActs[]{"Runs Across", "Comes Out and Turns Back", "Steps Out", "Walks", "Crouched", "Only a Shoulder", "Jumps Out and Back", "Nobody Comes"};
        for (size_t k = 0; k < s.acts.size(); k++) kit.slider(kActs[k], s.acts[k], 0, 10, 0, k ? nullptr : "How often, next to the others.", "Never");
        kit.slider("From How Many Sides", s.sides, 1, 2);
        kit.slider("How Many Come", s.together, 1, 3);
    }
    kit.onOff("Only Heads Count", s.heads);
    kit.onOff("I Stand Still", s.still);
    kit.slider("Bullets Before a Pause", s.burst, 0, 10, nullptr, "No pause");
    if (s.burst) kit.slider("The Pause", s.rests, .1f, 3, 1, "Seconds.");
    kit.slider("A Good Result", s.par, 1, 150, 0, "Kills, seconds on him, or hundreds of damage. From here on the level goes up.");
    const int press = kit.buttons({"SAVE", "SAVE AND PLAY", "CANCEL"});
    if (press == 2) return aim.draft.reset();
    if (press < 0) return;
    settleScenario(s);
    if (!aim.levels)
        for (Range* r : {&s.alive, &s.near_, &s.far_, &s.spread, &s.pace, &s.shows, &s.waitsLeast, &s.waitsMost}) r->to = r->from;
    std::error_code e;
    const auto folder = rootFolder() / L"scenarios";
    if (aim.draftFile.empty()) {
        const std::string name = fileNameFor(s.title);
        for (int n = 1;; n++) {
            aim.draftFile = folder / pathOf(name + (n > 1 ? "-" + std::to_string(n) : "") + ".scenario");
            if (!std::filesystem::exists(aim.draftFile, e)) break;
        }
    }
    if (!saveText(aim.draftFile, scenarioText(s))) return notify("The scenario could not be saved in the folder \"scenarios\".");
    aim.mine.soon();
    if (press == 1) opens = Order{"aim", {textOf(aim.draftFile.filename())}};
    aim.draft.reset();
}
