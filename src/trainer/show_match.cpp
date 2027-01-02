// A real match on the screen: the ten players, their shots and steps, the spike, whose eyes are borrowed, what is written over the image and the pages
// of the menu. Everything it shows comes from the file of the match; nobody decides anything.
#include "app/app.h"
#include "app/crosshair_view.h"
#include "trainer/valorant_guard.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <commdlg.h>
#include <shellapi.h>

using namespace trainer;

namespace {
    constexpr float kRad = .0174532925f;
    constexpr double kStepMs = 1000. / 128;
    constexpr double kWarmUp = 700;  // ms everybody moves before a moment that was jumped to, so that the legs are in the middle of a step
    constexpr float kSide = 120, kTopY = 172;

    std::string number(float v) { return std::to_string(int(std::lround(v))); }

    Player bodyOf(const Seen& s) {
        Player p;
        p.pos = s.feet;
        p.vel = s.vel;
        p.height = s.height;
        p.eye = s.eye();
        p.onGround = !s.inAir;
        p.groundZ = s.feet.z;
        return p;
    }

    Vec3 directionOf(float yaw, float pitch) { return {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)}; }

    std::filesystem::path pathFrom(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }
}

std::filesystem::path App::matchesFolder() const { return dataFolder.parent_path() / L"matches"; }
std::filesystem::path App::sharedFolder() const { return dataFolder.parent_path() / L"shared"; }

static std::filesystem::path reportFile(const std::filesystem::path& shared, const Viewer& v) {
    return shared / (pathFrom(v.file).stem().wstring() + L".check.txt");
}

// While the map loads, in the background.
void App::openMatch() {
    if (options.match.empty()) return;
    auto s = std::make_unique<Stage>();
    Match m;
    if (!loadMatch(m, options.match, s->error)) {
        watch = std::move(s);
        return;
    }
    if (!test.on && std::filesystem::path(m.map).wstring() != level.name) s->error = "It was played on another map.";
    else s->viewer = std::make_unique<Viewer>(std::move(m), textOf(options.match.filename()));
    watch = std::move(s);
}

// With the map, the people and the match ready. False: it cannot be shown.
bool App::startMatch() {
    Stage& s = *watch;
    if (!s.viewer) {
        message("This match could not be opened.\n\n" + s.error, "ValEngine", MB_ICONWARNING);
        return false;
    }
    Viewer& v = *s.viewer;
    bots.pilot = nullptr;
    bots.fixedSpots.clear();
    s.moments = momentsOf(v.match);
    s.said.assign(s.moments.size(), NotYet);
    if (std::ifstream f(reportFile(sharedFolder(), v), std::ios::binary); f && !test.on)
        s.said = saidIn(std::string(std::istreambuf_iterator<char>(f), {}), s.moments);
    s.keysUntil = time + 12;
    if (std::string text, why; readWholeFile(std::filesystem::path(options.match).replace_extension(L".marks"), text)) readMarks(s.marks, text, why);
    if (s.marks.match != v.match.id) s.marks = {v.match.id, {}};
    s.measuring = std::async(std::launch::async, [world = level.world(), &match = v.match, &stop = s.stop] { return measure(match, world, stop); });
    if (options.matchAt[0] >= 1) {
        v.open(int(options.matchAt[0]) - 1);
        if (options.matchAt[1] >= 0) v.seek(options.matchAt[1]);
    }
    if (test.on) {
        v.play.open(test.watchAt[0] > 0 ? int(test.watchAt[0]) - 1 : 0);
        v.seek(double(test.watchAt[1]) * 1000);
        if (test.watchAt[2] > 0) v.look(int(test.watchAt[2]) - 1);
        if (test.watchAt[3] > 0 && size_t(test.watchAt[3]) <= s.moments.size()) v.show(s.moments[size_t(test.watchAt[3]) - 1], level.world()), s.asking = int(test.watchAt[3]) - 1;
        s.names = true;
    }
    return true;
}

bool App::seatIsMine(int seat) const {
    const Match& m = watch->viewer->match;
    const int me = m.me();
    return m.fighters[size_t(seat)].team == (me == kNobody ? 1 : m.fighters[size_t(me)].team);
}

GameHud::Fighter App::matchFighter(int seat) const {
    if (seat == kNobody) return {"", ""};
    const Fighter& f = watch->viewer->match.fighters[size_t(seat)];
    const AgentBody* a = botRenderer.agents.at(watch->slots[size_t(seat)]);
    std::string face = a ? a->file : "";
    if (face.empty())
        for (const Agent& k : agents)
            if (sameName(k.name, f.agent) || sameName(k.file, f.agent)) face = k.file;
    GameHud::Fighter r{f.me ? "YOU" : f.label, face, f.me};
    r.ally = seatIsMine(seat);
    return r;
}

// Somebody is where the file says at this moment.
void App::placeSeat(int k, double ms, bool quiet) {
    const Viewer& v = *watch->viewer;
    Bot& b = bots.list[size_t(k)];
    const Seen s = v.play.at(k, ms);
    if (!s.there) {
        const Death* d = v.play.lastDeath(k, ms);
        if (!d) b.alive = b.exists = false;  // has left the match, or never was there
        else if (b.alive || !b.exists) {
            const auto& t = v.play.round().tracks[size_t(k)];
            const size_t i = Playback::firstAfter(t, d->ms);
            const Seen last = v.play.at(k, std::min(ms, double(d->ms) - 1));
            if (!b.alive) {
                b.j = bodyOf(last);
                b.j.pos = t.empty() ? Vec3{} : t[i ? i - 1 : 0].feet;
                b.yaw = b.motion.look = b.motion.feet = last.yaw;
                b.ant = b.j;
            }
            b.j.vel = {};
            // who dies in the air falls to the floor
            if (const RayHit floor = level.world().raycast(b.j.pos + Vec3{0, 0, 60}, b.j.pos - Vec3{0, 0, 1200}, true); floor.found)
                b.j.pos.z += 60 - 1260 * floor.t;
            const Vec3 from = d->killer == kNobody ? b.j.pos - directionOf(b.yaw, 0) : v.eyeOf(d->killer);
            const Vec3 way = b.j.pos - from;
            b.exists = true;
            bots.drop(b, d->head ? Head : Body, way * (1 / std::max(1.f, std::sqrt(dot(way, way)))), float(ms - d->ms) / 1000);
        }
        bots.follow(b, level.world(), b.j, settings.mov, true);
        return;
    }
    const bool comes = !b.alive;
    if (comes) {
        const int agent = b.agent, body = b.body;
        b = Bot{};
        b.agent = agent;
        b.body = body;
        b.alive = b.exists = true;
        b.motion.look = b.motion.feet = s.yaw;
        b.j = b.ant = bodyOf(s);
        b.before = b.motion;
    }
    b.life = s.health + s.armour;
    b.yaw = s.yaw;
    b.motion.pitch = s.pitch;
    b.bare = !isGun(s.thing);
    b.gun = b.bare ? BotGun::Classic : BotGun(s.thing);
    b.zoomed = s.scoped && !b.bare;
    b.crouched = s.crouched;
    b.plain = seatIsMine(k);
    const SpikeNow spike = v.play.spike(ms);
    b.defuses = spike.state == SpikeNow::Planted && spike.who == k;
    const auto& t = v.play.round().tracks[size_t(k)];
    const size_t i = Playback::firstAfter(t, ms);
    const bool silent = i && (t[i - 1].flags & Silent), leapt = i < t.size() && (t[i].flags & Leapt);
    bots.follow(b, level.world(), bodyOf(s), settings.mov, quiet || silent);
    if (const Vec3 d = b.j.pos - b.ant.pos; leapt || dot(d, d) > 200 * 200) b.ant = b.j;
}

// What happened in the last step: shots, hits and kills, seen and heard.
void App::matchEvents(double after, double until) {
    const Viewer& v = *watch->viewer;
    const Round& r = v.play.round();
    Playback::between(r.shots, after, until, [&](const trainer::Shot& x) {
        Bot& b = bots.list[size_t(x.who)];
        if (!isGun(x.thing) || !b.alive) return;
        const BotGun gun = BotGun(x.thing);
        b.gun = gun;
        b.bare = false;
        b.tFlash = 0;
        b.nShot++;
        const Seen s = v.play.at(x.who, x.ms);
        if (!s.there) return;
        const Vec3 from = s.feet + Vec3{0, 0, s.eye()}, way = x.known ? directionOf(x.yaw * kRad, x.pitch * kRad) : directionOf(s.yaw, s.pitch);
        const Vec3 d = from - camera.eye;
        const float away = std::max(1.f, std::sqrt(dot(d, d)));
        const bool held = seesHands() && x.who == v.seat;  // the gun in the hands is heard by itself
        if (held) watch->eyes.shots.push_back({std::atan2(way.y, way.x), std::asin(std::clamp(way.z, -1.f, 1.f))});
        if (!held && hasSound && size_t(gun) < botRenderer.shot.size()) sound.playDistant(botRenderer.shot[size_t(gun)], botRenderer.curves[int(gun)], away, sideOf(from, camera.eye),
            surfaceSounds.shotMuffle(detourTo(from, camera.eye)));
        bool body = false;
        for (const Blow& h : r.blows) body |= h.from == x.who && std::abs(h.ms - x.ms) < 20;
        if (bots.crosses && !body)
            for (const Touch& touch : bots.crosses(level.world(), from, way, 12000, gun).touches) {
                impacts.wall(from, way, touch, gunName(gun), "", nullptr);
                const Vec3 at = from + way * touch.dist, off = at - camera.eye;
                if (hasSound) surfaceSounds.impact(sound, touch.kind, touch.surface, std::sqrt(dot(off, off)), sideOf(at, camera.eye));
            }
    });
    Playback::between(r.blows, after, until, [&](const Blow& x) {
        if (x.from == kNobody) return;
        Bot& b = bots.list[size_t(x.to)];
        const Vec3 from = v.eyeOf(x.from), at = b.j.pos + Vec3{0, 0, x.region == 1 ? b.j.height - 20 : x.region == 2 ? 45.f : b.j.height * .66f}, d = at - from;
        const float away = std::max(1.f, std::sqrt(dot(d, d)));
        const Vec3 way = d * (1 / away);
        if (b.alive) bots.flinch(b, x.region == 1 ? Head : x.region == 2 ? Leg : Body, way);
        if (x.to == v.seat && !v.flies) gameHud.hurt(from, time);
        if (isGun(x.thing)) impacts.body(at - way * 18, way, x.region, false, settings.blood > 0, away, 1);
    });
    Playback::between(r.deaths, after, until, [&](const Death& x) {
        GameHud::Kill k{matchFighter(x.killer), matchFighter(x.victim), thingName(x.thing), x.head, x.wall};
        if (x.killer == kNobody || x.thing == kSpikeThing || x.thing == kFallThing) k.killer.name = x.thing == kSpikeThing ? "Spike" : x.thing == kFallThing ? "Fall" : "-";
        else if (x.thing == kAbilityThing) k.killer.name += " (ability)";
        for (const Death& d : r.deaths) k.inRound += d.killer == x.killer && d.killer != kNobody && d.killer != d.victim && d.ms <= x.ms;
        gameHud.killed(k, time);
    });
}

// Everybody in the place of this moment, after jumping to it.
void App::jumpToMoment() {
    Stage& s = *watch;
    Viewer& v = *s.viewer;
    v.jumped = false;
    if (bots.list.size() != size_t(kSeats)) bots.list.assign(size_t(kSeats), Bot{});
    for (int k = 0; k < kSeats; k++) {
        bots.list[size_t(k)] = Bot{};
        bots.list[size_t(k)].agent = s.slots[size_t(k)];
    }
    gameHud.clear();
    impacts.clear();
    if (std::exchange(s.round, v.play.index()) != v.play.index()) resetParts();
    spikeView.update(nullptr, false, hasSound ? &sound : nullptr, spikeEar());  // what it was making heard stops
    s.at = std::max(v.play.first() - kWarmUp, v.ms - kWarmUp);
    while (s.at < v.ms) stepMatch(true);
    s.spike.set(v.play, v.ms);
    bots.steps.clear();
}

void App::stepMatch(bool quiet) {
    Stage& s = *watch;
    const double before = s.at;
    s.at += kStepMs;
    for (int k = 0; k < kSeats; k++) {
        const AgentBody* a = botRenderer.agents.at(s.slots[size_t(k)]);
        bots.list[size_t(k)].body = a ? a->body : 0;
        placeSeat(k, s.at, quiet);
    }
    if (!quiet) matchEvents(before, s.at);
}

// Once per frame, instead of the player.
void App::watchFrame(bool isPlaying) {
    Stage& s = *watch;
    Viewer& v = *s.viewer;
    castAgents();
    Viewer::Input in;
    in.dt = isPlaying ? dt : 0;
    const float g = degreesPerCount(settings.sens, 1, 1) * kRad;
    in.yaw = std::remainder(v.yaw + mouseX * g, 6.28318531f);
    in.pitch = std::clamp(v.pitch - mouseY * g, -1.553f, 1.553f);
    const auto press = [&](int key) {
        const bool is = pressed[size_t(key)];
        return !std::exchange(s.down[size_t(key)], is) && is && isPlaying;  // the click that closed the menu is not one here
    };
    in.forward = float(valid[ActForward]) - float(valid[ActBack]);
    in.side = float(valid[ActRight]) - float(valid[ActLeft]);
    in.up = float(pressed['E']) - float(pressed['Q']);
    in.fast = pressed[VK_SHIFT];
    in.pause = press(VK_SPACE);
    in.back = press(VK_LEFT);
    in.on = press(VK_RIGHT);
    in.slower = press(VK_DOWN);
    in.faster = press(VK_UP);
    in.nextSeat = press(VK_LBUTTON);
    in.previousSeat = press(VK_RBUTTON);
    in.free = press('F');
    in.nextRound = press(VK_OEM_PERIOD) | press(VK_NEXT);
    in.previousRound = press(VK_OEM_COMMA) | press(VK_PRIOR);
    for (int k = 0; k < 10; k++)
        if (press('0' + (k + 1) % 10)) in.seat = k;
    const bool yes = press('Y'), no = press('N');
    if (press('H')) s.clean = !s.clean;
    if (press('T')) s.roster = !s.roster;
    if (press('K')) s.keysUntil = s.keysUntil > time ? 0 : time + 3600;
    if (press('M') && !s.film) markFight();
    if (press('R')) v.again(level.world());
    if (press('C') && !s.moments.empty()) askMoment(nextMoment());
    if (s.asking >= 0 && (yes || no)) v.seen ? answerMoment(yes ? Yes : No) : void();
    else if (no) s.names = !s.names;
    if (isPlaying) v.update(in, level.world());
    if (!v.moment) s.asking = -1;

    if (v.jumped) {
        s.eyes.shots.clear();
        s.eyes.item.clear();
    }
    if (!s.eyes.has.isOf(v.play.index(), v.seat))
        s.eyes.has.work(v.play, v.seat, [this](int thing) {
            const auto i = statsOf.find(thingName(thing));
            if (i == statsOf.end()) return Magazine{};
            const WeaponStats& w = i->second;
            return Magazine{w.magazine, w.reload.perBullet ? w.reload.intro + w.reload.duration * float(w.magazine) : w.reload.duration};
        });
    if (v.jumped) jumpToMoment();
    else {
        while (s.at < v.ms) stepMatch(false);
        s.spike.step(v.play, v.ms);
    }
    if (v.pace() > 2) bots.steps.clear();  // so many at once are only noise
    hearSteps(camera.eye);
    // whoever lends its eyes is not seen, as nobody sees itself
    for (int k = 0; k < kSeats; k++) {
        Bot& b = bots.list[size_t(k)];
        if (b.alive) b.exists = v.flies || k != v.seat;
    }
    if (s.measuring.valid() && s.measuring.wait_for(std::chrono::seconds(0)) == std::future_status::ready) s.measures = s.measuring.get();
    if (s.measures.done && !std::exchange(s.saved, true)) saveReport();
}

// The bodies of the agents of this match, as soon as they have been read.
void App::castAgents() {
    Stage& s = *watch;
    AgentPool& pool = botRenderer.agents;
    if (!botRenderer.isReady() || (s.film && !s.casts) || pool.known() == s.agentsKnown) return;
    s.agentsKnown = pool.known();
    std::vector<std::string> files(size_t(kSeats), "");
    for (const Agent& a : loadAgents(dataFolder / L"agents"))
        for (size_t k = 0; k < files.size(); k++)
            if (const std::string& name = s.viewer->match.fighters[k].agent; sameName(a.name, name) || sameName(a.file, name)) files[k] = a.file;
    if (std::any_of(files.begin(), files.end(), [](const std::string& f) { return !f.empty(); })) pool.cast(files);
}

void App::watchCamera() {
    Stage& s = *watch;
    const Viewer& v = *s.viewer;
    drawAlpha = std::clamp(1 - float((s.at - v.ms) / kStepMs), 0.f, 1.f);
    if (v.flies) {
        camera = {v.eye, v.yaw, v.pitch};
        return;
    }
    const Seen who = v.play.at(v.seat, v.ms);
    if (!who.there) {
        // lying on the floor where it died, looking where it looked
        camera = s.last;
        camera.eye = v.eyeOf(v.seat);
        camera.tilt = 0;
        return;
    }
    camera = {who.feet + Vec3{0, 0, who.eye()}, who.yaw, std::clamp(who.pitch, -1.553f, 1.553f)};
    if (who.scoped && isGun(who.thing))
        if (const auto stats = statsOf.find(thingName(who.thing)); stats != statsOf.end() && !stats->second.zoom.empty())
            camera.fovH = 2 * std::atan(std::tan(103 * .5f * kRad) / std::max(1.f, stats->second.zoom.front().magnification)) / kRad;
    s.last = camera;
    s.last.fovH = 103;
}

void App::seeMatchSpike(bool runs) {
    const Viewer& v = *watch->viewer;
    const SpikeNow now = v.play.spike(v.ms);
    if (now.state == SpikeNow::Dropped) {
        spikeView.show({now.at, 0});
        return;
    }
    SpikeView::Ear ear = spikeEar();
    ear.dt *= v.pace();
    spikeView.update(watch->spike.spike(), runs && !v.paused, hasSound ? &sound : nullptr, ear);
}

int App::nextMoment() const {
    const Stage& s = *watch;
    for (size_t i = 0; i < s.said.size(); i++)
        if (const size_t k = (size_t(s.asking + 1) + i) % s.said.size(); s.said[k] == NotYet) return int(k);
    return s.said.empty() ? -1 : 0;
}

void App::askMoment(int which) {
    Stage& s = *watch;
    if (which < 0 || size_t(which) >= s.moments.size()) return;
    s.asking = which;
    s.clean = false;
    s.viewer->show(s.moments[size_t(which)], level.world());
}

void App::answerMoment(int said) {
    Stage& s = *watch;
    s.said[size_t(s.asking)] = said;
    saveReport();
    if (std::find(s.said.begin(), s.said.end(), int(NotYet)) != s.said.end()) return askMoment(nextMoment());
    // all ten: the page with what comes next
    s.asking = -1;
    s.viewer->moment.reset();
    subpage[MatchPage] = 1;
    page = MatchPage;
    ui.menuOpen = true;
}

std::string App::matchReport() const {
    const Stage& s = *watch;
    return reportOf(s.viewer->match, s.viewer->file, options.version, s.moments, s.said, s.measures);
}

void App::saveReport() {
    std::error_code e;
    const auto folder = test.on ? test.folder : sharedFolder();
    std::filesystem::create_directories(folder, e);
    std::ofstream f(reportFile(folder, *watch->viewer), std::ios::binary);
    f << matchReport();
    if (!f.flush()) watch->notice = "The answers could not be saved in the folder \"shared\".";
}

// True: VALORANT is open, and this program closes.
bool App::closesForValorant() {
    if (test.on || now() < valorantLooked) return false;
    valorantLooked = now() + 3;
    if (!valorantIsOpen()) return false;
    if (editor) editor->save();
    sound.muteAll();
    ClipCursor(nullptr);
    message("VALORANT is open. To keep your account safe, this program is never open at the same time.\n\nClose VALORANT and open this again.", "ValEngine", MB_ICONINFORMATION);
    return true;
}

// ---- over the image

void App::drawWatchHud() {
    Stage& s = *watch;
    const Viewer& v = *s.viewer;
    HudArt& art = gameHud.art;
    gameHud.begin(ImGui::GetIO().DisplaySize, time);
    const Seen who = v.play.at(v.seat, v.ms);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    if (!v.flies && who.there) {
        const bool scope = who.scoped && isGun(who.thing) && isSniper(BotGun(who.thing));
        const ImVec2 middle{screen.x / 2, screen.y / 2};
        if (seesHands()) hudCrosshair();
        else if (scope) {
            dl->AddLine({middle.x, 0}, {middle.x, screen.y}, IM_COL32(0, 0, 0, 200));
            dl->AddLine({0, middle.y}, {screen.x, middle.y}, IM_COL32(0, 0, 0, 200));
            drawScopeDot(dl, settings.crosshair().scope, middle, screen.y);
        } else drawCrosshair(dl, settings.crosshair().layerFor(false), middle, 0, 0, 0, 1, false);
    }
    nameProps();
    drawPeople();
    if (s.clean) return;

    // the score, who is alive and the clock
    const Round& r = v.play.round();
    const Match& m = v.match;
    GameHud::Top top;
    const int mine = m.me() == kNobody ? 1 : m.fighters[size_t(m.me())].team;
    top.mine.score = r.before[size_t(mine - 1)];
    top.theirs.score = r.before[size_t(2 - mine)];
    for (int k = 0; k < kSeats; k++) {
        if (!v.play.alive(k, v.ms)) continue;
        GameHud::Side& side = seatIsMine(k) ? top.mine : top.theirs;
        side.alive.push_back(matchFighter(k).face);
        side.lives.push_back(v.play.life(k, v.ms)[0] / 100);
    }
    const SpikeNow spike = v.play.spike(v.ms);
    top.spike = spike.state == SpikeNow::Planted;
    constexpr double kRound = 100;  // seconds
    top.clock = v.ms < 0 ? std::ceil(-v.ms / 1000) : std::max(0., kRound - v.ms / 1000);
    top.role = r.attackers == mine ? GameHud::Role::Attacker : GameHud::Role::Defender;
    top.now = time;
    gameHud.drawTop(top);
    gameHud.drawKills();
    gameHud.drawVersion(options.version);

    const float center = art.width() / 2;
    if (!v.flies) hudOfWatched(who);
    if (s.roster) drawRoster();
    drawTimeline();
    const auto toRight = [&](HudArt::Face face, float points, float x, float y, const std::string& text, const HudColor& color) {
        art.text(face, points, {x - art.measure(face, points, text).x, y}, text, color, {0, 0, 0, .7f});
    };
    // who it is, where in the round, and how fast
    constexpr float kLine = 1042;
    char speed[16];
    std::snprintf(speed, sizeof speed, "%gx", double(Viewer::kSpeeds[v.speed]));
    const std::string where = "ROUND " + std::to_string(r.number) + " OF " + std::to_string(m.rounds.size()) + "    " + (v.ms < 0 ? "-" : "") + clockText(std::fabs(v.ms)) + " / " + clockText(v.play.last()) + "    " + speed + (v.paused ? "    PAUSED" : "");
    art.text(HudArt::Medium, 12, {20, kLine}, where, v.paused ? MenuKit::green() : MenuKit::cream(.9f), {0, 0, 0, .7f});
    if (v.flies) art.text(HudArt::Title, 20, {20, kLine - 34}, "FREE CAMERA", MenuKit::cream(), {0, 0, 0, .7f});
    else {
        const Fighter& f = m.fighters[size_t(v.seat)];
        const std::string name = (f.me ? "YOU (" + f.label + ")" : f.label) + (!who.there ? "   dead" : who.thing == kSpikeThing ? "   the spike in the hands" : who.thing == kAbilityThing ? "   an ability in the hands" : "");
        art.rect({20, kLine - 30}, {3, 24}, seatIsMine(v.seat) ? MenuKit::green() : MenuKit::red());
        art.text(HudArt::Title, 20, {30, kLine - 34}, name, f.me ? MenuKit::green() : MenuKit::cream(), {0, 0, 0, .7f});
    }
    toRight(HudArt::Regular, 10, art.width() - 20, kLine + 3, s.film ? "ENTER back to the training     K keys     H hide everything" : "K keys     H hide everything     ESC menu", MenuKit::cream(.75f));
    if (time < s.keysUntil && s.asking < 0) {
        static constexpr std::pair<const char*, const char*> kKeys[]{{"SPACE", "stop and go on"}, {"LEFT  RIGHT", "5 seconds"}, {"UP  DOWN", "faster or slower"}, {"1 to 0, or click", "whose eyes"}, {"F", "fly, and back to the player"},
            {",  .", "round before, round after"}, {"T", "the players at the sides"}, {"N", "names over everybody"}, {"M", "mark this fight, to play it later"}, {"C", "check the match"}, {"K", "these keys"}};
        constexpr float kWide = 420, kRow = 24;
        const float tall = 20 + kRow * float(std::size(kKeys)), x = center - kWide / 2, top = 250;
        art.rect({x, top}, {kWide, tall}, MenuKit::dark(.78f));
        for (size_t k = 0; k < std::size(kKeys); k++) {
            art.text(HudArt::Medium, 12, {x + 18, top + 12 + kRow * float(k)}, kKeys[k].first, MenuKit::cream());
            art.text(HudArt::Regular, 11, {x + 170, top + 13 + kRow * float(k)}, kKeys[k].second, MenuKit::cream(.8f));
        }
    }
    if (!s.notice.empty() && !s.film) art.text(HudArt::Regular, 10, {20, kLine - 56}, s.notice, MenuKit::cream(.8f), {0, 0, 0, .7f});

    if (s.asking < 0) return;
    // the moment to look at, and its question
    const Moment& q = s.moments[size_t(s.asking)];
    constexpr float kAsk = 92, kTall = 106;
    const float wide = std::max(760.f, art.measure(HudArt::Medium, 15, q.question).x + 60), from = center - wide / 2;
    art.rect({from, kAsk}, {wide, kTall}, MenuKit::dark(.75f));
    art.rect({from, kAsk}, {wide, 3}, v.seen ? MenuKit::green() : MenuKit::cream(.5f));
    const auto middle = [&](HudArt::Face face, float points, float y, const std::string& text, const HudColor& color) {
        art.text(face, points, {center - art.measure(face, points, text).x / 2, y}, text, color);
    };
    middle(HudArt::Medium, 11, kAsk + 12, "MOMENT " + std::to_string(s.asking + 1) + " OF " + std::to_string(s.moments.size()) + "   " + q.title, MenuKit::cream(.7f));
    middle(HudArt::Medium, 15, kAsk + 38, q.question, MenuKit::cream());
    middle(HudArt::Medium, 13, kAsk + 72, v.seen ? "Y  yes          N  no          R  see it again" : "Wait, it stops by itself", v.seen ? MenuKit::green() : MenuKit::cream(.6f));
}

// The names over the heads, and simple shapes while the bodies have not been read yet.
void App::drawPeople() {
    const Stage& s = *watch;
    const Viewer& v = *s.viewer;
    HudArt& art = gameHud.art;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const SpikeNow spike = v.play.spike(v.ms);
    for (int k = 0; k < kSeats; k++) {
        const Seen p = v.play.at(k, v.ms);
        if (!p.there || (!v.flies && k == v.seat)) continue;
        const HudColor color = seatIsMine(k) ? MenuKit::green() : MenuKit::red();
        if (!botRenderer.isReady()) {
            const ImU32 line = color.packed();
            const auto join = [&](const Vec3& a, const Vec3& b) {
                ImVec2 x, y;
                if (onScreen(a, x) && onScreen(b, y)) dl->AddLine(x, y, line, 2);
            };
            constexpr int kSides = 10;
            for (const float high : {2.f, p.height * .5f, p.height - 4})
                for (int q = 0; q < kSides; q++) {
                    const float a = float(q) * 6.2831853f / kSides, b = float(q + 1) * 6.2831853f / kSides;
                    join(p.feet + Vec3{36 * std::cos(a), 36 * std::sin(a), high}, p.feet + Vec3{36 * std::cos(b), 36 * std::sin(b), high});
                    if (high < 3) join(p.feet + Vec3{36 * std::cos(a), 36 * std::sin(a), high}, p.feet + Vec3{36 * std::cos(a), 36 * std::sin(a), p.height - 4});
                }
            const Vec3 eye = p.feet + Vec3{0, 0, p.eye()};
            join(eye, eye + directionOf(p.yaw, p.pitch) * 120);
        }
        ImVec2 at;
        const bool me = v.match.fighters[size_t(k)].me;
        if (!(s.names || v.flies || me) || s.clean || !onScreen(p.feet + Vec3{0, 0, p.height + 22}, at)) continue;
        const std::string name = (me ? std::string("YOU") : v.match.fighters[size_t(k)].label) + (spike.state == SpikeNow::Carried && spike.who == k ? "  (spike)" : "");
        const float u = art.unit();
        art.text(HudArt::Medium, 11, {at.x / u - art.measure(HudArt::Medium, 11, name).x / 2, at.y / u - 18}, name, color, {0, 0, 0, .8f});
    }
    ImVec2 at;
    if ((s.names || v.flies) && !s.clean && spike.state == SpikeNow::Dropped && onScreen(spike.at + Vec3{0, 0, 40}, at))
        art.text(HudArt::Medium, 11, {at.x / art.unit() - 20, at.y / art.unit()}, "SPIKE", MenuKit::cream(), {0, 0, 0, .8f});
}

// ---- the menu over the match

void App::watchPage() {
    Stage& s = *watch;
    Viewer& v = *s.viewer;
    kit.sideTitle("WATCHING", s.film ? "YOUR ROUND" : mapTitle(level.name));
    if (s.film && kit.side("BACK TO THE TRAINING")) {
        closeFilm();
        ui.menuOpen = false;
        return;
    }
    if (kit.side(s.film ? "MAIN MENU" : "OTHER MATCHES")) go(L"Menu");
    if (!s.film && !sightlineFile().empty() && kit.side("SEE IT IN SIGHTLINE")) seeInSightline(v.match.id, v.play.round().number, v.ms);
    if (kit.side("QUIT GAME")) kit.ask("quit");
    kit.sideGap(18);
    if (kit.confirm("quit", "QUIT GAME", "Close ValEngine? Your settings and your answers are saved.", "QUIT")) ui.quit = true;
    int& sub = subpage[MatchPage];
    sub = std::clamp(sub, 0, 3);
    if (s.film) {
        sub = 2;
        kit.subtabs({"KEYS"}, 0);
    } else kit.subtabs({"ROUNDS", "CHECK", "KEYS", "FIGHTS"}, sub);
    kit.beginList(sub == 0 ? "rounds" : sub == 1 ? "check" : sub == 2 ? "keys" : "fights", MenuKit::kUnderSubtabs);
    if (sub == 3) return fightsPage();
    if (sub == 0) {
        const int me = v.match.me(), mine = me == kNobody ? 1 : v.match.fighters[size_t(me)].team;
        for (size_t i = 0; i < v.match.rounds.size(); i++) {
            const Round& r = v.match.rounds[i];
            int kills = 0;
            bool died = false;
            for (const Death& d : r.deaths) kills += me != kNobody && d.killer == me && d.victim != me, died |= d.victim == me;
            std::string detail = std::string(r.attackers == mine ? "attack" : "defense") + ", " + (r.winner == mine ? "won" : "lost") + " by " + r.how;
            if (me != kNobody) detail += ", " + std::to_string(kills) + (kills == 1 ? " kill" : " kills") + (died ? ", died" : "");
            ImGui::PushID(int(i));
            if (kit.actions("Round " + std::to_string(r.number) + "    " + std::to_string(r.before[size_t(mine - 1)]) + " - " + std::to_string(r.before[size_t(2 - mine)]), detail, {"WATCH"}) == 0) {
                v.moment.reset();
                s.asking = -1;
                v.paused = false;
                v.open(int(i));
                ui.menuOpen = false;
            }
            ImGui::PopID();
        }
    } else if (sub == 1) {
        const size_t done = size_t(std::count_if(s.said.begin(), s.said.end(), [](int a) { return a != NotYet; }));
        kit.note("Each one plays by itself and stops at the moment. Answer with Y or N there, or here. " + std::to_string(done) + " of " + std::to_string(s.moments.size()) + " answered.");
        for (size_t i = 0; i < s.moments.size(); i++) {
            ImGui::PushID(int(i));
            static constexpr const char* kAnswers[]{"", "yes", "NO"};
            const int press = kit.actions(std::to_string(i + 1) + ".  " + s.moments[i].title, kAnswers[s.said[i]], {"SHOW", "YES", "NO"});
            if (press == 0) {
                askMoment(int(i));
                ui.menuOpen = false;
            } else if (press > 0) {
                s.said[i] = press == 1 ? Yes : No;
                saveReport();
            }
            ImGui::PopID();
        }
        kit.section("MEASURED BY THE PROGRAM");
        if (!s.measures.done) kit.note("Measuring every player in every round. It takes up to a minute.");
        else {
            for (const std::string& l : linesOf(s.measures)) kit.note(l);
            const auto wrong = wrongIn(s.measures);
            if (wrong.empty()) kit.note("All of it is as it should be.");
            for (const std::string& w : wrong) kit.note("WRONG: " + w);
        }
        kit.section("SEND IT");
        kit.note(s.notice.empty() ? "Copy the answers and paste them in the chat, with a picture of anything that looks wrong." : s.notice);
        const int press = kit.buttons({"COPY ANSWERS", "OPEN FOLDER"});
        if (press == 0) {
            ImGui::SetClipboardText(matchReport().c_str());
            s.notice = "Copied. Paste them in the chat with CTRL + V.";
        } else if (press == 1 && !ui.unattended) {
            saveReport();
            ShellExecuteW(window, L"open", sharedFolder().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    } else
        for (const char* l : {"SPACE: stop and go on", "LEFT and RIGHT: 5 seconds back or on", "UP and DOWN: faster or slower, from 0.1x to 4x", "1 to 5: the eyes of my team. 6 to 0: the eyes of the enemies",
                 "Left and right click: the next player and the one before", "F: free camera, and back to the player", "W A S D, E up, Q down, SHIFT faster: the free camera",
                 ", and .  (or PAGE UP and PAGE DOWN): the round before and the next one", "N: names over the heads", "T: the players at the sides", "M: mark this fight, to play it later", "K: the keys on the screen", "C: the next moment to check. Y yes, N no, R see it again", "H: hide everything that is written"})
            kit.note(l);
    kit.endList();
}

std::vector<Situation> App::situationsOf(int round) const {
    const Stage& s = *watch;
    std::vector<Situation> r = s.viewer->match.rounds[size_t(round)].situations;
    for (const Marks::One& o : s.marks.all)
        if (o.round == round + 1) r.push_back(o.what);
    std::stable_sort(r.begin(), r.end(), [](const Situation& a, const Situation& b) { return a.from < b.from; });
    return r;
}

// The last seconds, or the fight they are in: it ends with the next kill when one is about to come. It goes in a file next to the one of the match.
void App::markFight() {
    Stage& s = *watch;
    const Viewer& v = *s.viewer;
    Situation q;
    q.id = s.marks.nextId();
    q.mine = true;
    q.who = v.match.me() == kNobody ? v.seat : v.match.me();
    if (!v.flies && v.match.fighters[size_t(v.seat)].team != v.match.fighters[size_t(q.who)].team) q.who = v.seat;
    q.from = int(v.ms) - 2500;
    q.until = int(v.ms) + 1500;
    std::string how = "Round " + std::to_string(v.play.round().number) + ", " + clockText(std::max(0., v.ms));
    for (const Death& d : v.play.round().deaths)
        if (d.ms > v.ms - 2500 && d.ms < v.ms + 3000 && (d.victim == q.who || d.killer == q.who)) {
            const int other = d.victim == q.who ? d.killer : d.victim;
            q.until = d.ms + 200;
            if (other != kNobody) how = (d.victim == q.who ? "Killed by " : "Killed ") + v.match.fighters[size_t(other)].label + ", " + thingName(d.thing);
            break;
        }
    q.title = how;
    s.marks.match = v.match.id;
    s.marks.all.push_back({v.play.index() + 1, q});
    const bool kept = test.on || saveText(std::filesystem::path(options.match).replace_extension(L".marks"), marksText(s.marks));
    s.notice = kept ? "Marked: " + q.title + ". It is in the menu, under FIGHTS." : "The mark could not be saved next to the match.";
}

// The fights worth playing again, of every round.
void App::fightsPage() {
    Stage& s = *watch;
    Viewer& v = *s.viewer;
    kit.note("Fights marked by Sightline, and the ones you mark with M while watching. PLAY puts you in the middle of one: everybody does what they really did until you change it.");
    bool any = false;
    for (size_t k = 0; k < v.match.rounds.size(); k++)
        for (const Situation& q : situationsOf(int(k))) {
            any = true;
            ImGui::PushID((q.id + std::to_string(k)).c_str());
            std::vector<const char*> does{"PLAY", "WATCH"};
            if (q.mine) does.push_back("DELETE");
            const int press = kit.actions(q.title.empty() ? q.id : q.title, "round " + std::to_string(k + 1) + ", as " + v.match.fighters[size_t(q.who)].label + (q.mine ? ", mine" : ""), does);
            ImGui::PopID();
            if (press == 0) {
                kit.endList();
                return open({"situation", {textOf(options.match.filename()) + "#" + q.id}});
            } else if (press == 1) {
                v.moment.reset();
                s.asking = -1;
                v.open(int(k));
                v.seek(q.from - 2500);
                v.look(q.who);
                v.paused = false;
                ui.menuOpen = false;
            } else if (press == 2) {
                std::erase_if(s.marks.all, [&](const Marks::One& o) { return o.what.id == q.id; });
                saveText(std::filesystem::path(options.match).replace_extension(L".marks"), marksText(s.marks));
                return kit.endList();
            }
        }
    if (!any) kit.note("There are none in this match yet.");
    kit.endList();
}

// ---- the main menu

void App::watchMatch(const std::filesystem::path& file, const std::string& map) {
    const std::wstring wide = pathFrom(map).wstring();
    std::error_code e;
    matchWaits = {};
    const bool known = std::any_of(gameMaps().begin(), gameMaps().end(), [&](const auto& m) { return m.first == wide; });
    if (known) mapReads.want(wide);
    if (mapReads.of(wide) != MapReads::State::Waiting && mapReads.of(wide) != MapReads::State::Reading && std::filesystem::exists(dataFolder / (wide + L".map"), e)) {
        go(wide);
        program.next->match = file;
        return;
    }
    if (!known) {
        matchNotice = "This program does not know the map \"" + map + "\".";
        return;
    }
    mapReads.hurry(wide);
    matchNotice.clear();
    matchWaits = {wide, file};
}

static std::filesystem::path askMatch(HWND owner) {
    wchar_t name[MAX_PATH]{};
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = owner;
    o.lpstrFilter = L"Matches (*.match)\0*.match\0";
    o.lpstrFile = name;
    o.nMaxFile = MAX_PATH;
    o.lpstrTitle = L"Choose a match file";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&o) ? name : L"";
}

// The rounds played in here, as films. They go away by themselves after two weeks; the ones that are kept go with the matches.
void App::myRoundsRows() {
    const auto folder = rootFolder() / L"rounds";
    roundList.poll(folder, time);
    kit.section("MY ROUNDS IN HERE");
    if (roundList.rows().empty()) return kit.note("Every round you play in here is saved for two weeks, and shows here.");
    size_t shown = 0;
    for (const MatchList::Row& r : roundList.rows()) {
        const MatchHead& h = r.head;
        if (!h.error.empty()) continue;
        if (++shown > 40) break;
        const std::string id = textOf(r.file.filename());
        ImGui::PushID(id.c_str());
        const int press = kit.actions(mapTitle(pathFrom(h.map).wstring()) + "    " + (h.score[0] ? "won" : h.score[1] ? "lost" : ""), textOf(r.file.stem()), {"WATCH", "KEEP", "DELETE"});
        ImGui::PopID();
        std::error_code e;
        if (press == 0) watchMatch(r.file, h.map);
        else if (press == 1) {
            std::filesystem::create_directories(matchesFolder(), e);
            std::filesystem::rename(r.file, matchesFolder() / r.file.filename(), e);
            matchList.soon();
        } else if (press == 2) std::filesystem::remove(r.file, e);
        if (press > 0) return roundList.soon();
    }
}

void App::matchesPage() {
    const auto folder = matchesFolder();
    matchList.poll(folder, time);
    if (!matchWaits.second.empty()) {
        const auto state = mapReads.of(matchWaits.first);
        if (state == MapReads::State::None) {
            const auto [map, file] = std::exchange(matchWaits, {});
            return watchMatch(file, textOf(map));
        }
        if (state == MapReads::State::Failed) {
            matchNotice = "The map could not be read from your VALORANT: " + mapReads.failure(matchWaits.first);
            matchWaits = {};
        }
    }
    if (matchChoice.valid() && matchChoice.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        if (const auto chosen = matchChoice.get(); !chosen.empty()) {
            std::error_code e;
            std::filesystem::create_directories(folder, e);
            const auto to = folder / chosen.filename();
            if (!std::filesystem::equivalent(chosen, to, e)) std::filesystem::copy_file(chosen, to, std::filesystem::copy_options::overwrite_existing, e);
            else e.clear();
            matchNotice = e ? "It could not be copied to the folder \"matches\"." : "Added.";
            matchList.soon();
        }
    kit.beginList("matches", MenuKit::kUnderSubtabs);
    kit.section("MY MATCHES");
    const int press = kit.buttons({"ADD A MATCH FILE", "OPEN FOLDER"});
    if (press == 0 && !ui.unattended && !matchChoice.valid()) matchChoice = std::async(std::launch::async, askMatch, window);
    if (press == 1 && !ui.unattended) {
        std::error_code e;
        std::filesystem::create_directories(folder, e);
        ShellExecuteW(window, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    if (!matchWaits.second.empty()) {
        const bool now = mapReads.of(matchWaits.first) == MapReads::State::Reading;
        kit.note("Reading " + mapTitle(matchWaits.first) + " from your VALORANT" + (now ? ": " + mapReads.doing() + ", " + std::to_string(int(mapReads.part() * 100)) + "%." : ". It waits for the one before it.") + " The match opens by itself when it ends.");
    } else if (!matchNotice.empty()) kit.note(matchNotice);
    if (matchList.looked() && matchList.rows().empty()) kit.note("There are none yet. They are the files that end in .match, made from your replays. Add one here, or put it in the folder.");
    for (const MatchList::Row& r : matchList.rows()) {
        const std::string id = textOf(r.file.filename());
        ImGui::PushID(id.c_str());
        const MatchHead& h = r.head;
        if (!h.error.empty()) kit.actions(id, h.error, {"WATCH"}, 1);
        else {
            const std::string title = mapTitle(pathFrom(h.map).wstring()) + "    " + std::to_string(h.score[0]) + " - " + std::to_string(h.score[1]);
            const std::string detail = (h.agent.empty() ? "" : h.agent + ", ") + std::to_string(h.rounds) + " rounds, " + h.date;
            if (kit.actions(title, detail, {"WATCH"}, matchWaits.second.empty() ? 0 : 1) == 0) watchMatch(r.file, h.map);
        }
        ImGui::PopID();
    }
    myRoundsRows();
    kit.endList();
}
