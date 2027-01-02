// The full match for the program: which real matches it is made of, the money in the weapon menu, the spike in my hands, and what it says at the end.
#include "app/app.h"
#include "trainer/hold_drill.h"
#include <algorithm>
#include <chrono>

using namespace trainer;
using namespace std::chrono_literals;

namespace {
    constexpr size_t kReads = 6;  // matches of one game: each one takes 25 MB
    std::string credits(int n) { return n >= 1000 ? std::to_string(n / 1000) + "," + std::to_string(1000 + n % 1000).substr(1) : std::to_string(n); }
    std::string plural(int n, const char* what) { return std::to_string(n) + ' ' + what + (n == 1 ? "" : "s"); }
    // The place that comes up the most: its name, and how many times.
    std::vector<std::pair<std::string, int>> counted(const std::vector<std::string>& all) {
        std::map<std::string, int> n;
        for (const std::string& s : all)
            if (!s.empty()) n[s]++;
        std::vector<std::pair<std::string, int>> r(n.begin(), n.end());
        std::stable_sort(r.begin(), r.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        return r;
    }
}

FullMatch* App::fullMatch() const { return watch || editor ? nullptr : dynamic_cast<FullMatch*>(drill.get()); }

// The matches are read in the background, and it starts when they are there. again: the id of the one to play again.
bool App::startFull(const std::string& again) {
    matchList.poll(matchesFolder(), time);
    if (!matchList.looked()) {
        full.waits = again.empty() ? "-" : again;
        return true;
    }
    full.waits.clear();
    std::vector<std::filesystem::path> files, mine;
    const auto who = RealRounds::Who(std::clamp(int(settings.fullWho), 0, int(RealRounds::kWho) - 1));
    for (const MatchList::Row& r : matchList.rows()) {
        if (!r.head.error.empty() || !r.head.whole || r.head.map != textOf(level.name)) continue;
        if (!again.empty() && r.head.id != again) continue;
        const bool met = !r.head.agent.empty();
        if (again.empty() && ((who == RealRounds::Met && !met) || (who == RealRounds::Strangers && met))) continue;
        files.push_back(r.file);
    }
    if (files.empty())
        return notify(again.empty() ? "There is no match of that kind on this map in the folder \"matches\" yet. Sightline makes them from your replays." : "That match is not in the folder \"matches\" any more."), false;
    std::shuffle(files.begin(), files.end(), std::mt19937(test.on ? 7u : std::random_device{}()));
    if (files.size() > kReads) files.resize(kReads);
    notify(files.size() == 1 ? "Reading the match." : "Reading " + std::to_string(files.size()) + " matches.");
    full.again = again;
    full.map = textOf(level.name);
    full.reading = std::async(std::launch::async, [files, who, one = !again.empty()] {
        auto r = std::make_shared<RealRounds>(one ? RealRounds::Anybody : who);
        for (const auto& f : files) {
            auto m = std::make_shared<Match>();
            std::string error;
            if (loadMatch(*m, f, error)) r->add(m);
        }
        return r;
    });
    return true;
}

// Once per frame.
void App::pollFull() {
    Full& f = full;
    if (!f.waits.empty() && matchList.looked()) startFull(f.waits == "-" ? "" : std::string(f.waits));
    else if (!f.waits.empty()) matchList.poll(matchesFolder(), time);
    if (f.reading.valid() && f.reading.wait_for(0s) == std::future_status::ready) {
        const auto rounds = f.reading.get();
        if (f.map == textOf(level.name) && !watch && !editor) {
            if (!rounds->count(true) || !rounds->count(false)) return notify("These matches have no whole round to play.");
            FullMatch::Setup s;
            s.enemies = std::clamp(int(settings.fullEnemies), 1, 5);
            s.mates = std::clamp(int(settings.fullMates), 0, 4);
            s.attacksFirst = settings.fullAttack > 0;
            const auto team = teamNow();
            s.habits = team.habits, s.rank = team.rank, s.shoots = team.shoots;
            if (!f.again.empty()) s.again = rounds->all().front().match;
            s.site = [this](const Vec3& ground) -> std::optional<bool> {
                if (!spikeView.isReady()) return {};
                if (full.sites.empty()) full.sites = spikeView.sites(textOf(level.name));
                if (full.sites.empty()) return {};
                return std::any_of(full.sites.begin(), full.sites.end(), [&](const BombSite& b) { return b.holds(ground); });
            };
            f.sites.clear();
            f.cast.reset();
            f.rifle = f.pistol = -1;
            f.told = -1;
            startExercise(std::make_unique<FullMatch>(rounds, s, level.world(), waysNow()));
            if (!lent) lent = Lent{wantedWeapon, loadout, hand};
        }
    }
    FullMatch* x = fullMatch();
    if (!x) return;
    // the people of this round
    if (x->real() && f.cast != x->real()->match) {
        f.cast = x->real()->match;
        std::vector<std::string> names;
        for (const auto& q : f.cast->fighters) names.push_back(q.agent);
        castFor(names);
    }
    Purse& p = x->purse;
    const bool free = playing() && !ui.shopOpen;
    if (x->buys()) {
        life = x->startLife();
        if (usesAbilities()) abilities->slots[AbilityC].charges = p.smokes, abilities->slots[AbilityQ].charges = p.updrafts;
        const auto press = [&](int key) {
            const bool is = pressed[size_t(key)];
            return !std::exchange(guides.down[size_t(key)], is) && is;
        };
        const bool back = press(VK_LEFT), next = press(VK_RIGHT);
        if (free && (back || next)) x->startsAt(next ? 1 : -1), standAtStart();
        if ((free && clicked[ActJump]) || (test.on && f.told < 0)) x->ready(), f.told = 0;
        jumpRequested = false;
        if (f.rifle != p.rifle || f.pistol != p.pistol) {
            // what I have in this round
            const bool big = isGun(p.rifle);
            loadout[0] = big ? thingName(p.rifle) : "";
            loadout[1] = thingName(p.pistol);
            const std::string best = loadout[big ? 0 : 1];
            f.rifle = p.rifle, f.pistol = p.pistol;
            use(best, std::string(skinInUse[best]), true);
        }
    } else if (!x->ended() && life > 0) {
        ui.shopOpen = false;
        if (usesAbilities()) p.smokes = abilities->slots[AbilityC].charges, p.updrafts = abilities->slots[AbilityQ].charges;
    } else if (x->canSkip() && free && clicked[ActJump]) x->skips();
}

// ---- the weapon menu

bool App::mayBuy(const std::string& name) {
    FullMatch* x = fullMatch();
    if (!x) return true;
    if (!x->buys()) return notify("You can buy before a round begins."), false;
    if (!x->purse.buy(thingOf(name))) return notify("You do not have the credits for it."), false;
    full.rifle = x->purse.rifle, full.pistol = x->purse.pistol;
    return true;
}

void App::drawPurse() {
    FullMatch* x = fullMatch();
    if (!x) return;
    Purse& p = x->purse;
    HudArt& art = kit.art;
    kit.middle(HudArt::Bold, 20, {kit.center(), 62}, "CREDITS  " + credits(p.credits), MenuKit::green());
    const struct { const char* id; std::string text; bool have; } tiles[] = {{"light", "LIGHT SHIELD  400", p.armor == 25}, {"heavy", "HEAVY SHIELD  1,000", p.armor == 50}, {"abilities", "ABILITIES  " + std::to_string(Purse::kSmokes * Purse::kSmoke + Purse::kUpdrafts * Purse::kUpdraft), p.smokes == Purse::kSmokes && p.updrafts == Purse::kUpdrafts}};
    constexpr ImVec2 kTile{250, 44};
    float left = kit.center() - 1.5f * kTile.x - 10;
    for (int k = 0; k < 3; k++) {
        const ImVec2 at{left, 96};
        bool over = false;
        const bool press = kit.zone(tiles[k].id, at, kTile, &over, HudArt::ShopHover, HudArt::ShopBuy);
        art.rect(at, kTile, tiles[k].have ? MenuKit::green(.35f) : HudColor{1, 1, 1, .08f + .08f * kit.warm()});
        kit.border(at, kTile, tiles[k].have ? MenuKit::green() : MenuKit::cream(.3f + .6f * kit.warm()));
        kit.middle(HudArt::Medium, 12, {at.x + kTile.x / 2, at.y + kTile.y / 2}, tiles[k].text, MenuKit::cream());
        left += kTile.x + 10;
        if (!press) continue;
        if (!x->buys()) notify("You can buy before a round begins.");
        else if (k == 2) p.abilities();
        else p.shield(p.armor == (k ? 50 : 25) ? 0 : k ? 50 : 25);
    }
}

// ---- the spike

// Before each step of the movement. True: I am planting it, crouched where I am.
bool App::holdPlant(Command& c) {
    FullMatch* x = fullMatch();
    if (!x || !valid[ActSpike] || ui.shopOpen || defuse.leaves >= 0 || !alive || !player.onGround || !x->canPlant(player.pos)) return false;
    if (defuse.since < 0) {
        defuse.since = 0;
        (hand == 2 ? knife : weapon).store(sound);
    }
    defuse.since += kStep;
    c.forward = c.side = 0;
    c.jump = false;
    c.crouch = true;
    x->plants(true);
    return true;
}

bool App::hudPlant() {
    FullMatch* x = fullMatch();
    if (!x || spikeHere()) return false;
    const bool can = alive && x->canPlant(player.pos);
    const auto& keys = settings.keys.t[ActSpike];
    if (can) gameHud.drawDefuse(keys[0] ? keys[0] : keys[1], x->planted() > 0 ? x->planted() : -1);
    return true;
}

// What there is of a full match over the image.
void App::drawFull() {
    const FullMatch* x = fullMatch();
    if (!x) return;
    HudArt& art = gameHud.art;
    const float middle = art.width() / 2;
    const auto line = [&](float y, float points, const std::string& text, const HudColor& color) {
        const ImVec2 s = art.measure(HudArt::Medium, points, text);
        art.text(HudArt::Medium, points, {middle - s.x / 2, y}, text, color, {0, 0, 0, .6f});
    };
    if (x->buys()) {
        const Purse& p = x->purse;
        std::string have = isGun(p.rifle) ? thingName(p.rifle) : thingName(p.pistol);
        have += p.armor == 50 ? ", heavy shield" : p.armor == 25 ? ", light shield" : ", no shield";
        line(150, 16, "ROUND " + std::to_string(x->roundNumber()) + (x->attacks() ? "    ATTACK" : "    DEFENSE"), MenuKit::cream());
        line(178, 12, have + "    " + credits(p.credits) + " credits left", MenuKit::cream(.85f));
        const auto& shop = settings.keys.t[ActShop];
        line(200, 11, std::string(keyName(shop[0] ? shop[0] : shop[1])) + " buys.  LEFT and RIGHT: another place to start, " + std::to_string(x->placeNumber()) + " of " + std::to_string(x->placesToStart()) + ".  SPACE starts.", MenuKit::cream(.7f));
    } else if (!x->ended()) {
        if (const auto at = x->dropped(); at && x->attacks()) drawHint({Hint::Floor, *at, {}, "SPIKE", 30});
        if (x->carries() && x->played() < 8) line(150, 12, "You have the spike. Hold the spike key on a site.", MenuKit::cream(.8f));
        if (x->canSkip()) line(200, 12, "Your team goes on. SPACE ends the round.", MenuKit::cream(.8f));
    }
    if (!x->matchOver()) return full.report.clear();
    if (full.report.empty()) full.report = fullReport(*x);
    constexpr float kWide = 820;
    float y = 300;
    const float tall = 96 + 30 * float(full.report.size());
    art.rect({middle - kWide / 2, y}, {kWide, tall}, MenuKit::dark(.88f));
    art.rect({middle - kWide / 2, y}, {4, tall}, x->matchWon() ? MenuKit::green() : MenuKit::red());
    const auto score = *x->score();
    line(y + 18, 22, std::string(x->matchWon() ? "VICTORY" : "DEFEAT") + "   " + std::to_string(score.first) + " - " + std::to_string(score.second), MenuKit::cream());
    y += 62;
    for (const std::string& t : full.report) line(y, 12.5f, t, MenuKit::cream(.9f)), y += 30;
    const auto& again = settings.keys.t[ActRestart];
    line(y + 4, 11, std::string(keyName(again[0] ? again[0] : again[1])) + " plays another one.", MenuKit::cream(.6f));
}

// Which push beat me the most, where I stood each time, and a better place.
std::vector<std::string> App::fullReport(const FullMatch& x) {
    std::vector<std::string> r, pushes, died;
    int onAttack = 0, wonOnAttack = 0, kills = 0, deaths = 0;
    const auto nameOfPlace = [&](const Vec3& p) { return calloutAt(p); };
    for (const FullMatch::Told& t : x.story()) {
        kills += t.kills;
        deaths += t.by.has_value();
        if (t.attacked) onAttack++, wonOnAttack += t.won;
        if (t.won || t.attacked) continue;
        const std::string way = t.met ? nameOfPlace(t.way) : "";
        pushes.push_back((t.site.empty() ? std::string("the same site") : t.site) + (way.empty() ? "" : " from " + way));
        if (t.by) died.push_back(nameOfPlace(t.me));
    }
    r.push_back(std::to_string(kills) + " kills, " + std::to_string(deaths) + " deaths" + (onAttack ? ". On attack you won " + std::to_string(wonOnAttack) + " of " + std::to_string(onAttack) : "") + ".");
    const auto most = counted(pushes);
    if (most.empty()) return r;
    r.push_back("The push that beat you the most: to " + most[0].first + ", " + plural(most[0].second, "round") + ".");
    std::string where;
    const auto places = counted(died);
    for (size_t k = 0; k < std::min<size_t>(places.size(), 3); k++) where += (k ? ", " : "") + places[k].first + " " + std::to_string(places[k].second);
    if (!where.empty()) r.push_back("You died in: " + where + ".");
    // a place of that site that fewer can see, and not where I died
    const std::string site = most[0].first.substr(0, most[0].first.find(' '));
    const Holds* file = holdsOfFile(textOf(level.name));
    const Hold* best = nullptr;
    for (const Holds* all : std::initializer_list<const Holds*>{file, &place.pro}) {
        if (!all || best) continue;
        for (const Hold& h : all->all) {
            if (h.mineOnly() || h.side != "defense" || h.site != site) continue;
            if (std::any_of(x.story().begin(), x.story().end(), [&](const FullMatch::Told& t) { return t.by && flatDistance(t.me, h.stand) < 500; })) continue;
            if (!best || h.watch.size() < best->watch.size()) best = &h;
        }
    }
    if (best) r.push_back("Try " + (best->title.empty() ? calloutAt(best->stand) : best->title) + " instead" + (best->why.empty() ? "." : ": " + best->why));
    return r;
}

// ---- the page

void App::fullRows(const std::string& map, std::optional<Order>& opens) {
    matchList.poll(matchesFolder(), time);
    kit.section("FULL MATCH: YOU AGAINST FIVE");
    int all = 0, mine = 0;
    for (const MatchList::Row& r : matchList.rows())
        if (r.head.error.empty() && r.head.whole && r.head.map == map) all++, mine += !r.head.agent.empty();
    kit.note("First to 13 rounds. They play rounds of real matches, in the same places at the same times, until they see you, hear you or lose somebody. " + (all ? std::to_string(all) + (all == 1 ? " match" : " matches") + " of this map, " + std::to_string(mine) + " of them yours." : std::string("There is no match of this map in the folder \"matches\" yet.")));
    int who = int(settings.fullWho);
    if (kit.dropdown("Against", who, {"Any team of my matches", "The enemies I meet", "Teams of matches I was not in"})) settings.fullWho = float(who);
    kit.slider("Enemies", settings.fullEnemies, 1.f, 5.f, 0);
    kit.slider("Teammates", settings.fullMates, 0.f, 4.f, 0, "They play the other side of the same rounds.", "None");
    kit.onOff("Begin on Attack", settings.fullAttack);
    if (kit.buttons({"PLAY"}, {}, all ? 0u : 1u) == 0) opens = Order{"training", {map, "full-match"}};
    int shown_ = 0;
    for (const MatchList::Row& r : matchList.rows()) {
        if (!r.head.error.empty() || !r.head.whole || r.head.map != map || r.head.agent.empty() || shown_ >= 8) continue;
        shown_++;
        ImGui::PushID(r.head.id.c_str());
        if (kit.actions("Match of " + r.head.date.substr(0, 10), std::to_string(r.head.score[0]) + " - " + std::to_string(r.head.score[1]), {"PLAY IT AGAIN"}) == 0) opens = Order{"training", {map, "full-match", r.head.id}};
        ImGui::PopID();
    }
}
