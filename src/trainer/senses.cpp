#include "trainer/senses.h"
#include "game/bots/bots.h"
#include <algorithm>
#include <cmath>

namespace trainer {

std::string answerLine(const std::string& time, const Context& c, const Answer& a) {
    JsonLine l = lineFor("answer", time, c);
    l.text("asked", a.asked).yes("right", a.right).number("answer_ms", double(std::lround(a.ms)));
    l.number("height_deg", a.height, 1).number("off_deg", a.offDeg, 1).number("off_cm", a.offCm).number("there", a.there).number("found", a.found);
    return l.done();
}

// ---- steps behind a wall

std::optional<float> SoundDrill::off() const {
    return first_ ? std::optional(std::hypot(first_->side, first_->height)) : std::nullopt;
}

std::vector<Hint> SoundDrill::marks() const {
    std::vector<Hint> r;
    if (!first_ || !crowd_) return r;
    for (size_t k = 0; k < crowd_->size(); k++)
        if (crowd_->alive(k)) r.push_back({Hint::Danger, crowd_->scene().actors[k + 1].head(), {}, "", 12});
    return r;
}

void SoundDrill::watch(float dt) {
    HoldDrill::watch(dt);
    // it is about where the crosshair was, and not about the kill
    if (!ended() && first_ && played_ - shownAt_ > 3) finish(*off() <= kClose, *off() <= kClose ? "YOU HEARD HIM" : "FROM ANOTHER SIDE", "decided");
}

std::string SoundDrill::summary() const {
    if (!ended() || !first_) return {};
    const int n = int(std::lround(*off()));
    return n <= int(kClose) ? "Your crosshair was " + std::to_string(n) + " degrees from where he came out. You heard it right." : "He came out " + std::to_string(int(std::lround(std::fabs(first_->side)))) + " degrees to the " + (first_->side > 0 ? "left" : "right") + " of your crosshair.";
}

std::vector<std::string> SoundDrill::lines(const std::string& time, const Context& c) {
    if (!first_) return {};
    return {answerLine(time, c, {"where", *off() <= kClose, shownAt_ * 1000, {}, off(), {}, {}, {}})};
}

// ---- a place for a moment

LookDrill::LookDrill(std::shared_ptr<const MapData> map, const World& world, std::shared_ptr<const Ways> ways, Grade grade)
    : Exercise("training", "quick-look", cardFor("quick-look", "Quick look"), world, std::move(ways)), map_(std::move(map)) {
    level = grade;
    question_.text = "Where did they stand? Click each place, and then R";
    plan_ = draw(rng_);
}

DrillPlan LookDrill::draw(std::mt19937& rng) {
    DrillPlan p;
    p.title = "Quick look";
    them_.clear();
    const auto& from = map_->places.attackers.empty() ? map_->places.defenders : map_->places.attackers;
    const auto& who = map_->places.defenders;
    const size_t many = level == Grade::Learn ? 2 : level == Grade::Fade ? 3 : 4;
    seen_ = level == Grade::Learn ? .8f : level == Grade::Fade ? .5f : .35f;
    float yaw = 0;
    for (int tries = 0; tries < 160 && !from.empty() && !who.empty(); tries++) {
        const auto feet = rest(world(), from[rng() % from.size()], 45, 120);
        if (!feet) continue;
        const Vec3 eyes = *feet + Vec3{0, 0, 175};
        std::vector<Vec3> seen;
        for (const Vec3& w : who)
            if (const float d = flatDistance(w, *feet); d > 500 && d < 4200 && world().sees(eyes, w + Vec3{0, 0, 155}) && world().sees(eyes, w + Vec3{0, 0, 90})) seen.push_back(w);
        if (seen.size() < 2) continue;
        std::shuffle(seen.begin(), seen.end(), rng);
        // all of them in one view, and not one behind another
        const float middle = yawTo(*feet, seen[0]);
        std::vector<Vec3> chosen;
        for (const Vec3& w : seen) {
            const float y = yawTo(*feet, w);
            if (std::fabs(std::remainder(y - middle, 6.2831853f)) > 34 * kDegree || chosen.size() >= many) continue;
            if (std::any_of(chosen.begin(), chosen.end(), [&](const Vec3& q) { return std::fabs(std::remainder(yawTo(*feet, q) - y, 6.2831853f)) < 5 * kDegree; })) continue;
            const auto on = rest(world(), w, 45, 120);
            if (on) chosen.push_back(*on);
        }
        if (chosen.size() <= them_.size()) continue;
        them_ = chosen;
        p.start = *feet;
        float side = 0;
        for (const Vec3& w : chosen) side += std::remainder(yawTo(*feet, w) - middle, 6.2831853f);
        yaw = middle + side / float(chosen.size()) + std::uniform_real_distribution<float>(-.06f, .06f)(rng);
        if (them_.size() >= many || (tries > 50 && them_.size() >= 2)) break;
    }
    p.yaw = yaw;
    return p;
}

void LookDrill::began() {
    clicks_.clear();
    found_ = 0;
    off_ = took_ = 0;
}

void LookDrill::adjust(BotRules& r) const { r.living = DrillPlan::kMostBots; }

Command LookDrill::steer(Command c) const {
    // one only looks
    c.forward = c.side = 0;
    c.jump = c.crouch = false;
    return c;
}

std::optional<Vec3> LookDrill::appear(size_t which, const std::vector<Bot>&, const Vec3&) { return there() && which < them_.size() ? std::optional(them_[which] + Vec3{0, 0, 1}) : std::nullopt; }

BotPilot::Led LookDrill::lead(size_t which, Bots& bots, const World&, const Player&, float) {
    Bot& b = bots.list[which];
    if (which >= them_.size()) return {};
    Player p = b.j;
    p.pos = them_[which];
    p.vel = {};
    b.life = 1e6f;
    b.gun = BotGun(13);
    b.loaded = b.gun;
    b.yaw = b.gaze = yawTo(them_[which], me_.feet);
    return {{}, p};
}

void LookDrill::fired(bool, bool) {
    if (!hidden() || clicks_.size() >= 8) return;
    clicks_.push_back(heading(me_.yaw, me_.pitch));
}

void LookDrill::answers(int choice) {
    if (!hidden() || choice >= 0) return;
    took_ = played_ - kBefore - seen_;
    // each click is for the one it is the nearest to
    struct Pair { float cm; size_t click, who; };
    std::vector<Pair> all;
    for (size_t k = 0; k < clicks_.size(); k++)
        for (size_t i = 0; i < them_.size(); i++) {
            // from the line of the click to his body
            const float away = flatDistance(them_[i], me_.feet), flat = std::max(.05f, std::hypot(clicks_[k].x, clicks_[k].y));
            const Vec3 at = eye() + clicks_[k] * (away / flat);
            const float z = std::clamp(at.z, them_[i].z, them_[i].z + 180);
            all.push_back({std::hypot(flatDistance(at, them_[i]), at.z - z), k, i});
        }
    std::sort(all.begin(), all.end(), [](const Pair& a, const Pair& b) { return a.cm < b.cm; });
    std::vector<char> used(clicks_.size()), had(them_.size());
    int pairs = 0;
    for (const Pair& q : all) {
        if (used[q.click] || had[q.who]) continue;
        used[q.click] = had[q.who] = 1;
        off_ += q.cm;
        pairs++;
        found_ += q.cm < kNear;
    }
    if (pairs) off_ /= float(pairs);
    const bool good = found_ == int(them_.size()) && clicks_.size() == them_.size();
    finish(good, good ? "YOU SAW ALL OF THEM" : "NOT ALL OF THEM", "decided", std::to_string(found_) + " OF " + std::to_string(them_.size()));
}

void LookDrill::watch(float) {
    if (them_.empty()) return finish(false, "NO PLACE FOR IT HERE", "left");
    if (hidden() && played_ > 22) answers(-1);
}

std::vector<Hint> LookDrill::marks() const {
    std::vector<Hint> r;
    if (played_ < kBefore) return r;
    for (const Vec3& d : clicks_) {
        // on the wall or the floor it went to
        const Vec3 from = eye();
        const RayHit h = world().raycast(from, from + d * 6000);
        r.push_back({Hint::Clear, from + d * (6000 * (h.found ? h.t : 1.f) - 8), {}, "", 14});
    }
    if (ended())
        for (const Vec3& w : them_) r.push_back({Hint::Danger, w + Vec3{0, 0, 155}, {}, "", 14});
    return r;
}

std::string LookDrill::summary() const {
    if (!ended()) return {};
    if (them_.empty()) return "This map has no place from where two of its usual places can be seen at once.";
    std::string s = "You found " + std::to_string(found_) + " of " + std::to_string(them_.size());
    if (clicks_.size() > them_.size()) s += ", and clicked " + std::to_string(clicks_.size() - them_.size()) + " where nobody was";
    else if (found_) s += ", " + std::to_string(int(std::lround(off_))) + " cm off on average";
    return s + ".";
}

std::vector<std::string> LookDrill::lines(const std::string& time, const Context& c) {
    if (them_.empty()) return {};
    Answer a{"who_where", ended() && ended()->won, took_ * 1000, {}, {}, {}, int(them_.size()), found_};
    if (!clicks_.empty()) a.offCm = std::round(off_);
    return {answerLine(time, c, a)};
}

// ---- thinking on the way

void ThinkDrill::began() {
    RouteDrill::began();
    question_.reset();
    all_.clear();
    written_ = 0;
    lastShot_ = said_ = -9;
    nextAt_ = between(3, 6);
    right_ = 0;
}

void ThinkDrill::ask() {
    std::vector<std::string> names;
    std::optional<size_t> last;
    for (size_t i = 0; i < route().angles.size(); i++) {
        const std::string& n = route().angles[i].callout;
        if (!n.empty() && std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
        if (angles().tries()[i].opened && !n.empty()) last = i;
    }
    int kind = int(rng_() % 3);
    if (kind == 2 && (!last || names.size() < 3)) kind = int(rng_() % 2);
    Question q;
    std::vector<std::string> choices;  // the right one first
    if (kind == 0) {
        kind_ = "alive";
        q.text = "How many of them have you killed in this round?";
        choices = {std::to_string(kills_), std::to_string(kills_ + 1), std::to_string(kills_ ? kills_ - 1 : 2)};
    } else if (kind == 1) {
        kind_ = "time";
        q.text = "How long has this round been going?";
        const int s = std::max(5, int(std::lround(played_ / 5)) * 5);
        choices = {"about " + std::to_string(s) + " seconds", "about " + std::to_string(s + 10 + 5 * int(rng_() % 2)) + " seconds", "about " + std::to_string(s > 12 ? s - 10 : s + 25) + " seconds"};
    } else {
        kind_ = "last_seen";
        q.text = "Which place opened last?";
        const std::string right = route().angles[*last].callout;
        choices = {right};
        std::shuffle(names.begin(), names.end(), rng_);
        for (const std::string& n : names)
            if (n != right && choices.size() < 3) choices.push_back(n);
    }
    std::vector<int> order{0, 1, 2};
    std::shuffle(order.begin(), order.end(), rng_);
    for (size_t k = 0; k < order.size(); k++) {
        q.choices.push_back(choices[size_t(order[k])]);
        if (order[k] == 0) right_choice_ = int(k);
    }
    question_ = std::move(q);
    askedAt_ = played_;
    heights_.clear();
}

void ThinkDrill::answers(int choice) {
    if (!question_ || choice < 0) return;
    One o{kind_, choice == right_choice_, (played_ - askedAt_) * 1000, {}};
    if (!heights_.empty()) {
        std::nth_element(heights_.begin(), heights_.begin() + std::ptrdiff_t(heights_.size() / 2), heights_.end());
        o.height = heights_[heights_.size() / 2];
    }
    right_ += o.right;
    say_ = o.right ? "Right." : "No: " + question_->choices[size_t(right_choice_)] + ".";
    if (o.height && std::fabs(*o.height) > 1.5f) say_ += *o.height < 0 ? " Your crosshair dropped while you were thinking." : " Your crosshair went up while you were thinking.";
    said_ = played_ + 2.2f;
    all_.push_back(std::move(o));
    question_.reset();
    nextAt_ = played_ + between(4, 8);
}

void ThinkDrill::watch(float dt) {
    RouteDrill::watch(dt);
    if (ended()) {
        question_.reset();
        return;
    }
    if (question_) {
        if (const auto n = next()) heights_.push_back(-offFrom(me_.feet + Vec3{0, 0, me_.eye}, me_.yaw, me_.pitch, angles().head(*n)).height);
        if (played_ - askedAt_ > 7) answers(right_choice_ == 2 ? 0 : 2);  // no answer is a wrong one
        return;
    }
    // never in a fight
    if (played_ > nextAt_ && played_ - lastShot_ > 1.5f) ask();
}

std::string ThinkDrill::summary() const {
    std::string s = all_.empty() ? "" : std::to_string(right_) + " of " + std::to_string(all_.size()) + " questions right. ";
    int low = 0;
    for (const One& o : all_) low += o.height && *o.height < -1.5f;
    if (low) s += "Your crosshair dropped while thinking " + std::to_string(low) + (low == 1 ? " time. " : " times. ");
    return s + RouteDrill::summary();
}

std::vector<std::string> ThinkDrill::lines(const std::string& time, const Context& c) {
    std::vector<std::string> r;
    for (; written_ < all_.size(); written_++) {
        const One& o = all_[written_];
        r.push_back(answerLine(time, c, {o.kind, o.right, o.ms, o.height, {}, {}, {}, {}}));
    }
    return r;
}

}
