// The deathmatch in the program, the burst limit, and the ammo and abilities that each training keeps for itself.
#include "app/app.h"
#include "trainer/deathmatch.h"
#include <algorithm>

using namespace trainer;

bool App::startGame(const Order& o) {
    const auto data = mapNow(true);
    if (!data || !waysNow()) return notify("This map is not ready for it yet. Try again in a moment."), false;
    Deathmatch::Setup s;
    s.teams = o.words.size() > 1 && o.words[1] == "team";
    s.enemies = int(settings.dmEnemies);
    s.kills = s.teams ? 100 : int(settings.dmKills);
    s.minutes = int(settings.dmMinutes);
    // in the plan of today it lasts as long as its part
    if (const Day& d = program.day; d.run && d.goes && !d.run->over() && d.run->now().kind == "deathmatch") s.minutes = std::max(1, int(std::ceil(d.run->left() / 60)));
    const PlanDrill::Team t = teamNow();
    s.habits = t.habits, s.rank = t.rank, s.armor = t.armor, s.shoots = t.shoots;
    startExercise(std::make_unique<Deathmatch>(std::move(s), data, level.world(), waysNow()));
    return true;
}

Deathmatch* App::deathmatch() const { return watch || editor ? nullptr : dynamic_cast<Deathmatch*>(drill.get()); }

void App::gameRows(const std::string& map, std::optional<Order>& opens) {
    kit.section("DEATHMATCH");
    kit.note("Real people of the rank you chose, who fight each other as much as you. No abilities. What went wrong is told at the end.");
    kit.slider("Enemies", settings.dmEnemies, 1, 13, 0, "Fourteen players, as in VALORANT, is the heaviest thing in this program. With fewer of them it runs better on a slow PC.");
    kit.slider("Kills to Win", settings.dmKills, 5, 100, 0);
    kit.slider("Time", settings.dmMinutes, 2, 30, 0, nullptr, nullptr, " min");
    const int press = kit.buttons({"PLAY ALONE", "FIVE AGAINST FIVE"});
    if (press >= 0) opens = Order{"deathmatch", {map, press ? "team" : "free"}};
}

// At the end: the places, and what cost the most.
void App::drawGame() {
    const Deathmatch* d = deathmatch();
    if (!d || !d->ended()) return;
    HudArt& art = gameHud.art;
    const auto all = d->standing();
    constexpr float kWide = 560, kRow = 26, kTop = 250;
    const size_t many = std::min<size_t>(all.size(), 14);
    const float x = art.width() / 2 - kWide / 2, tall = 96 + float(many) * kRow + 62;
    art.rect({x, kTop}, {kWide, tall}, MenuKit::dark(.9f));
    art.rect({x, kTop}, {kWide, 3}, d->ended()->won ? MenuKit::green() : MenuKit::red());
    art.text(HudArt::Title, 30, {x + 28, kTop + 18}, d->ended()->won ? "VICTORY" : "DEFEAT", MenuKit::cream());
    art.text(HudArt::Medium, 13, {x + 28, kTop + 62}, d->ended()->with, MenuKit::cream(.7f));
    for (size_t k = 0; k < many; k++) {
        const float y = kTop + 96 + float(k) * kRow;
        const bool me = all[k].first < 0;
        if (me) art.rect({x + 12, y - 2}, {kWide - 24, kRow - 2}, MenuKit::green(.18f));
        art.text(HudArt::Regular, 12, {x + 28, y}, std::to_string(k + 1) + "    " + d->nameOf(all[k].first), me ? MenuKit::green() : MenuKit::cream(.85f));
        const std::string n = std::to_string(all[k].second);
        art.text(HudArt::Medium, 12, {x + kWide - 40 - art.measure(HudArt::Medium, 12, n).x, y}, n, me ? MenuKit::green() : MenuKit::cream(.85f));
    }
    if (!training.reports.empty())
        if (const Mistake m = training.reports.back().mistake(); m != NoMistake) art.text(HudArt::Medium, 12.5f, {x + 28, kTop + tall - 52}, mistakeText(m), MenuKit::cream());
    art.text(HudArt::Regular, 11, {x + 28, kTop + tall - 26}, "SPACE: once more.  Every fight is in the menu, in REPORT.", MenuKit::cream(.6f));
}

void App::pollGame() {
    const Deathmatch* d = deathmatch();
    if (!d || !d->ended()) {
        gameKeys = false;
        return;
    }
    const bool go = pressed[VK_SPACE] || pressed[VK_RETURN];
    if (!go) gameKeys = true;
    if (!go || !std::exchange(gameKeys, false) || !playing() || (program.day.goes && program.day.run && program.day.run->enough())) return;
    open(Order{"deathmatch", {textOf(level.name), d->setup().teams ? "team" : "free"}});
}

// ---- the burst limit

// Before each bullet: after so many of them the gun stops until the trigger is let go.
bool App::burstAllows(bool wants) {
    if (!wants) burstShots = 0;
    const int most = int(settings.burstLimit);
    if (!most || !wants || burstShots < most || !drill || watch || editor) return true;
    if (settings.burstFar <= 0) return false;
    // up close one sprays: with somebody in sight nearer than ten metres there is no limit
    const Vec3 eye = player.pos + Vec3{0, 0, player.eye};
    return std::any_of(bots.list.begin(), bots.list.end(), [&](const Bot& b) { return b.alive && !b.ally && flatDistance(b.j.pos, player.pos) < 1000 && level.world().sees(eye, b.j.pos + Vec3{0, 0, 120}); });
}

// ---- the ammo and the abilities of each training

std::string App::choiceKey() const {
    const Exercise* x = exercise();
    if (!x || aimDrill()) return {};
    return x->mode == "training" ? x->source : x->mode;
}

void App::readChoices() {
    if (std::exchange(choices.read, true)) return;
    std::string text;
    if (!readWholeFile(rootFolder() / L"scenarios" / L"modes.txt", text)) return;
    eachLine(text, [&](int, std::string_view l) {
        Words w(l);
        const std::string key = w.word();
        const int ammo = w.number<int>(), endless = w.number<int>();
        if (w.good()) choices.of[key] = {std::clamp(ammo, 0, 2), endless != 0};
        return true;
    });
}

// Once per frame: a training brings its own, and what is changed while it is played stays with it. Outside of them, everything as it was.
void App::pollChoices() {
    const std::string key = choiceKey();
    if (key != choices.now) {
        keepChoices();
        readChoices();
        if (!key.empty()) {
            choices.home = {int(settings.drillAmmo), settings.endlessAbilities > 0};
            if (const auto i = choices.of.find(key); i != choices.of.end()) settings.drillAmmo = float(i->second.first), settings.endlessAbilities = i->second.second;
        }
        choices.now = key;
        choices.was = {int(settings.drillAmmo), settings.endlessAbilities > 0};
    }
}

// What was changed goes to its file, and the settings are again the ones of always.
void App::keepChoices() {
    if (choices.now.empty()) return;
    const std::pair<int, bool> is{int(settings.drillAmmo), settings.endlessAbilities > 0};
    if (is != choices.was) {
        choices.of[choices.now] = is;
        std::string t;
        for (const auto& [key, v] : choices.of) t += key + " " + std::to_string(v.first) + " " + (v.second ? "1" : "0") + "\n";
        if (!test.on) saveText(rootFolder() / L"scenarios" / L"modes.txt", t);
    }
    settings.drillAmmo = float(choices.home.first);
    settings.endlessAbilities = choices.home.second;
    choices.now.clear();
}
