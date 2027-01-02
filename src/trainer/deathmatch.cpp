#include "trainer/deathmatch.h"
#include <algorithm>
#include <cmath>

namespace trainer {

Deathmatch::Deathmatch(Setup setup, std::shared_ptr<const MapData> map, const World& world, std::shared_ptr<const Ways> ways)
    : CrowdDrill("deathmatch", setup.teams ? "team" : "free", cardFor("deathmatch", "Deathmatch"), world, std::move(ways)), setup_(std::move(setup)), map_(std::move(map)) {
    if (setup_.teams) setup_.enemies = 5;
    setup_.enemies = std::clamp(setup_.enemies, 1, 13);
    if (ways_) places_ = spreadOver(*ways_, 900, 260);
    for (const auto* more : {&map_->places.defenders, &map_->places.attackers})
        for (size_t k = 0; k < more->size(); k += 3) places_.push_back((*more)[k]);
    plan_ = draw(rng_);
}

DrillPlace Deathmatch::place() const {
    DrillPlace p = Exercise::place();
    p.bots.living = setup_.teams ? 9 : setup_.enemies;
    p.heals = true;  // as in the game: each kill heals
    return p;
}

DrillPlan Deathmatch::draw(std::mt19937& rng) {
    DrillPlan p;
    p.title = setup_.teams ? "Team deathmatch" : "Deathmatch";
    p.seconds = 0;
    if (!places_.empty()) {
        p.start = places_[rng() % places_.size()];
        if (const auto feet = rest(world(), p.start, 60, 200)) p.start = *feet;
        p.yaw = std::uniform_real_distribution<float>(-3.14f, 3.14f)(rng);
    }
    return p;
}

Vec3 Deathmatch::somewhere() {
    // of a few that nobody sees, the farthest one from everybody
    std::vector<Vec3> others;
    if (there_) others.push_back(sees_ ? me_.feet : plan_.start);
    for (size_t k = 0; crowd_ && k < crowd_->size(); k++) {
        if (crowd_->alive(k)) others.push_back(crowd_->scene().actors[k + 1].feet);
        else if (k < backAt_.size() && backAt_[k] < 0) others.push_back(crowd_->member(k).feet);
    }
    Vec3 best = plan_.start;
    float most = -1e9f;
    for (int tries = 0; tries < 40 && !places_.empty(); tries++) {
        const Vec3 p = places_[rng_() % places_.size()];
        float near_ = 1e9f;
        for (const Vec3& o : others) near_ = std::min(near_, flatDistance(o, p));
        float worth = std::min(near_, 3500.f) + between(0, 900);
        if (worth <= most) continue;
        if (std::any_of(others.begin(), others.end(), [&](const Vec3& o) { return flatDistance(o, p) < 7000 && world().sees(o + Vec3{0, 0, 175}, p + Vec3{0, 0, 150}); })) worth -= 3000;
        if (worth <= most) continue;
        const auto feet = rest(world(), p, 60, 200);
        if (feet) best = *feet, most = worth;
    }
    return best;
}

void Deathmatch::began() {
    mine_ = deaths_ = ours_ = theirs_ = 0;
    meBack_ = -1;
    lastAtMe_ = -1;
    there_ = true;
    CrowdDrill::began();
}

void Deathmatch::fill(Crowd& crowd) {
    crowd.shootsPlayer = setup_.shoots;
    crowd.calls = setup_.teams ? 1.f : -1.f;
    const int all = setup_.teams ? 9 : setup_.enemies;
    kills_of_.assign(size_t(all), 0);
    backAt_.assign(size_t(all), -1);
    static constexpr int kGuns[]{13, 13, 13, 12, 12, 13, 12, 17, 15, 14, 13, 12, 5};
    std::vector<Vec3> taken{plan_.start};
    for (int k = 0; k < all; k++) {
        Crowd::Member m;
        m.person = personOf(setup_.habits.get(), setup_.rank, rng_);
        // everybody for himself: nobody is of anybody's team
        m.team = setup_.teams ? (k < 4 ? 0 : 1) : k + 1;
        m.gun = kGuns[rng_() % std::size(kGuns)];
        m.life = setup_.armor ? 150.f : 100.f;
        m.agent = k;
        m.name = (setup_.teams && k < 4 ? "Teammate " : "Enemy ") + std::to_string(setup_.teams && k >= 4 ? k - 3 : k + 1);
        Vec3 best;
        float most = -1;
        for (int tries = 0; tries < 16 && !places_.empty(); tries++) {
            const Vec3 p = places_[rng_() % places_.size()];
            float near_ = 1e9f;
            for (const Vec3& t : taken) near_ = std::min(near_, flatDistance(t, p));
            if (near_ <= most) continue;
            if (const auto feet = rest(world(), p, 60, 200)) best = *feet, most = near_;
        }
        taken.push_back(best);
        m.feet = best;
        m.yaw = between(-3.1f, 3.1f);
        m.goal.kind = Goal::Hunt;
        m.goal.leash = 1e6f;
        crowd.add(std::move(m));
    }
}

void Deathmatch::killed(int who, bool) {
    if (who >= 0 && size_t(who) < backAt_.size()) backAt_[size_t(who)] = played_ + between(1.5f, 3);
}

void Deathmatch::playerDied() {
    if (!there_) return;
    there_ = false;
    deaths_++;
    meBack_ = played_ + 1.6f;
    // whoever did it
    int by = lastAtMe_;
    for (const Crowd::Shot& s : crowd_->hits)
        if (s.to == 0) by = s.from - 1;
    if (by >= 0) kills_of_[size_t(by)]++;
    if (setup_.teams) theirs_++;
}

std::optional<CrowdDrill::Back> Deathmatch::comesBack() {
    if (there_ || ended() || played_ < meBack_) return {};
    const Vec3 at = somewhere();
    there_ = true;
    // towards the open
    float yaw = 0, most = -1;
    for (int k = 0; k < 12; k++) {
        const float y = float(k) * .5236f;
        const Vec3 eye = at + Vec3{0, 0, 170};
        const RayHit h = world().raycast(eye, eye + heading(y, 0) * 4000);
        if (const float d = h.found ? h.t : 1; d > most) most = d, yaw = y;
    }
    return Back{at, yaw};
}

std::vector<std::pair<int, int>> Deathmatch::standing() const {
    std::vector<std::pair<int, int>> r{{-1, mine_}};
    for (size_t k = 0; k < kills_of_.size(); k++) r.push_back({int(k), kills_of_[k]});
    std::stable_sort(r.begin(), r.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return r;
}

int Deathmatch::place_() const {
    int better = 0;
    for (const int k : kills_of_) better += k > mine_;
    return better + 1;
}

void Deathmatch::watch(float) {
    for (size_t k = 0; k < backAt_.size(); k++)
        if (backAt_[k] >= 0 && played_ >= backAt_[k]) {
            backAt_[k] = -1;
            crowd_->back(k, somewhere(), between(-3.1f, 3.1f));
        }
    for (const Crowd::Shot& s : crowd_->hits)
        if (s.to == 0) lastAtMe_ = s.from - 1;
    crowd_->hits.clear();
    for (const auto& [who, by] : crowd_->falls) {
        const int team = crowd_->member(size_t(who)).team;
        if (by == 0) mine_++;
        else if (by > 0) kills_of_[size_t(by - 1)]++;
        if (setup_.teams) (team == 1 ? ours_ : theirs_)++;
    }
    crowd_->falls.clear();
    const int best = setup_.teams ? std::max(ours_, theirs_) : standing()[0].second;
    if (best < setup_.kills && played_ < float(setup_.minutes) * 60) return;
    const bool won = setup_.teams ? ours_ > theirs_ : place_() == 1;
    finish(won, won ? "VICTORY" : "DEFEAT", "cleared", setup_.teams ? std::to_string(ours_) + " - " + std::to_string(theirs_) : "PLACE " + std::to_string(place_()) + " OF " + std::to_string(kills_of_.size() + 1));
}

std::optional<std::pair<int, int>> Deathmatch::score() const {
    if (setup_.teams) return std::pair{ours_, theirs_};
    int best = 0;
    for (const int k : kills_of_) best = std::max(best, k);
    return std::pair{mine_, best};
}

std::vector<std::pair<const char*, std::string>> Deathmatch::columns() const {
    return {{"KILLS", std::to_string(mine_)}, {"DEATHS", std::to_string(deaths_)}, {"PLACE", setup_.teams ? "-" : std::to_string(place_())}};
}

std::string Deathmatch::summary() const {
    if (!ended()) return {};
    return std::to_string(mine_) + " kills and " + std::to_string(deaths_) + " deaths" + (setup_.teams ? "." : ", place " + std::to_string(place_()) + " of " + std::to_string(kills_of_.size() + 1) + ".") + " The whole report is in the menu, in REPORT.";
}

std::vector<std::string> Deathmatch::report(const std::string& time, const Context& c, const RoundReport& r) {
    JsonLine l = lineFor("game", time, c);
    const auto middle = [](std::vector<float> v) -> std::optional<float> {
        if (v.empty()) return std::nullopt;
        std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
        return v[v.size() / 2];
    };
    std::vector<float> heights, sides;
    for (const Fight& f : r.fights) {
        if (f.height) heights.push_back(*f.height);
        if (f.side) sides.push_back(std::fabs(*f.side));
    }
    l.text("result", !ended() ? "left" : ended()->won ? "won" : "lost").number("place", setup_.teams ? std::nullopt : std::optional(place_())).number("kills", mine_).number("deaths", deaths_);
    l.number("seconds", double(played_), 1).number("enemies", setup_.enemies).number("fights", int(r.fights.size())).number("bullets", r.bullets).number("moving_bullets", r.movingBullets);
    l.number("bursts", r.bursts).number("burst_mean", double(r.bursts ? float(r.bullets) / float(r.bursts) : 0), 1).number("first_bullets_moving", r.burstsMoving);
    l.number("hits_head", r.head).number("hits_body", r.body).number("hits_leg", r.leg).number("height_deg", middle(heights), 1).number("side_deg", middle(sides), 1);
    l.text("mistake", mistakeName(r.mistake()));
    return {l.done()};
}

}
