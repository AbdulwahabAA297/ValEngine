#include "trainer/spot_drill.h"
#include "trainer/rest.h"
#include <algorithm>

namespace trainer {

std::string spotLine(const std::string& time, const Context& c, const Spot& s, const SpotTry& t, const char* level) {
    JsonLine l = lineFor("spot", time, c);
    l.text("level", level).text("did", s.kind()).number("land_off_cm", t.landOff).number("smoke_off_cm", t.smokeOff).number("open_to_places", t.openTo).number("smoke_blocks", t.blocks);
    return l.number("smoke_leaves_open", t.leavesOpen).number("smoke_left_ms", t.smokeLeft).number("first_side_ms", t.first).number("second_side_ms", t.second).yes("good", t.good).done();
}

namespace {
    const char* cardIdOf(const std::vector<Spot>& all) {
        const Spot& s = all.front();
        return s.updraft ? "jett-updraft" : s.dash && !s.smokes.empty() ? "jett-smoke-peek" : s.side == "defense" ? "jett-peek-dash-out" : "jett-dash-in";
    }
}

SpotDrill::SpotDrill(std::vector<Spot> spots, std::string file, const World& world, std::shared_ptr<const Ways> ways, std::vector<Vec3> places, std::map<std::string, Known> known, std::optional<Grade> fixed, std::string mode,
    std::string id)
    : Exercise(std::move(mode), id.empty() ? file : id, cardFor(cardIdOf(spots), spots.size() == 1 ? spots.front().title : std::to_string(spots.size()) + " spots", spots.size() == 1 ? spots.front().advice : Advice{}), world, std::move(ways)),
      spots_(std::move(spots)), file_(std::move(file)), id_(std::move(id)), places_(std::move(places)), known_(std::move(known)), fixed_(fixed) {
    plan_ = draw(rng_);
    fresh_ = true;
}

Grade SpotDrill::levelNow() const {
    if (fixed_) return *fixed_;
    const auto k = known_.find(sourceNow());
    return k == known_.end() ? Grade::Learn : k->second.level;
}

DrillPlan SpotDrill::draw(std::mt19937& rng) {
    // the next one, once this one was right; or after three tries
    if (!fresh_ && (try_.good || ++streak_ >= 3)) at_ = (at_ + 1) % spots_.size(), streak_ = 0;
    fresh_ = false;
    const Spot& s = spot();
    DrillPlan p;
    p.title = s.title;
    p.start = s.stand.value_or(Vec3{});
    p.yaw = s.yaw * kDegree;
    p.seconds = 0;
    p.still = true;
    p.few = p.many = 100;
    p.defense = false;
    for (const Vec3& c : s.clear) {
        // who is peeked at is always there; the sides of a landing are empty now and then
        if (!demo && s.side != "defense" && rng() % 2) continue;
        DrillSpot d;
        d.pos = c;
        d.yaw = yawTo(c, s.dash.value_or(p.start));
        p.spots.push_back(d);
    }
    return p;
}

void SpotDrill::began() {
    try_ = {};
    clouds_.clear();
    opened_.clear();
    ids_.clear();
    path_.clear();
    dashing_ = false;
    landedAt_ = -1;
    since_ = 0;
    shotAt_ = dashAt_ = -1;
    inAir_ = false;
    if (demo) puppet.play(show());
}

void SpotDrill::fired(bool, bool) {
    if (shotAt_ < 0) shotAt_ = played_;
}

void SpotDrill::clouds(const std::vector<SmokeCloud>& all) {
    clouds_ = all;
    if (wait_ > 0 || ended()) return;
    for (const SmokeCloud& c : all)
        if (std::find(ids_.begin(), ids_.end(), c.id) == ids_.end()) {
            ids_.push_back(c.id);
            opened_.push_back(c.center);
            const size_t n = opened_.size() - 1;
            if (n < spot().smokes.size()) {
                const Vec3 d = c.center - spot().smokes[n];
                const float off = std::sqrt(dot(d, d));
                try_.smokeOff = std::max(try_.smokeOff.value_or(0), off);
            }
        }
}

void SpotDrill::watch(float dt) {
    constexpr float kFastest = 850, kMost = 14, kAfter = 4, kAim = 7;
    if (!sees_) return;
    const Spot& s = spot();
    const float speed = std::hypot(me_.vel.x, me_.vel.y);
    const bool onlyUp = s.updraft && s.dash && s.smokes.empty() && flatDistance(*s.dash, *s.stand) < 500;  // onto something, without the dash
    if (landedAt_ < 0 && !dashing_ && (onlyUp ? me_.vel.z > 500 : speed > kFastest)) dashing_ = true, dashAt_ = played_;
    inAir_ |= !me_.onGround;
    if (dashing_ && landedAt_ < 0) {
        path_.push_back(me_.feet);
        if (me_.onGround && speed < kFastest && (!onlyUp || (inAir_ && played_ - dashAt_ > .3f))) {
            landedAt_ = played_;
            if (s.dash) try_.landOff = flatDistance(me_.feet, *s.dash);
            std::vector<World::Veil> veils;
            for (const SmokeCloud& c : clouds_) veils.push_back({c.center, c.radius()});
            try_.openTo = exposure(world(), me_.feet, places_, veils).angles;
            if (!clouds_.empty()) {
                float left = 0;
                for (const SmokeCloud& c : clouds_) left = std::max(left, c.left());
                try_.smokeLeft = left * 1000;
            }
            if (!s.smokes.empty()) {
                // of who could see the way, whom did it hide
                int blocks = 0, open = 0;
                for (const Vec3& p : places_) {
                    bool sees = false, hidden = true;
                    for (size_t k = 0; k < path_.size(); k += 6) {
                        const Vec3 eye = p + Vec3{0, 0, 175}, at = path_[k] + Vec3{0, 0, 140};
                        if (flatDistance(eye, at) > 7000 || !world().sees(eye, at)) continue;
                        sees = true;
                        hidden &= std::any_of(opened_.begin(), opened_.end(), [&](const Vec3& c) { return smokeHides(c, JettPlan::kSmokeRadius, eye, at); });
                    }
                    if (sees) (hidden ? blocks : open)++;
                }
                try_.blocks = blocks;
                try_.leavesOpen = open;
            }
        }
    }
    if (landedAt_ >= 0 || (!s.dash && !opened_.empty())) {
        since_ += dt;
        const Vec3 eye = me_.feet + Vec3{0, 0, me_.eye};
        for (size_t k = 0; k < std::min<size_t>(2, s.clear.size()); k++) {
            std::optional<float>& t = k ? try_.second : try_.first;
            if (!t && (k == 0 || try_.first) && offFrom(eye, me_.yaw, me_.pitch, s.clear[k] + Vec3{0, 0, 150}).whole() < kAim) t = since_ * 1000;
        }
        const bool looked = s.clear.empty() || (try_.first && (s.clear.size() < 2 || try_.second));
        if ((looked && remaining() == 0 && since_ > .4f) || since_ > kAfter) end(false);
    } else if (played_ > kMost) end(false);
    if (demo && !puppet.isPlaying() && !ended()) finish(Ended{true, "THAT IS HOW", s.title, "walked"});
}

void SpotDrill::end(bool) {
    const Spot& s = spot();
    const auto cm = [](float v) { return v >= 100 ? written(v / 100) + " m" : std::to_string(int(std::lround(v))) + " cm"; };
    try_.good = (!s.dash || (try_.landOff && *try_.landOff <= kNear)) && (s.smokes.empty() || (try_.smokeOff && *try_.smokeOff <= kNear)) && (s.clear.empty() || !s.dash || s.side == "defense" || (try_.first && *try_.first <= kFast));
    const bool away = s.side == "defense" && s.dash;
    if (away) try_.good &= shotAt_ >= 0 && dashAt_ >= shotAt_ && dashAt_ - shotAt_ < .8f;
    said_.clear();
    if (!s.smokes.empty()) said_ += try_.smokeOff ? "Smoke " + cm(*try_.smokeOff) + " from its place. " : "No smoke. ";
    if (s.dash) said_ += try_.landOff ? "Landed " + cm(*try_.landOff) + " from the mark. " : "No dash. ";
    if (away) said_ += shotAt_ < 0 ? "No shot: peek, one bullet, and away." : dashAt_ < 0 ? "" : "Away " + std::to_string(int((dashAt_ - shotAt_) * 1000)) + " ms after the first bullet.";
    else if (!s.clear.empty() && s.dash) said_ += try_.first ? "First side after " + std::to_string(int(*try_.first)) + " ms." : "You never looked at the first side.";
    finish(Ended{try_.good, try_.good ? "RIGHT" : "NOT YET", s.title, try_.good ? "cleared" : "time"});
}

std::vector<Move> SpotDrill::show() const {
    const Spot& s = spot();
    std::vector<Move> r;
    const Vec3 from = s.stand.value_or(Vec3{}), eye = from + Vec3{0, 0, 175}, view = eye + heading(s.yaw * kDegree, s.pitch * kDegree) * 1500;
    const auto add = [&](float seconds, std::optional<Vec3> look, std::string says) -> Move& {
        Move m;
        m.seconds = seconds;
        m.look = look;
        m.says = std::move(says);
        r.push_back(std::move(m));
        return r.back();
    };
    const auto shoot = [&](const Vec3& at) {
        for (int k = 0; k < 4; k++) {
            Move& m = add(.16f, at, k ? "" : "There he is.");
            m.until = Move::Dead;
            m.fire = true;
            add(.28f, at, "");
        }
    };
    const std::optional<Vec3> first = s.clear.empty() ? std::nullopt : std::optional(s.clear[0] + Vec3{0, 0, 152});
    const bool onlyUp = s.updraft && s.dash && flatDistance(*s.dash, from) < 500;
    add(.3f, view, "You stand here.");
    if (s.dash && !onlyUp) add(1.1f, view, "E first: the dash needs a second to get ready.").ability = 2;
    if (s.side == "defense" && first) {
        add(.5f, *first, "Peek, and one shot.");
        Move& m = add(.14f, *first, "");
        m.fire = true;
    }
    if (!s.smokes.empty()) {
        add(.4f, view, "Aim here for the smoke.");
        add(.35f, view, "The smoke, and right after it the dash.").ability = 0;
    }
    if (s.updraft) {
        add(onlyUp ? 2.5f : .36f, s.dash ? std::optional(*s.dash + Vec3{0, 0, 175}) : std::nullopt, "Look at where you will land, and up.").ability = 1;
        r.back().to = s.dash;
        if (onlyUp) r.back().until = Move::Ground;
    }
    if (s.dash && !onlyUp) {
        Move& m = add(.62f, first ? first : std::optional(view), "The dash goes where your keys go, and the crosshair is already on the first side.");
        m.ability = 2;
        m.to = s.dash;
    }
    for (size_t k = 0; k < std::min<size_t>(2, s.clear.size()) && s.side != "defense"; k++) {
        const Vec3 at = s.clear[k] + Vec3{0, 0, 152};
        add(.45f, at, k ? "Then the other side." : "The first side.");
        if (std::any_of(plan_.spots.begin(), plan_.spots.end(), [&](const DrillSpot& d) { return flatDistance(d.pos, s.clear[k]) < 20; })) shoot(at);
    }
    add(.9f, {}, "");
    return r;
}

std::string SpotDrill::step() const {
    if (demo) return puppet.says();
    if (levelNow() != Grade::Learn) return {};
    const Spot& s = spot();
    if (landedAt_ >= 0) return s.clear.empty() ? "" : !try_.first ? "Look at the first side now." : s.clear.size() > 1 && !try_.second ? "And now the other one." : "";
    if (!s.smokes.empty() && opened_.size() < s.smokes.size()) return s.dash ? "E first, so that the dash is ready. Then the smoke, and into it." : "Aim so that the circle is on the mark, and throw.";
    if (s.updraft) return "Look at where you will land, go up, and dash there.";
    return s.side == "defense" ? "One shot, and dash out at once." : "Dash to the mark, with the crosshair where you will look first.";
}

std::vector<Hint> SpotDrill::marks() const {
    std::vector<Hint> r;
    const Spot& s = spot();
    const Grade g = levelNow();
    // first one chooses, and then it shows how far off that was
    const bool shows = g == Grade::Learn || (g == Grade::Fade && (!opened_.empty() || dashing_));
    if (!shows || ended() || (demo && landedAt_ >= 0)) return r;
    if (s.dash && landedAt_ < 0) r.push_back({Hint::Floor, *s.dash, {}, "land here", 60});
    for (size_t k = opened_.size(); k < s.smokes.size(); k++) r.push_back({Hint::Smoke, s.smokes[k], {}, "smoke", JettPlan::kSmokeRadius});
    for (size_t k = 0; k < std::min<size_t>(2, s.clear.size()); k++)
        if (!(k ? try_.second : try_.first)) r.push_back({Hint::Head, s.clear[k] + Vec3{0, 0, 155}, {}, k ? "then here" : "first here", 12});
    return r;
}

std::optional<Vec3> SpotDrill::target() const {
    const Spot& s = spot();
    if (levelNow() != Grade::Learn || landedAt_ < 0 || s.clear.empty()) return {};
    return s.clear[try_.first && s.clear.size() > 1 ? 1 : 0] + Vec3{0, 0, 155};
}

std::vector<std::string> SpotDrill::lines(const std::string& time, const Context& c) {
    Context own = c;
    own.source = sourceNow();
    return {spotLine(time, own, spot(), try_, kLevelNames[size_t(levelNow())])};
}

}
