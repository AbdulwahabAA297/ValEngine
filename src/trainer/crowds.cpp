// The drills in which several people fight (crowd_drill.h), for the program: their bodies and names, who kills whom, the abilities in the world, the gun one is
// given, and the fights of a match to play again.
#include "app/app.h"
#include "trainer/plan_drill.h"
#include "trainer/situation.h"
#include <algorithm>

using namespace trainer;

CrowdDrill* App::crowd() const { return watch || editor ? nullptr : dynamic_cast<CrowdDrill*>(drill.get()); }

// habits/enemies.habits, read once and again when it changes. Null: there is none, or it is wrong.
std::shared_ptr<const Habits> App::habitsNow() {
    const auto file = rootFolder() / L"habits" / L"enemies.habits";
    std::error_code e;
    const auto when = std::filesystem::last_write_time(file, e);
    if (e) return habits.now = nullptr;
    if (when == habits.when) return habits.now;
    habits.when = when;
    habits.now = nullptr;
    std::string text;
    auto h = std::make_shared<Habits>();
    if (!readWholeFile(file, text)) habits.error = "it could not be opened";
    else if (readHabits(*h, text, habits.error)) habits.now = h;
    return habits.now;
}

// The same drill with enemies who play like real people of that rank. Null: there is no file of habits with enough of them, and the bots stay as they always were.
std::unique_ptr<Drill> App::realDrill(const DrillPlan& plan, const std::filesystem::path& file) {
    const int rank = rankNow();
    const auto people = settings.realBots > 0 ? habitsNow() : nullptr;
    if (!people || !people->enough(rank)) return nullptr;
    return std::make_unique<PlanDrill>(plan, PlanDrill::Team{people, rank, settings.botsArmor > 0, settings.botsShoot > 0}, "drill", textOf(file.filename()), Card{}, level.world(), waysNow());
}

// ---- the gun of a training, which is not one of the two I carry

void App::lendGun(int thing) {
    if (!isGun(thing) || !hasWeapons) return;
    const std::string name = thingName(thing);
    if (!lent) lent = Lent{wantedWeapon, loadout, hand};
    if (wantedWeapon == name && hand != 2) return;
    if (!isCurrent(weaponFile(name))) return notify("The " + name + " was never read from your VALORANT. READ EVERYTHING in the main menu reads it.");
    use(name, std::string(skinInUse[name]), true);
}

void App::returnGun() {
    if (!lent) return;
    const Lent was = *lent;
    lent.reset();
    loadout = was.loadout;
    use(was.wanted, std::string(skinInUse[was.wanted]), true);
    hand = was.hand;
}

// ---- once per step

// The smokes of the training hide as the ones of Jett.
void App::stepUtility() {
    Exercise* c = watch || editor ? nullptr : anyExercise();
    stepEffects(c);
    if (!c) return;
    if (usesAbilities()) c->smokes(abilities->clouds);
    if (!usesAbilities()) level.veils().clear();
    for (const World::Veil& v : c->veils()) level.veils().push_back(v);
}

// ---- once per frame

void App::pollCrowd() {
    pollPlaces();
    pollFull();
    pollAim();
    pollPreaim();
    pollGame();
    pollChoices();
    pollDay();
    if (Exercise* x = exercise(); x && !watch) {
        // once in each round: then I may take out another one
        if (const auto g = x->gun(); g && (given.gun != *g || given.round != x->round())) lendGun(*g), given = {*g, x->round()};
        if (x->wantsDash() && usesAbilities()) abilities->slots[AbilityE].charges = abilities->slots[AbilityE].most;
        if (x->knives() && usesAbilities() && (x->holds() || (aimDrill() && !abilities->ultimate.active))) abilities->ultimate.now = abilities->ultimate.most;
    }
    CrowdDrill* c = crowd();
    if (!c) {
        bots.fells.clear();
        return;
    }
    for (const Bots::Fell& f : std::exchange(bots.fells, {})) {
        GameHud::Kill k{crowdFighter(f.by), crowdFighter(f.who), thingName(f.gun), f.head, f.wall};
        gameHud.killed(k, time);
        if (records() && guides.film.isGoing()) guides.film.died(f.who, f.by, f.gun, f.head, f.wall);
    }
    if (life > 0) return;
    if (const auto back = c->comesBack()) {
        // another life in the same round
        life = c->startLife();
        mended = 0;
        level.start.pos = back->feet + Vec3{0, 0, 1};
        level.startYaw = back->yaw;
        player = previousPlayer = shown = level.start;
        yaw = back->yaw;
        pitch = 0;
        bots.rise();
        refillAbilities();
        if (weapon.ready()) weapon.reset();
    }
}

GameHud::Fighter App::crowdFighter(int which) const {
    const CrowdDrill* c = crowd();
    if (!c || which < 0 || size_t(which) >= c->crowd()->size()) return {"", ""};
    const auto& m = c->crowd()->member(size_t(which));
    const AgentBody* a = botRenderer.agents.at(m.agent);
    GameHud::Fighter f{m.name.empty() ? (a ? nameOf(a->file) : tr("Bot")) : m.name, a ? a->file : ""};
    f.ally = m.team == 0;
    return f;
}

// The bodies of a match, each one in its place.
void App::castFor(const std::vector<std::string>& names) {
    std::vector<std::string> files;
    for (const std::string& n : names) files.push_back(agentFileOf(n));
    if (std::any_of(files.begin(), files.end(), [](const std::string& f) { return !f.empty(); })) botRenderer.agents.cast(files), castByDrill = true;
}

void App::dropCast() {
    if (std::exchange(castByDrill, false)) botRenderer.agents.cast({});
}

// ---- the fights of a match

bool App::startSituation(const Order& o) {
    const auto tell = [&](const std::string& why) {
        notify(why);
        return false;
    };
    const Target t = targetOf(o, rootFolder());
    auto match = std::make_shared<Match>();
    std::string error;
    if (!loadMatch(*match, t.file, error)) return tell("This match could not be opened. " + error);
    Marks marks;
    if (std::string text; readWholeFile(std::filesystem::path(t.file).replace_extension(L".marks"), text) && readMarks(marks, text, error)) addMarks(*match, marks);
    // "at-12-51000": the fight around that moment of round 12, as me
    if (int round = 0, ms = 0; std::sscanf(t.item.c_str(), "at-%d-%d", &round, &ms) == 2)
        for (trainer::Round& r : match->rounds) {
            if (r.number != round) continue;
            Situation q;
            q.id = t.item;
            q.who = match->me() == kNobody ? 0 : match->me();
            q.from = std::max(0, ms - 7000), q.until = ms + 200;
            q.title = "Round " + std::to_string(round);
            r.situations.push_back(q);
        }
    for (size_t r = 0; r < match->rounds.size(); r++)
        for (const Situation& q : match->rounds[r].situations) {
            if (q.id != t.item) continue;
            const auto people = habitsNow();
            const std::string source = textOf(t.file.filename()) + "#" + q.id;
            auto x = std::make_unique<SituationDrill>(match, int(r), q, source, level.world(), waysNow(), people, int(settings.botsRank));
            std::vector<std::string> names;
            for (const auto& f : match->fighters) names.push_back(f.agent);
            startExercise(std::move(x));
            castFor(names);
            return true;
        }
    return tell("There is no fight called " + t.item + " in this match.");
}

// ---- the abilities of the enemies

// Of the ones of a drill, when its round begins: what they will use, and when.
void App::drawUses() {
    DrillPlan plan;
    effects.things.clear();
    effects.now.clear();
    effects.ms = 0;
    if (exercise() || drillFile.empty() || editor || !loadPlan(plan, drillFile) || plan.uses.empty()) return;
    if (training.retry && !effects.before.empty()) effects.things = effects.before;
    else {
        std::mt19937 rng(test.on ? 7u : std::random_device{}());
        effects.things = thingsOf(plan, rng);
    }
    effects.before = effects.things;
    effects.owners.clear();
    for (const DrillSpot& s : plan.spots) effects.owners.push_back(s.looksFrom());
}

void App::stepEffects(Exercise* x) {
    auto& e = effects;
    e.slow = 1;
    if (watch || editor || !drill) return;
    const bool own = !e.things.empty();
    if (!own && (!x || x->things().empty())) return;
    if (drill->wait() > 0 || (x && x->ended()) || !drill->news().text.empty()) return;
    if (own) {
        e.ms += double(kStep) * 1000;
        // who is dead throws nothing more
        std::erase_if(e.things, [&](const Object& o) {
            if (o.who < 0 || size_t(o.who) >= e.owners.size() || e.ms < o.begins() - 50 || e.ms > o.begins() + 50) return false;
            return std::none_of(bots.list.begin(), bots.list.end(), [&](const Bot& b) { return b.alive && !b.ally && flatDistance(b.j.pos, e.owners[size_t(o.who)]) < 900; });
        });
    }
    const double ms = own ? e.ms : x->thingsMs();
    const std::span<const Object> all = own ? std::span<const Object>(e.things) : x->things();
    const Effects::Step s = e.now.step(all, [&](const Object& o) { return own || x->isHostile(o); }, ms, level.world(), {player.pos, player.eye, yaw, pitch, life > 0}, kStep);
    if (own && level.hasMap)
        for (const World::Veil& v : veilsAt(all, ms)) level.veils().push_back(v);
    e.slow = s.slow;
    if (s.popped && x) x->flashed(s.blinded);
    if (s.blinded) drill->heard(player.pos);  // they come while I see nothing
    if (s.revealed) {
        drill->heard(player.pos);
        e.toldAt = time;
    }
    if (s.damage > 0 && life > 0) {
        life -= s.damage;
        measures.damageTaken += s.damage;
        gameHud.hurt(s.from, time);
        if (life <= 0) die(Body, {0, 0, 1});
    }
}

void App::drawEffects() {
    const auto& e = effects;
    HudArt& art = gameHud.art;
    if (watch || editor || !drill) return;
    if (const float w = e.now.white(); w > 0 && life > 0) art.rect({0, 0}, {art.width(), 1080}, {1, 1, 1, w});
    if (time - e.toldAt < 1.2) {
        const std::string t = "THEY KNOW WHERE YOU ARE";
        art.text(HudArt::Medium, 15, {art.width() / 2 - art.measure(HudArt::Medium, 15, t).x / 2, 300}, t, MenuKit::red(float(1 - (time - e.toldAt) / 1.2)), {0, 0, 0, .6f});
    }
}
