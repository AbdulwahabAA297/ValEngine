// Starting a training, what it needs in each frame, its films and its results. The rules are in exercise.h and in the classes that come from it.
#include "app/app.h"
#include "trainer/drill_extra.h"
#include "trainer/lesson.h"
#include "trainer/room.h"
#include "trainer/route_drill.h"
#include "trainer/spot_drill.h"
#include <chrono>
#include <cmath>

using namespace trainer;

namespace {
    constexpr size_t kFilms = 12;
}

Exercise* App::anyExercise() const { return dynamic_cast<Exercise*>(drill.get()); }
trainer::Exercise* App::exercise() const {
    Exercise* x = anyExercise();
    return x && !x->isDrill() ? x : nullptr;
}

const History& App::past() {
    if (!program.history.valid())
        program.history = std::async(std::launch::async, [folder = rootFolder() / L"results"] {
            auto h = std::make_shared<History>();
            h->read(folder);
            return h;
        }).share();
    return *program.history.get();
}

const std::map<std::string, Known>& App::levelsFor(const std::string& kind, const std::string& source, const std::string& key) {
    Guides::Worked& w = guides.levels[kind + '/' + source];
    const size_t n = past().lines().size() + 1;
    if (std::exchange(w.from, n) != n) w.levels = levelsOf(past(), kind, source, key);
    return w.levels;
}

std::shared_ptr<const Ways> App::waysNow() const { return ways.valid() ? ways.get() : nullptr; }

std::optional<Grade> App::fixedLevel() const { return settings.trainLevel > 0 ? std::optional(Grade(int(settings.trainLevel) - 1)) : std::nullopt; }

// In the place that is open now. False: it could not, and the notice says why.
bool App::startOrder(const Order& o) {
    if (const auto done = command(o)) return *done;
    if (!startOf(o)) {
        // in the plan of today, the next one comes
        if (Day& d = program.day; d.run && d.goes && !d.run->over() && std::exchange(d.opening, false)) dayNext(true);
        return false;
    }
    program.day.started = o.text();
    return true;
}

bool App::startOf(const Order& o) {
    const auto tell = [&](const std::string& why) {
        guides.notice = why;
        guides.noticeAt = time;
        chat.say(ChatLog::Channel::Warning, why, time);
        return false;
    };
    const Target t = targetOf(o, rootFolder());
    if (o.kind == "drill") return playDrill(t.file), true;
    if (o.kind == "route") {
        Route r;
        std::string error;
        if (!loadRoute(r, t.file, error) || !settleRoute(r, level.world(), error)) return tell("This route cannot be played. " + error);
        const std::string name = textOf(t.file.filename());
        auto x = std::make_unique<RouteDrill>(std::move(r), name, level.world(), waysNow(), levelsFor("angle", name, "angle"), fixedLevel());
        if (x->route().attack) dressRoute(*x);
        startExercise(std::move(x));
        return true;
    }
    // lessons that are a training of their own
    if (o.kind == "lesson" && !o.words.empty()) {
        static const std::map<std::string, std::string> kAlso{{"strafers", "nyx-vandal-duel"}, {"op-hold", "real-or-bait"}, {"op-dash", "shot-dash-shot"}};
        if (const auto i = kAlso.find(o.words[0]); i != kAlso.end()) return startAim(Order{"aim", {i->second}});
    }
    if (o.kind == "lesson" && !o.words.empty()) {
        const std::string part = o.words.size() > 1 ? o.words[1] : "demo";
        if (const auto spot = jettLesson(o.words[0], level.world())) {
            if (!isJett()) notify("Choose Jett in the COLLECTION: this lesson is about her abilities.");
            auto x = std::make_unique<SpotDrill>(std::vector<Spot>{*spot}, "Room.spots", level.world(), nullptr, spot->clear, std::map<std::string, Known>{}, part == "test" ? Grade::Test : Grade::Learn, "lesson", o.words[0]);
            x->demo = part == "demo";
            x->counts = part == "test";
            startExercise(std::move(x));
            return true;
        }
        const auto& all = lessons();
        if (std::none_of(all.begin(), all.end(), [&](const LessonInfo& l) { return o.words[0] == l.id; })) return tell("There is no lesson called " + o.words[0] + ".");
        startExercise(std::make_unique<LessonDrill>(o.words[0], part == "test" ? Part::Test : part == "practice" ? Part::Practice : Part::Demo, level.world()));
        return true;
    }
    if (o.kind == "spots") return startSpots(o);
    if (o.kind == "situation") return startSituation(o);
    if (o.kind == "hold") return startHold(o);
    if (o.kind == "training") return startMode(o);
    if (o.kind == "aim") return startAim(o);
    if (o.kind == "deathmatch") return startGame(o);
    return tell(t.why.empty() ? "This cannot be opened yet." : t.why);
}

void App::startExercise(std::unique_ptr<Exercise> e) {
    editor.reset();
    drillFile.clear();
    closeFilm();
    dropCast();
    if (!e->gun()) returnGun();
    drill = std::move(e);
    given = {};
    Exercise& x = *exercise();
    changeMatch(&x.plan());
    drillTitle = x.card.title;
    standAtStart();
    freshVisit();
    guides.next = {};
    ui.menuOpen = ui.shopOpen = false;
    // the demo of a lesson says what it does while it does it
    if (settings.showCards > 0 && !x.shownBy()) showCard();
}

// Each round of a training may begin somewhere else.
void App::standAtStart() {
    const Exercise* x = exercise();
    if (!x) return;
    level.start = {};
    level.start.pos = x->plan().start + Vec3{0, 0, 1};
    level.startYaw = x->plan().yaw;
    if (crowd()) life = crowd()->startLife(), mended = 0;
    player = previousPlayer = shown = level.start;
    yaw = level.startYaw;
    pitch = 0;
}

void App::showCard() {
    const Exercise* x = exercise();
    if (x) guides.card = x->card;
    else if (drill) {
        const auto* defense = dynamic_cast<const DefenseDrill*>(drill.get());
        DrillPlan p;
        if (!loadPlan(p, drillFile)) return;
        guides.card = Card{"drill", p.fullTitle(), adviceOf(p, adviceFor({defense != nullptr, p.spike.has_value(), p.site, p.seconds, p.atOnce})), {}};
    }
    guides.cardWaits = true;
}

// Once per frame, before anything moves. The card closes with a click, the space bar or Enter; F1 brings it back.
void App::cardKeys() {
    const auto press = [&](int key) {
        const bool is = pressed[size_t(key)];
        return !std::exchange(guides.down[size_t(key)], is) && is;
    };
    const bool opens = press(VK_F1), any = pressed[VK_LBUTTON] || pressed[VK_SPACE] || pressed[VK_RETURN];
    if (guides.card) {
        if (test.on && elapsed() > 1) guides.card.reset();
        if (!any) guides.cardWaits = false;
        else if (!guides.cardWaits && !ui.menuOpen && ui.focused) {
            guides.card.reset();
            triggerReleased = false;
        }
    } else if (opens && drill && !ui.menuOpen && !watch) showCard();
    if (watch && watch->film && !ui.menuOpen && press(VK_RETURN)) return closeFilm();
    if (ui.menuOpen || watch) return;
    if (press(VK_F7)) retryRound();
    if (press(VK_F8)) keepPixel();
    if (press(VK_F9) && guides.draft) markAngle();
    if (press(VK_F10)) keepSpot();
}

Recorder::Me App::meNow() const {
    Recorder::Me me;
    me.feet = player.pos;
    me.vel = player.vel;
    me.eye = player.eye;
    me.height = player.height;
    me.yaw = yaw;
    me.pitch = pitch;
    me.onGround = player.onGround;
    me.alive = life > 0;
    me.reloading = hand != 2 && weapon.ready() && weapon.reloading();
    me.bullets = weapon.ready() ? weapon.bullets : 0;
    me.scope = hand != 2 && weapon.ready() && weapon.hasScope() ? weapon.aiming() : 1;
    return me;
}

bool App::isShown() const {
    Exercise* x = exercise();
    return (x && x->shownBy()) || (test.on && test.action == "walk" && exercise());
}

// Only for the tests: goes along a route as it is meant to be done.
bool App::walksByItself(Command& c) {
    auto* route = dynamic_cast<RouteDrill*>(drill.get());
    valid = held = clicked = {};
    c = {};
    if (!route || route->wait() > 0 || route->ended()) return true;
    const auto next = route->next();
    const size_t i = next ? *next : route->route().angles.size() - 1;
    const Vec3 eye = player.pos + Vec3{0, 0, player.eye}, to = route->route().angles[i].stand;
    Vec3 look = route->angles().head(i);
    bool fires = false;
    for (const Bot& b : bots.list)
        if (b.alive && level.world().sees(eye, b.j.pos + Vec3{0, 0, bots.head(b)})) look = b.j.pos + Vec3{0, 0, bots.head(b)}, fires = true;
    yaw += std::remainder(yawTo(eye, look) - yaw, 6.28318531f) * std::min(1.f, dt * 14);
    pitch += (pitchTo(eye, look) - pitch) * std::min(1.f, dt * 14);
    c.walk = true;
    if (!fires && flatDistance(player.pos, to) > 15) {
        const float way = yawTo(player.pos, to) - yaw;
        c.forward = std::cos(way);
        c.side = std::sin(way);
    }
    valid[ActFire] = fires && offFrom(eye, yaw, pitch, look).whole() < .6f && std::fmod(elapsed(), .4) < .12;
    return true;
}

// The demo of a lesson plays with the same keys, and nobody else does meanwhile.
bool App::puppetPlays(Command& c) {
    Exercise* lesson = exercise();
    Puppet* hands2 = lesson ? lesson->shownBy() : nullptr;
    if (test.on && test.action == "walk" && !hands2) return lesson && walksByItself(c);
    if (!hands2) return false;
    valid = held = clicked = {};
    c = {};
    jumpRequested = false;
    if (lesson->wait() > 0 || lesson->ended()) return true;
    const Puppet::Does d = hands2->step(level.world(), meNow(), lesson->remaining(), dt);
    yaw = d.yaw;
    pitch = std::clamp(d.pitch, -1.553f, 1.553f);
    c.forward = d.forward;
    c.side = d.side;
    c.walk = slowly = d.walk;
    c.crouch = d.crouch;
    jumpRequested = d.jump;
    valid[ActFire] = held[ActFire] = d.fire;
    if (d.pressed >= 0) clicked[size_t(ActAbilityC + d.pressed)] = true;
    if (d.down >= 0) valid[size_t(ActAbilityC + d.down)] = held[size_t(ActAbilityC + d.down)] = true;
    return true;
}

// ---- the films

int App::thingInHand() const {
    if (abilityInHand()) return kAbilityThing;
    return hand == 2 ? int(kKnifeThing) : int(gunInHand());
}

void App::startFilm() {
    guides.film.start(textOf(level.name), agentName());
}

void App::stepFilm() {
    Film& f = guides.film;
    if (!f.isGoing()) return;
    Film::Body me;
    me.feet = player.pos;
    me.yaw = yaw;
    me.pitch = pitch;
    me.height = player.height;
    me.alive = life > 0;
    me.scoped = hand != 2 && weapon.ready() && weapon.aiming() > .5f;
    me.inAir = !player.onGround;
    me.silent = slowly;
    me.thing = thingInHand();
    std::tie(me.life, me.armour) = lifeAndArmor();
    me.slot = AgentPool::kPlayer;
    std::vector<Film::Body> them;
    them.reserve(bots.list.size());
    for (const Bot& b : bots.list) {
        Film::Body q;
        q.feet = b.j.pos;
        q.yaw = b.yaw;
        q.pitch = b.motion.pitch;
        q.height = b.j.height;
        q.alive = b.alive;
        q.scoped = b.zoomed;
        q.inAir = !b.j.onGround;
        q.thing = b.bare ? int(kNothing) : int(b.gun);
        q.life = std::min(100.f, b.life);
        q.armour = std::max(0.f, b.life - 100);
        q.slot = b.agent;
        q.ally = b.ally;
        if (b.alive)
            if (const AgentBody* a = botRenderer.agents.at(b.agent)) q.agent = a->file;
        them.push_back(std::move(q));
    }
    f.step(me, them, kStep);
    if (const Spike* s = drill ? drill->spike() : nullptr) f.spike(s->pos(), 0, drill->attacks(), 0);
}

// Kept for the page REPORT, and in the folder "rounds" for a while.
void App::endFilm(bool won, const std::string& how) {
    Guides::Kept k;
    k.match = guides.film.finish(won, how);
    k.whos = guides.film.whos;
    k.slots = guides.film.slots;
    guides.films.push_back(k);
    while (guides.films.size() > kFilms) guides.films.pop_front();
    if (!k.match || settings.keepRounds <= 0 || test.on) return;
    std::string stamp = timeNow().substr(0, 19);
    for (char& c : stamp)
        if (c == ':' || c == 'T') c = '-';
    std::thread([m = k.match, folder = rootFolder() / L"rounds", stamp] {
        saveText(folder / (stamp + ".match"), matchText(*m));
        // two weeks, unless it was kept by giving it another name
        std::error_code e;
        const auto old = std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * 14);
        for (const auto& f : std::filesystem::directory_iterator(folder, e))
            if (f.path().extension() == L".match" && f.path().filename().wstring().starts_with(L"20") && f.last_write_time(e) < old) std::filesystem::remove(f.path(), e);
    }).detach();
}

// In this same place: the training waits behind, and another round begins when one comes back. slots: empty for a real match
void App::openFilm(std::shared_ptr<const Match> match, const std::array<int, kSeats>* slots, int round, double ms, int seat, const std::string& name) {
    if (!match) return;
    auto s = std::make_unique<Stage>();
    s->viewer = std::make_unique<Viewer>(Match(*match), name);
    s->film = true;
    s->saved = true;
    if (slots) s->slots = *slots;
    s->casts = !slots;
    Viewer& v = *s->viewer;
    v.open(round);
    v.seek(ms);
    v.look(seat);
    v.speed = 2;  // half of the real one: to see what happened
    watch = std::move(s);
    bots.pilot = nullptr;
    bots.list.clear();
    bots.shots.clear();
    bots.rise();
    spikeView.update(nullptr, false, hasSound ? &sound : nullptr, spikeEar());
    ui.menuOpen = false;
}

void App::closeFilm() {
    if (!watch || !watch->film) return;
    leaveEyes();
    if (watch->casts) botRenderer.agents.cast({});
    watch.reset();
    gameHud.clear();
    impacts.clear();
    bots.list.clear();
    bots.pilot = editor ? static_cast<BotPilot*>(&editor->rehearsal) : drill.get();
    if (drill) respawn();
    else backToStart();
}

// The seconds before a fight ended, from my eyes or from the ones of who was in it.
void App::seeFight(size_t report, const Fight& f, bool his) {
    const size_t skipped = training.reports.size() - std::min(training.reports.size(), guides.films.size());
    if (report < skipped || report - skipped >= guides.films.size()) return;
    const Guides::Kept& k = guides.films[report - skipped];
    if (!k.match) return;
    const double end = (f.ended > f.began ? f.ended : f.began + 1) * 1000, from = std::max(0., std::max(end - 3000, f.began * 1000 - 1200));
    const int seat = his ? Film::seatOf(k.whos, f.who, f.began * 1000 + 30) : 0;
    openFilm(k.match, &k.slots, 0, from, seat == kNobody ? 0 : seat, "round");
}

// ---- a real player at the same angle, and then me

void App::findGhost(const Angle& a, bool mine) {
    const World& world = level.world();
    const auto view = [&world](const Vec3& eye, const Vec3& head) { return !world.raycast(eye, head).found; };
    if (mine) {
        for (size_t k = guides.films.size(); k-- > 0;) {
            const Guides::Kept& f = guides.films[k];
            if (!f.match) continue;
            const auto all = passesOf(*f.match, a.stand, a.enemy, view);
            const auto i = std::find_if(all.begin(), all.end(), [](const Pass& p) { return p.me; });
            if (i != all.end()) return openFilm(f.match, &f.slots, i->round, i->ms - 1800, i->seat, "round");
        }
        guides.notice = "You have not come past this angle in the last rounds.";
        guides.noticeAt = time;
        return;
    }
    if (guides.ghost.valid()) return;
    std::vector<std::filesystem::path> files;
    for (const MatchList::Row& r : matchList.rows())
        if (r.head.error.empty() && r.head.map == textOf(level.name) && files.size() < 8) files.push_back(r.file);
    guides.notice = files.empty() ? "There is no match of this map in the folder \"matches\" yet." : "Looking for somebody who came past here, in " + std::to_string(files.size()) + (files.size() == 1 ? " match." : " matches.");
    guides.noticeAt = time;
    if (files.empty()) return;
    guides.ghost = std::async(std::launch::async, [files, stand = a.stand, enemy = a.enemy, view] {
        Guides::Ghost best;
        for (const auto& f : files) {
            auto m = std::make_shared<Match>();
            std::string why;
            if (!loadMatch(*m, f, why)) continue;
            for (const Pass& p : passesOf(*m, stand, enemy, view)) {
                if (p.me) continue;
                if (!best.match || p.off + p.away * .01f < best.pass.off + best.pass.away * .01f) best = {m, p, m->fighters[size_t(p.seat)].label};
                break;
            }
        }
        return best;
    });
}

void App::pollGhost() {
    if (!guides.ghost.valid() || guides.ghost.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    const Guides::Ghost g = guides.ghost.get();
    if (!g.match) {
        guides.notice = "Nobody came past this angle in the matches of this map.";
        guides.noticeAt = time;
        return;
    }
    if (watch || editor) return;
    openFilm(g.match, nullptr, g.pass.round, g.pass.ms - 1800, g.pass.seat, "match");
}

// ---- my marks

void App::loadPixels() {
    const std::string map = textOf(level.name);
    if (guides.pixelsOf == map) return;
    guides.pixelsOf = map;
    guides.pixels.clear();
    std::string text, error;
    if (readWholeFile(rootFolder() / L"pixels" / pathOf(map + ".pixels"), text)) readPixels(guides.pixels, text, error);
}

void App::savePixels() {
    if (!saveText(rootFolder() / L"pixels" / pathOf(guides.pixelsOf + ".pixels"), pixelsText(guides.pixels))) notify("The mark could not be saved in the folder \"pixels\".");
}

void App::keepPixel() {
    if (!level.hasMap || level.isBackdrop || editor) return;
    loadPixels();
    guides.pixels.push_back({"Mark " + std::to_string(guides.pixels.size() + 1), player.pos, yaw / kDegree, pitch / kDegree});
    savePixels();
    notify("Kept: where you stand and where you aim. Its name is in TRAIN, MY MARKS.");
}

void App::notify(const std::string& notice) {
    guides.notice = notice;
    guides.noticeAt = time;
}

// ---- making a route: stand where one peeks from, aim at the place, F9

void App::newRoute() {
    Route r;
    r.title = "My route";
    r.map = textOf(level.name);
    guides.draft = r;
    guides.draftFile.clear();
    ui.menuOpen = false;
    notify("Stand where you peek from, aim at the floor or the wall where somebody would stand, and press F9. Each press is one angle.");
}

void App::markAngle() {
    Route& r = *guides.draft;
    const Vec3 eye = player.pos + Vec3{0, 0, player.eye}, look = heading(yaw, pitch);
    const RayHit h = level.world().raycast(eye, eye + look * 9000, true);
    if (!h.found) return notify("There is nothing there to stand on.");
    Vec3 at = eye + look * (9000 * h.t);
    if (h.n.z < .7f) {
        at = at + Vec3{h.n.x, h.n.y, 0} * 45;
        const RayHit floor = level.world().raycast(at, at - Vec3{0, 0, 600}, true);
        if (!floor.found) return notify("Nobody can stand there.");
        at.z -= 600 * floor.t;
    }
    const auto feet = rest(level.world(), at, 45, 80);
    if (!feet) return notify("Nobody can stand there.");
    Angle a;
    a.id = r.freshId();
    a.stand = player.pos;
    a.enemy = *feet;
    a.callout = calloutAt(*feet);
    r.angles.push_back(a);
    saveDraft();
    notify("Angle " + std::to_string(r.angles.size()) + ". Its name and its \"why\" are in TRAIN, ROUTES.");
}

void App::saveDraft() {
    Route& r = *guides.draft;
    if (r.angles.empty()) return;
    const auto folder = rootFolder() / L"routes";
    if (guides.draftFile.empty()) {
        const std::string name = fileNameFor(mapName(level.name) + " " + r.title);
        std::error_code e;
        for (int n = 1;; n++) {
            guides.draftFile = folder / pathOf(name + (n > 1 ? "-" + std::to_string(n) : "") + ".route");
            if (!std::filesystem::exists(guides.draftFile, e)) break;
        }
    }
    if (!saveText(guides.draftFile, routeText(r))) notify("The route could not be saved in the folder \"routes\".");
    guides.routes.soon();
}

// From the places of the drill that is open.
void App::routeFromDrill() {
    DrillPlan p;
    if (drillFile.empty() || !loadPlan(p, drillFile)) return;
    const auto w = waysNow();
    if (!w) return;
    Route r = routeFrom(p, level.world(), *w);
    if (r.angles.empty()) return notify("This drill has no places marked.");
    const auto file = rootFolder() / L"routes" / pathOf(fileNameFor(mapName(level.name) + " " + p.fullTitle()) + ".route");
    if (!saveText(file, routeText(r))) return notify("The route could not be saved in the folder \"routes\".");
    guides.routes.soon();
    startOrder({"route", {textOf(file.filename())}});
}

// What a training asks is answered with 1, 2 and 3, which then do not change the weapon; or with R.
void App::answerKeys() {
    Exercise* x = exercise();
    const Exercise::Question* q = x && playing() ? x->asks() : nullptr;
    if (!q) {
        answersUp = false;
        return;
    }
    int choice = -2;
    if (q->choices.empty()) {
        if (std::exchange(pressed['R'], false)) choice = -1;
    } else
        for (size_t k = 0; k < q->choices.size() && k < 9; k++)
            if (std::exchange(pressed['1' + k], false)) choice = int(k);
    if (choice == -2) answersUp = true;
    else if (std::exchange(answersUp, false)) x->answers(choice);
}

void App::drawQuestion() {
    const Exercise* x = exercise();
    const Exercise::Question* q = x ? x->asks() : nullptr;
    if (!q) return;
    HudArt& art = gameHud.art;
    std::string line;
    for (size_t k = 0; k < q->choices.size(); k++) line += (k ? "          " : "") + std::to_string(k + 1) + "   " + q->choices[k];
    const float wide = std::max(art.measure(HudArt::Medium, 15, q->text).x, art.measure(HudArt::Medium, 15, line).x) + 60, left = art.width() / 2 - wide / 2, y = 196, tall = line.empty() ? 52.f : 88.f;
    art.rect({left, y}, {wide, tall}, MenuKit::dark(.72f));
    art.rect({left, y}, {wide, 2}, MenuKit::green());
    art.text(HudArt::Medium, 15, {art.width() / 2 - art.measure(HudArt::Medium, 15, q->text).x / 2, y + 14}, q->text, MenuKit::cream());
    if (!line.empty()) art.text(HudArt::Medium, 15, {art.width() / 2 - art.measure(HudArt::Medium, 15, line).x / 2, y + 48}, line, MenuKit::green());
}
