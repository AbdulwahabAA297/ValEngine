// Watching through the eyes of a player as in a replay of the game: the arms and the gun in the hands, the crosshair that opens with the movement and the
// shots, the panels of the game, and what the abilities leave in the world.
#include "app/app.h"
#include "trainer/rest.h"
#include <algorithm>
#include <cmath>

using namespace trainer;

namespace {
    std::string capitals(std::string t) {
        for (char& c : t) c = char(std::toupper(static_cast<unsigned char>(c)));
        return t;
    }
}

std::string App::agentFileOf(const std::string& name) const {
    for (const Agent& a : agents)
        if (sameName(a.name, name) || sameName(a.file, name)) return a.file;
    return "";
}

// Of the watched player, and no skin but mine: a match does not say which ones the others had. False: that gun was never read from the game.
bool App::askFor(const std::string& n, bool mine) {
    if (!isCurrent(weaponFile(n))) return false;
    std::wstring skin;
    if (mine)
        if (const auto in = skinInUse.find(n); in != skinInUse.end() && !in->second.empty())
            if (const Skin* k = findSkin(n, in->second); k && isCurrent(skinFile(dataFolder, *k), "TRAt")) skin = skinFile(dataFolder, *k).wstring();
    (n == kKnife ? knife : weapon).ask(renderer, n, weaponFile(n).wstring(), skin);
    return true;
}

// The arms of each agent, read once.
void App::wearHandsOf(const std::string& agent) {
    Eyes& e = watch->eyes;
    if (e.loading.valid() && e.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try { e.arms[e.loads] = e.loading.get(); } catch (const std::exception&) { e.arms[e.loads] = nullptr; }
    }
    if (const auto i = e.arms.find(agent); i != e.arms.end()) {
        if (i->second) weapon.hands = knife.hands = i->second;
        return;
    }
    if (agent.empty() || e.loading.valid() || handsLoad.valid() || !isCurrent(handsFile(handsFolder, agent), kHandsVersion)) return;
    e.loads = agent;
    e.loading = std::async(std::launch::async, [d = renderer.dev(), file = handsFile(handsFolder, agent)] { return readHands(d, file); });
}

// Once per frame, with the camera already in its place.
void App::watchHands(bool isPlaying) {
    Stage& s = *watch;
    const Viewer& v = *s.viewer;
    Eyes& e = s.eyes;
    e.shown = false;
    const auto shots = std::exchange(e.shots, {});
    if (!hasWeapons) return;
    if (!std::exchange(e.began, true)) {
        e.before = weapon.hands;
        e.handBefore = hand;
        weapon.led.on = true;
        weapon.keeps = std::max<size_t>(weapon.keeps, 12);
        weapon.tracers = settings.tracers > 0;
    }
    const Seen who = v.play.at(v.seat, v.ms);
    const SpikeNow spike = v.play.spike(v.ms);
    const bool busy = spike.who == v.seat && (spike.state == SpikeNow::Planting || spike.state == SpikeNow::Planted);
    const bool gun = isGun(who.thing);
    if (v.flies || !who.there || busy || (!gun && who.thing != kKnifeThing)) {
        e.item.clear();
        return;
    }
    const Fighter& f = v.match.fighters[size_t(v.seat)];
    wearHandsOf(agentFileOf(f.agent));
    const std::string name = gun ? thingName(who.thing) : kKnife, item = name + (f.me ? "*" : "");
    hand = gun ? isPistol(who.thing) ? 1 : 0 : 2;
    Weapon& w = gun ? weapon : knife;
    if (item != e.item) {
        e.item = item;
        e.there = askFor(name, f.me);
        if (!e.there && e.missing.insert(name).second) s.notice = "The " + name + " was never read from your VALORANT, so it is not in the hands. READ EVERYTHING in the OPTIONS of the main menu reads it.";
        if (w.ready() && w.name() == name) w.unholster();
    }
    if (!e.there || !w.ready() || w.name() != name) return;
    const Ammo ammo = e.has.ammo(v.ms);
    const auto& t = v.play.round().tracks[size_t(v.seat)];
    const size_t i = Playback::firstAfter(t, v.ms);
    const bool silent = i && (t[i - 1].flags & Silent), crouched = who.height < kStandingHeight - 1;
    const float speed = std::hypot(who.vel.x, who.vel.y), most = settings.mov.maxSpeed * (crouched ? settings.mov.crouchFactor : silent ? settings.mov.walkFactor : 1.f);
    w.walking = who.vel;
    w.slowly = silent;
    w.pace = speed / std::max(1.f, most * w.speed());
    WeaponButtons b;
    b.aim = gun && who.scoped;
    b.toggleAim = b.toggleScope = false;
    if (gun) {
        w.led.shots.clear();
        for (const Weapon::Led::One& q : shots) w.led.shots.push_back(q);
        w.bullets = ammo.bullets;
        w.reserve = 99;
        b.reload = ammo.reloading >= 0 && ammo.reloading < .35f && !w.reloading();
    }
    if (isPlaying && !v.paused) {
        const ShotState state{.speed = speed / std::max(1.f, settings.mov.maxSpeed * w.num().speed), .onGround = !who.inAir, .crouched = crouched};
        w.update(dt * v.pace(), b, state, camera.eye, camera.yaw, camera.tilt, level.world(), sound);
    }
    e.shown = true;
    if (gun) camera.fovH = zoomedFov();
}

bool App::seesHands() const { return watch && watch->eyes.shown; }

// Back to what I had in my own hands.
void App::leaveEyes() {
    if (!watch || !watch->eyes.began) return;
    Eyes& e = watch->eyes;
    weapon.led = {};
    weapon.hands = knife.hands = e.before;
    weapon.refill(weapon.name());
    hand = e.handBefore;
    for (const std::string& n : {wantedWeapon, std::string(kKnife)}) askFor(n, true);
}

// ---- the abilities in the world

void App::drawProps(const Light& light) {
    if (test.on && test.bare && level.hasMap) shapes.drawBare(renderer, viewCamera(), level.world(), level.map.sun, light.exposure);
    if (const Exercise* c = watch || editor ? nullptr : anyExercise())
        if (const auto props = c->props(); !props.empty()) shapes.draw(renderer, viewCamera(), props, level.map.sun, light.exposure, float(time));
    if (!watch && !editor && !effects.things.empty()) shapes.draw(renderer, viewCamera(), propsAt(effects.things, effects.ms), level.map.sun, light.exposure, float(time));
    Stage* s = watch.get();
    if (!s || !s->viewer) return;
    const Viewer& v = *s->viewer;
    s->props = propsAt(v.play.round().objects, v.ms);
    shapes.draw(renderer, viewCamera(), s->props, level.map.sun, light.exposure, float(time));
}

// Their names: where nothing hides them, or all of them from the air.
void App::nameProps() {
    const Stage& s = *watch;
    const Viewer& v = *s.viewer;
    HudArt& art = gameHud.art;
    const auto& objects = v.play.round().objects;
    std::vector<ImVec2> taken;
    for (const Prop& p : s.props) {
        if (p.object < 0) continue;
        const Object& o = objects[size_t(p.object)];
        const Vec3 at = p.at + Vec3{0, 0, p.shape == Prop::Cloud ? 0.f : p.shape == Prop::Box ? p.tall + 20 : 45.f};
        const Vec3 d = at - camera.eye;
        const float away = std::sqrt(dot(d, d));
        if (away < 60 || away > 6000) continue;
        if (!v.flies && !s.names) {
            const Vec3 until = camera.eye + d * (1 - std::min(.95f, (p.shape == Prop::Cloud ? p.radius : 30) / away));
            if (level.world().raycast(camera.eye, until).found) continue;
        }
        ImVec2 q;
        if (!onScreen(at, q)) continue;
        const float u = art.unit();
        ImVec2 place{q.x / u, q.y / u};
        // the pieces of one wall say their name once
        if (std::any_of(taken.begin(), taken.end(), [&](const ImVec2& t) { return std::fabs(t.x - place.x) < 60 && std::fabs(t.y - place.y) < 14; })) continue;
        taken.push_back(place);
        const std::string name = o.name.empty() ? kindName(o.kind) : o.name;
        art.text(HudArt::Medium, 10, {place.x - art.measure(HudArt::Medium, 10, name).x / 2, place.y - 7}, name, seatIsMine(o.who) ? MenuKit::green() : MenuKit::red(), {0, 0, 0, .8f});
    }
}

bool App::onScreen(const Vec3& p, ImVec2& at) const {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    float mv[16];
    cameraMatrix(viewCamera(), renderer.aspect(), mv);
    const float w = mv[12] * p.x + mv[13] * p.y + mv[14] * p.z + mv[15];
    if (w < 10) return false;
    at = {(1 + (mv[0] * p.x + mv[1] * p.y + mv[2] * p.z + mv[3]) / w) * screen.x / 2, (1 - (mv[4] * p.x + mv[5] * p.y + mv[6] * p.z + mv[7]) / w) * screen.y / 2};
    return true;
}

// ---- the panels of the game, for whoever is watched

void App::hudOfWatched(const Seen& who) {
    Stage& s = *watch;
    const Viewer& v = *s.viewer;
    Eyes& e = s.eyes;
    const Fighter& f = v.match.fighters[size_t(v.seat)];
    gameHud.drawDamage(camera.eye, camera.yaw);
    gameHud.drawWeak(who.there && who.health < GameHud::kWeak);
    if (!who.there) return;
    float full = 25;
    for (const Health& h : v.play.round().health)
        if (h.who == v.seat && h.ms <= v.ms) full = std::max(full, h.armour);
    gameHud.drawLife(who.health, who.armour, full);
    const Ammo ammo = e.has.ammo(v.ms);
    if (isGun(who.thing) && ammo.size > 0) gameHud.drawAmmo(thingName(who.thing), ammo.bullets, ammo.size, -1, ammo.reloading >= 0);

    if (!e.charges) e.charges = std::make_unique<Charges>(v.match);
    const auto now = e.charges->at(v.play, v.seat, v.ms);
    GameHud::Abilities a;
    a.agent = agentFileOf(f.agent);
    for (size_t k = 0; k < now.size(); k++) {
        const auto& keys = settings.keys.t[size_t(ActAbilityC) + k];
        a.slots[k] = {now[k].left, now[k].most, now[k].left > 0, now[k].inUse, keys[0] ? keys[0] : keys[1]};
    }
    gameHud.drawAbilities(a);

    const Belongings::Guns guns = e.has.guns(v.ms);
    std::array<GameHud::Item, 3> items;
    for (size_t k = 0; k < items.size(); k++) {
        const int thing = k == 0 ? guns.rifle : guns.pistol;
        const std::string name = k == 2 ? std::string(kKnife) : isGun(thing) ? thingName(thing) : "";
        const auto& keys = settings.keys.t[size_t(ActPrimary) + k];
        const Skin* skin = f.me && skinInUse.contains(name) && !skinInUse[name].empty() ? findSkin(name, skinInUse[name]) : nullptr;
        items[k] = {name, k == 2 ? "MELEE" : capitals(name), skin ? capitals(skin->displayName()) : "", tr(keyName(keys[0] ? keys[0] : keys[1]))};
    }
    gameHud.drawInventory(items, guns.inHand);
    if (const Spike* q = s.spike.spike(); q && v.play.spike(v.ms).state == SpikeNow::Planted && v.play.spike(v.ms).who == v.seat) gameHud.drawDefuse(0, q->progress());
}

// The ten players at the sides, as whoever watches a match sees them: the key of each one, its life and what it has in the hands.
void App::drawRoster() {
    const Stage& s = *watch;
    const Viewer& v = *s.viewer;
    HudArt& art = gameHud.art;
    constexpr float kWide = 250, kTall = 40, kGap = 5, kTop = 330;
    std::array<int, 2> row{};
    for (int k = 0; k < kSeats; k++) {
        const Fighter& f = v.match.fighters[size_t(k)];
        if (f.agent.empty() && v.play.round().tracks[size_t(k)].empty()) continue;
        const bool mine = seatIsMine(k), there = v.play.alive(k, v.ms), held = !v.flies && k == v.seat;
        const float x = mine ? 16 : art.width() - 16 - kWide, y = kTop + float(row[mine ? 0 : 1]++) * (kTall + kGap);
        const HudColor side = mine ? MenuKit::green() : MenuKit::red();
        art.rect({x, y}, {kWide, kTall}, MenuKit::dark(held ? .85f : .55f));
        art.rect({mine ? x : x + kWide - 3, y}, {3, kTall}, side);
        const auto life = v.play.life(k, v.ms);
        if (there) art.rect({x + 3, y + kTall - 4}, {(kWide - 6) * std::clamp(life[0] / 100, 0.f, 1.f), 4}, side.faded(.8f));
        const HudColor text = there ? MenuKit::cream() : MenuKit::cream(.35f);
        art.text(HudArt::Medium, 12, {x + 10, y + 5}, std::to_string((k + 1) % 10), MenuKit::cream(.55f));
        art.text(HudArt::Medium, 13, {x + 28, y + 4}, f.me ? "YOU (" + f.label + ")" : f.label, f.me && there ? MenuKit::green() : text);
        const int thing = v.play.holds(k, v.ms);
        const std::string has = !there ? "dead" : thing == kNothing ? "" : thingName(thing);
        art.text(HudArt::Regular, 9, {x + 28, y + 21}, has, MenuKit::cream(there ? .7f : .35f));
        if (!there) continue;
        const std::string points = std::to_string(int(std::lround(life[0]))) + (life[1] > 0 ? " + " + std::to_string(int(std::lround(life[1]))) : "");
        art.text(HudArt::Medium, 12, {x + kWide - 12 - art.measure(HudArt::Medium, 12, points).x, y + 11}, points, text);
    }
}

// Where in the round it is, with what happened in it: the kills of each side, the spike and the fights that are marked.
void App::drawTimeline() {
    const Stage& s = *watch;
    const Viewer& v = *s.viewer;
    const Round& r = v.play.round();
    HudArt& art = gameHud.art;
    const float left = 20, wide = art.width() - 40;
    constexpr float kY = 1070, kThick = 4;
    const double first = v.play.first(), all = std::max(1., v.play.last() - first);
    const auto x = [&](double ms) { return left + wide * float(std::clamp((ms - first) / all, 0., 1.)); };
    for (const Situation& q : situationsOf(v.play.index())) {
        const float a = x(q.from), b = std::max(a + 3, x(q.until));
        art.rect({a, kY - 5}, {b - a, 3}, q.mine ? MenuKit::green() : MenuKit::cream(.7f));
    }
    art.rect({left, kY}, {wide, kThick}, MenuKit::dark(.7f));
    art.rect({left, kY}, {x(v.ms) - left, kThick}, MenuKit::cream(.9f));
    art.rect({x(0), kY - 2}, {1, kThick + 4}, MenuKit::cream(.5f));
    if (r.planted) art.rect({x(r.plant.ms) - 1, kY - 7}, {3, kThick + 10}, {1, .8f, .25f});
    for (const Death& d : r.deaths) {
        const bool byMine = d.killer != kNobody && seatIsMine(d.killer), me = (d.killer != kNobody && v.match.fighters[size_t(d.killer)].me) || v.match.fighters[size_t(d.victim)].me;
        art.rect({x(d.ms) - 1, kY - (me ? 9.f : 5.f)}, {2, kThick + (me ? 11.f : 6.f)}, byMine ? MenuKit::green() : MenuKit::red());
    }
    if (!v.flies)
        for (const Cast& c : r.casts)
            if (c.who == v.seat) art.rect({x(c.ms), kY + kThick + 1}, {2, 3}, MenuKit::cream(.8f));
}
