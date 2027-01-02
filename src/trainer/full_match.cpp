#include "trainer/full_match.h"
#include "game/ui/language.h"
#include "trainer/belongings.h"
#include <algorithm>
#include <cmath>

namespace trainer {

// ---- the money

int Purse::costOf(int thing) const {
    const size_t slot = isPistol(thing) ? 1 : 0;
    return priceOf(thing) - paid_[slot];
}

bool Purse::buy(int thing) {
    if (!isGun(thing)) return false;
    const size_t slot = isPistol(thing) ? 1 : 0;
    int& mine = slot ? pistol : rifle;
    if (mine == thing) return true;
    const int cost = costOf(thing);
    if (cost > credits) return false;
    credits -= cost;
    paid_[slot] = priceOf(thing);
    mine = thing;
    return true;
}

bool Purse::shield(int points) {
    if (points == armor) return true;
    const int cost = (points >= 50 ? kHeavyShield : points > 0 ? kLightShield : 0) - paidArmor_;
    if (cost > credits || points < armor - (paidArmor_ ? 50 : 0)) return false;
    credits -= cost;
    paidArmor_ += cost;
    armor = points;
    return true;
}

bool Purse::abilities() {
    while (smokes < kSmokes && credits >= kSmoke) credits -= kSmoke, smokes++;
    while (updrafts < kUpdrafts && credits >= kUpdraft) credits -= kUpdraft, updrafts++;
    return smokes == kSmokes && updrafts == kUpdrafts;
}

void Purse::opens() {
    paid_ = {};
    paidArmor_ = 0;
}

void Purse::best(bool spendsAll) {
    const int vandal = thingOf("Vandal"), spectre = thingOf("Spectre"), sheriff = thingOf("Sheriff"), ghost = thingOf("Ghost");
    // what can be spent and still have a rifle and a shield in the next round
    int spare = spendsAll || credits >= 3900 ? credits : credits + afterLosing(lost) - 3900;
    const auto can = [&](int cost) { return cost <= std::min(spare, credits); };
    const auto pay = [&](bool done, int before) { if (done) spare -= before - credits; };
    const auto gun = [&](int thing) { const int b = credits; pay(buy(thing), b); };
    const auto cover = [&](int points) { const int b = credits; pay(shield(points), b); };
    if (rifle == kNothing) {
        if (can(priceOf(vandal) + kLightShield)) gun(vandal);
        else if (can(priceOf(spectre) + kLightShield)) gun(spectre);
        else if (pistol == 0 && can(priceOf(sheriff) + kLightShield)) gun(sheriff);
        else if (pistol == 0 && can(priceOf(ghost))) gun(ghost);
    }
    if (armor < 50 && can(kHeavyShield)) cover(50);
    else if (armor < 25 && can(kLightShield)) cover(25);
    if (can(kSmoke)) abilities();
}

void Purse::ends(bool won, bool lives, int kills, bool spike) {
    credits += 200 * kills + (spike ? 300 : 0) + (won ? 3000 : afterLosing(lost));
    credits = std::min(credits, kMost);
    lost = won ? 0 : lost + 1;
    if (!lives) rifle = kNothing, pistol = 0, armor = 0, smokes = updrafts = 0;
}

int FullMatch::Money::spends(bool all) const {
    if (all || credits >= 3900) return std::min(credits, 5200);
    return std::clamp(credits + Purse::afterLosing(lost) - 3900, 0, credits);
}

// ---- the match

namespace {
    Card cardOf(const FullMatch::Setup& s) {
        Card c;
        c.id = "full-match";
        c.title = s.again ? "The same match again" : "Full match";
        c.advice.goal = "Win 13 rounds against " + std::to_string(s.enemies) + (s.enemies == 1 ? " enemy" : " enemies") + " who play rounds of real matches.";
        c.advice.todo = {"Hold where two of them cannot see you at once", "Kill one and move: they remember where you were", "On attack you carry the spike: hold the spike key on a site"};
        c.advice.avoid = "Going back to the same angle";
        return c;
    }
    constexpr float kNearMe = 1100, kNearThem = 700;  // cm: how close they know of somebody without seeing him
}

FullMatch::FullMatch(std::shared_ptr<RealRounds> rounds, Setup setup, const World& world, std::shared_ptr<const Ways> ways)
    : CrowdDrill("training", "full-match", cardOf(setup), world, std::move(ways)), rounds_(std::move(rounds)), setup_(std::move(setup)) {
    plan_.title = card.title;
}

void FullMatch::reset(unsigned seed) {
    number_ = mine_ = theirs_ = 0;
    attacks_ = setup_.attacksFirst;
    firstOfHalf_ = true;
    lives_ = false;
    purse = {};
    theirMoney_ = {};
    kills0_.clear();
    story_.clear();
    startAt_ = -1;
    CrowdDrill::reset(seed);
}

DrillPlace FullMatch::place() const {
    DrillPlace p = CrowdDrill::place();
    p.heals = false;
    return p;
}

std::vector<std::pair<const char*, std::string>> FullMatch::columns() const {
    int kills = 0, deaths = 0;
    for (const Told& t : story_) kills += t.kills, deaths += t.by.has_value();
    return {{tr("KILLS"), std::to_string(kills + (ended() ? 0 : kills_))}, {tr("DEATHS"), std::to_string(deaths)}, {"CREDITS", std::to_string(purse.credits)}};
}

DrillPlan FullMatch::draw(std::mt19937& rng) {
    number_++;
    firstOfHalf_ = number_ == 1 || number_ == kHalf + 1;
    if (setup_.again) {
        // the same round of it, and my side is the one I had
        const auto& all = rounds_->all();
        const int me = setup_.again->me(), mine = me == kNobody ? 1 : setup_.again->fighters[size_t(me)].team;
        real_ = nullptr;
        for (const RealTeam& t : all)
            if (t.match == setup_.again && t.team != mine && t.round == std::min(number_, int(setup_.again->rounds.size())) - 1) real_ = &t;
        if (real_) attacks_ = !real_->attacks;
    } else {
        if (number_ == kHalf + 1 || number_ > 2 * kHalf) attacks_ = number_ > 2 * kHalf ? !attacks_ : !setup_.attacksFirst;
        remembers();
        const bool all = lastOfHalf();
        real_ = rounds_->draw(!attacks_, firstOfHalf_, firstOfHalf_ ? 800 : theirMoney_.spends(all), rng, answer_ == Avoids ? known_ : std::vector<Vec3>{});
    }
    if (firstOfHalf_ && number_ > 1) purse = {}, theirMoney_ = {}, lives_ = false;
    purse.opens();
    purse.best(firstOfHalf_ || lastOfHalf());
    DrillPlan p;
    p.title = card.title;
    p.defense = !attacks_;
    p.seconds = 0;  // the clock is kept here
    starts_.clear();
    play_.reset();
    if (!real_) return p;
    p.map = real_->match->map;
    play_.emplace(*real_->match);
    play_->open(real_->round);
    for (int seat = 0; seat < kSeats; seat++)
        if (real_->match->fighters[size_t(seat)].team != real_->team && play_->at(seat, 100).there) starts_.push_back(seat);
    // mine, or the one of a Jett, or anybody's
    if (startAt_ < 0 || setup_.again) {
        startAt_ = 0;
        for (size_t k = 0; k < starts_.size(); k++)
            if (real_->match->fighters[size_t(starts_[k])].agent == "Jett") startAt_ = int(k);
        for (size_t k = 0; k < starts_.size(); k++)
            if (starts_[k] == real_->match->me()) startAt_ = int(k);
    }
    if (starts_.empty()) return p;
    startAt_ %= int(starts_.size());
    const Seen s = play_->at(starts_[size_t(startAt_)], 100);
    const auto feet = rest(world(), s.feet, 60, 120);
    p.start = feet ? *feet : s.feet;
    p.yaw = s.yaw;
    return p;
}

void FullMatch::startsAt(int step) {
    if (starts_.empty() || !buys() || !play_) return;
    const int n = int(starts_.size());
    startAt_ = ((startAt_ + step) % n + n) % n;
    const Seen s = play_->at(starts_[size_t(startAt_)], 100);
    const auto feet = rest(world(), s.feet, 60, 120);
    plan_.start = feet ? *feet : s.feet;
    plan_.yaw = s.yaw;
    if (setup_.mates) began();  // whoever stood there is not one of mine now
}

void FullMatch::began() {
    acted_ = -1;
    chose_ = -1e9, waitsUntil_ = -1;
    objects_ = 0;
    seen_.clear();
    spike_.reset();
    carrier_ = planting_ = kFloor;
    theirPlant_ = myPlant_ = think_ = toSpike_ = 0;
    iPlant_ = iPlanted_ = iDefused_ = alarm_ = false;
    alarmSite_.clear();
    comes_.clear();
    met_ = false;
    diedAt_.reset(), by_.reset(), skipped_.reset();
    choice_ = RealRounds::GoOn;
    smoked_.assign(known_.size(), false);
    CrowdDrill::began();
}

void FullMatch::fill(Crowd& crowd) {
    seats_.clear();
    places_.fill(-1);
    crowd.shootsPlayer = setup_.shoots;
    if (!play_) return;
    const Match& m = *real_->match;
    const Round& r = play_->round();
    contact_ = firstContact(r);
    // where it goes: as in the match, or to the place where others planted that was nearest to most of them
    const RealPlace* to = r.planted ? nullptr : rounds_->plantNear(attacks_ || starts_.empty() ? plan_.start : play_->at(starts_[0], std::min<double>(contact_, play_->last())).feet);
    plantAt_ = r.planted ? r.plant.at : to ? to->at : Vec3{};
    site_ = r.planted ? r.plant.site : to ? to->site : "";

    std::vector<int> theirs, mine;
    int carries = kNobody;
    for (const Mark& c : r.carries)
        if (c.who != kNobody && (c.ms <= 0 || carries == kNobody)) carries = c.who;
    for (int seat = 0; seat < kSeats; seat++)
        if (m.fighters[size_t(seat)].team == real_->team && play_->at(seat, 100).there) theirs.push_back(seat);
    std::shuffle(theirs.begin(), theirs.end(), rng_);
    // with fewer of them, never without whoever plants
    std::stable_sort(theirs.begin(), theirs.end(), [&](int a, int b) { const auto needed = [&](int s) { return (r.planted && r.plant.who == s) * 2 + (carries == s); }; return needed(a) > needed(b); });
    if (theirs.size() > size_t(setup_.enemies)) theirs.resize(size_t(setup_.enemies));
    for (size_t k = 0; k < starts_.size(); k++)
        if (int(k) != startAt_ && mine.size() < size_t(setup_.mates)) mine.push_back(starts_[k]);

    const auto people = setup_.habits.get();
    for (const auto* side : {&theirs, &mine})
        for (const int seat : *side) {
            const Seen s = play_->at(seat, 0);
            Crowd::Member q;
            q.person = personOf(people, setup_.rank, rng_);
            q.team = side == &mine ? 0 : 1;
            q.gun = isGun(s.thing) ? s.thing : 0;
            // with the knife in the hands at the start, the gun he takes out next
            if (!isGun(s.thing))
                for (const Held& h : r.held)
                    if (h.who == seat && isGun(h.thing) && h.ms < 25000 && priceOf(h.thing) >= priceOf(q.gun)) q.gun = h.thing;
            q.life = std::max(100.f, s.health + s.armour);
            q.agent = seat;
            q.name = m.fighters[size_t(seat)].label;
            q.feet = s.feet;
            q.yaw = s.yaw;
            q.goal.at = s.feet;
            q.goal.yaw = s.yaw;
            places_[size_t(seat)] = crowd.add(std::move(q));
            seats_.push_back(seat);
            crowd.follow(seats_.size() - 1);
        }
    told_.assign(seats_.size(), false);
    if (attacks_) carrier_ = kMe;
    else if (carries != kNobody && places_[size_t(carries)] >= 0) carrier_ = places_[size_t(carries)];
    else if (!theirs.empty()) carrier_ = 0;

    crowd.script = [this](size_t k) -> std::optional<Seen> {
        if (ms() > play_->last()) return std::nullopt;
        const Seen s = play_->at(seats_[k], ms());
        return s.there ? std::optional(s) : std::nullopt;
    };
    crowd.wakes = [this](size_t k) {
        const Seen s = play_->at(seats_[k], ms());
        if (isGun(s.thing)) crowd_->member(k).gun = s.thing;
        crowd_->mind(k).sniper = isSniper(BotGun(crowd_->member(k).gun));
        orders(k);
    };
    crowd.uses = [this](size_t k) {
        const int team = crowd_->member(k).team;
        if (spike_) {
            if (spike_->state() != Spike::Planted || (team == 0) == spike_->ours()) return false;
            spike_->hold(int(k));
            return true;
        }
        if (team != attackers() || carrier_ != int(k)) return false;
        planting_ = int(k);
        return true;
    };
}

bool FullMatch::livesIn(int team) const { return crowd_ && (crowd_->living(team) > 0 || (team == 0 && there_)); }

// ---- what the match says that happens, while it still happens

BotPilot::Led FullMatch::lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) {
    if (wait_ <= 0 && acted_ < ms() && play_) {
        act(bots, acted_, ms());
        acted_ = ms();
    }
    return CrowdDrill::lead(which, bots, world, player, dt);
}

void FullMatch::act(Bots& bots, double after, double until) {
    const Round& r = play_->round();
    const auto follows = [&](int seat) { return seat != kNobody && places_[size_t(seat)] >= 0 && crowd_->alive(size_t(places_[size_t(seat)])) && crowd_->scripted(size_t(places_[size_t(seat)])); };
    // a bullet is only for somebody who is there
    Playback::between(r.shots, after, until, [&](const Shot& x) {
        if (!follows(x.who) || !isGun(x.thing)) return;
        bool meant = setup_.mates >= 4;
        for (const Blow& b : r.blows) meant |= b.from == x.who && std::abs(b.ms - x.ms) < 900 && follows(b.to);
        const Seen s = play_->at(x.who, x.ms);
        if (meant && s.there) crowd_->shows(size_t(places_[size_t(x.who)]), bots, s.feet + Vec3{0, 0, s.eye()}, x.known ? heading(x.yaw * kDegree, x.pitch * kDegree) : heading(s.yaw, s.pitch));
    });
    Playback::between(r.deaths, after, until, [&](const Death& d) {
        if (!follows(d.victim)) return;
        const size_t k = size_t(places_[size_t(d.victim)]);
        // nobody killed him here: he goes on by himself
        if (!follows(d.killer)) return crowd_->wake(k);
        const Seen s = play_->at(d.victim, d.ms - 1), q = play_->at(d.killer, d.ms);
        crowd_->kills(k, bots, places_[size_t(d.killer)], d.thing, d.head, d.wall, s.feet - q.feet);
    });
    // the one who has the spike, while he does what he did
    Playback::between(r.carries, after, until, [&](const Mark& c) {
        if (spike_ || carrier_ < 0 || !crowd_->scripted(size_t(carrier_))) return;
        if (follows(c.who) && crowd_->member(size_t(places_[size_t(c.who)])).team == attackers()) carrier_ = places_[size_t(c.who)];
    });
    if (r.planted && !spike_ && r.plant.ms > after && r.plant.ms <= until && follows(r.plant.who) && (carrier_ == places_[size_t(r.plant.who)] || (carrier_ >= 0 && crowd_->scripted(size_t(carrier_))))) {
        spike_.emplace(SpikeSpot{r.plant.at, r.plant.yaw * kDegree, Spike::kFuse}, attacks_);
        carrier_ = kOut;
        plantAt_ = r.plant.at;
    }
    // and the abilities of who is alive
    for (; objects_ < r.objects.size() && r.objects[objects_].begins() <= until; objects_++) {
        const Object& o = r.objects[objects_];
        const int k = places_[size_t(o.who)];
        if (k < 0 || (o.begins() > 200 && (!crowd_->alive(size_t(k)) || (!crowd_->scripted(size_t(k)) && crowd_->mind(size_t(k)).busy())))) continue;
        seen_.push_back(o);
    }
}

// Whoever sees somebody, or hears him close, does not follow the match any more.
void FullMatch::wakeUps() {
    const auto& scene = crowd_->scene();
    const Round& r = play_->round();
    for (size_t k = 0; k < seats_.size(); k++) {
        if (!crowd_->alive(k) || !crowd_->scripted(k)) continue;
        const int team = crowd_->member(k).team;
        const auto& known = crowd_->mind(k).contacts();
        bool wakes = false;
        for (size_t a = 0; a < known.size() && !wakes; a++) {
            if (a > 0 && crowd_->scripted(a - 1)) continue;  // what happens between two who follow the match is in the match
            const Mind::Contact& c = known[a];
            wakes = c.seen || (scene.now - c.known < .3 && flatDistance(c.at, feetOf(k)) < (a == 0 ? kNearMe : kNearThem));
        }
        // the others of the match are not here: the defenders do not run to a fight that there is not
        if (team != attackers() && setup_.mates < 4 && ms() > contact_) wakes = true;
        // his next fight is with one of them who is doing something else now
        for (const Blow& b : r.blows) {
            if (wakes || b.ms < ms() || b.ms > ms() + 700 || (b.from != seats_[k] && b.to != seats_[k])) continue;
            const int other = b.from == seats_[k] ? b.to : b.from;
            if (other == kNobody || places_[size_t(other)] < 0) continue;
            const size_t o = size_t(places_[size_t(other)]);
            wakes = !crowd_->alive(o) || !crowd_->scripted(o);
        }
        // they were going to plant by now, and something changed
        if (team == attackers() && !spike_ && r.planted && ms() > r.plant.ms + 500) wakes = true;
        if (spike_ && !r.planted) wakes = true;
        if (spike_ && iPlanted_) wakes = true;
        if (wakes) crowd_->wake(k);
    }
}

// ---- what each one does by himself

std::optional<RealPlace> FullMatch::freePlace(const std::vector<RealPlace>& all, size_t forWho) const {
    const RealPlace* best = nullptr;
    float least = 1e9f;
    for (const RealPlace& p : all) {
        bool taken = false;
        for (size_t j = 0; j < seats_.size(); j++) taken |= j != forWho && crowd_->alive(j) && !crowd_->scripted(j) && flatDistance(crowd_->mind(j).goal.at, p.at) < 350;
        if (taken) continue;
        if (const float d = flatDistance(p.at, feetOf(forWho)); d < least) least = d, best = &p;
    }
    return best ? std::optional(*best) : std::nullopt;
}

void FullMatch::goTo(size_t k, const RealPlace& place, float starts) {
    Goal g;
    g.kind = Goal::Go;
    const auto feet = rest(world(), place.at, 60, 120);
    g.at = feet ? *feet : place.at;
    g.yaw = place.yaw;
    g.leash = 1500;
    g.starts = starts;
    crowd_->mind(k).goal = g;
}

void FullMatch::orders(size_t k) {
    const int team = crowd_->member(k).team;
    const bool attacker = team == attackers();
    Goal stay;
    stay.at = crowd_->scene().actors.size() > k + 1 && crowd_->alive(k) ? feetOf(k) : crowd_->member(k).feet;
    stay.yaw = crowd_->scene().actors[k + 1].yaw;
    stay.leash = attacker ? 2200.f : 1500.f;
    crowd_->mind(k).goal = stay;
    if (spike_) {
        if (attacker) {
            if (const auto p = freePlace(rounds_->afterPlant(spike_->pos()), k)) goTo(k, *p, between(0, 1));
        } else {
            // near the spike, each one from where he is
            const float turn = between(0, 6.2831853f);
            goTo(k, {spike_->pos() + heading(turn) * between(250, 700), turn, ""}, between(0, 2));
        }
        return;
    }
    if (!attacker) return;  // he holds, until he hears where to go
    switch (choice_) {
        case RealRounds::Wait: return;
        case RealRounds::Save: goTo(k, {play_->at(seats_[k], 0).feet, stay.yaw + 3.14159f, ""}, between(0, 1)); return;
        default: break;
    }
    if (carrier_ == int(k)) {
        Goal g;
        g.kind = Goal::Spike;
        g.at = plantAt_;
        g.leash = 1500;
        g.starts = between(.3f, 1.5f);
        crowd_->mind(k).goal = g;
    } else if (carrier_ == kFloor) {
        goTo(k, {dropped_, stay.yaw, ""}, between(0, .6f));
    } else {
        const auto p = freePlace(rounds_->afterPlant(plantAt_), k);
        goTo(k, p ? *p : RealPlace{plantAt_, stay.yaw, ""}, between(0, .8f));
    }
}

void FullMatch::sendAttackers() {
    for (size_t k = 0; k < seats_.size(); k++)
        if (crowd_->alive(k) && !crowd_->scripted(k) && crowd_->member(k).team == attackers()) orders(k);
}

// After losing somebody: what real teams did then, as often as they did it.
void FullMatch::choose() {
    if (spike_ || ended() || crowd_->scene().now - chose_ < 6) return;
    chose_ = crowd_->scene().now;
    const auto parts = rounds_->choices();
    choice_ = RealRounds::Choice(std::discrete_distribution<int>(parts.begin(), parts.end())(rng_));
    if (choice_ == RealRounds::Save && (crowd_->living(attackers()) > 2 || ms() < 45000)) choice_ = RealRounds::Wait;
    if (choice_ == RealRounds::Change) {
        std::vector<const RealPlace*> other;
        for (const RealPlace& p : rounds_->plants())
            if (p.site != site_) other.push_back(&p);
        if (other.empty() || ms() > 75000) choice_ = RealRounds::GoOn;
        else {
            const RealPlace& p = *other[rng_() % other.size()];
            plantAt_ = p.at, site_ = p.site;
        }
    }
    if (choice_ == RealRounds::Wait) waitsUntil_ = ms() + double(between(7000, 15000));
    if (choice_ != RealRounds::GoOn)
        for (size_t k = 0; k < seats_.size(); k++)
            if (crowd_->alive(k) && crowd_->member(k).team == attackers()) crowd_->wake(k);
    sendAttackers();
}

void FullMatch::alarm(const Vec3& where) {
    const RealPlace* at = rounds_->plantNear(where);
    if (!at || (alarm_ && at->site == alarmSite_)) return;
    alarm_ = true;
    alarmSite_ = at->site;
    comes_.clear();
    size_t stays = 0;
    for (size_t j = 0; j < seats_.size(); j++) {
        if (!crowd_->alive(j) || crowd_->member(j).team == attackers()) continue;
        const RealPlace* his = rounds_->plantNear(feetOf(j));
        if (!his || his->site == alarmSite_) continue;
        if (between(0, 1) < rounds_->comes()) comes_.push_back({j, ms() + double(between(1500, 6000))});
        else stays++;
    }
    // somebody stays there
    if (!stays && comes_.size() > 1) comes_.pop_back();
}

// The defenders: who hears where the attack is comes from the other site, as often as real ones came.
void FullMatch::sendDefenders(float) {
    if (spike_) return;
    const int team = 1 - attackers();
    for (size_t k = 0; k < seats_.size(); k++) {
        if (!crowd_->alive(k) || crowd_->member(k).team != team) continue;
        const auto& known = crowd_->mind(k).contacts();
        for (size_t a = 0; a < known.size(); a++) {
            if (known[a].seen && crowd_->scene().actors[a].team != team) alarm(known[a].at);
        }
    }
    std::erase_if(comes_, [&](const auto& c) {
        if (ms() < c.second) return false;
        const size_t k = c.first;
        if (!crowd_->alive(k)) return true;
        crowd_->wake(k);
        const RealPlace* plant = nullptr;
        for (const RealPlace& p : rounds_->plants())
            if (p.site == alarmSite_ && (!plant || flatDistance(p.at, feetOf(k)) < flatDistance(plant->at, feetOf(k)))) plant = &p;
        if (!plant) return true;
        const auto p = freePlace(rounds_->defends(plant->at), k);
        goTo(k, p ? *p : *plant);
        return true;
    });
}

// One of them goes to the spike, and the others come near it; another one goes when he dies.
void FullMatch::sendToSpike(float dt) {
    if (!spike_ || spike_->state() != Spike::Planted) return;
    toSpike_ -= dt;
    if (toSpike_ > 0) return;
    toSpike_ = .5f;
    const int team = spike_->ours() ? 1 : 0;
    std::optional<size_t> goes;
    float least = 1e9f;
    for (size_t k = 0; k < seats_.size(); k++) {
        if (!crowd_->alive(k) || crowd_->member(k).team != team || crowd_->scripted(k)) continue;
        if (crowd_->mind(k).goal.kind == Goal::Spike) return;
        if (const float away = flatDistance(feetOf(k), spike_->pos()); away < least) least = away, goes = k;
    }
    // he waits for the others when there is time
    if (!goes || (spike_->left() > 22 && least > 1500 && crowd_->living(team) > 1)) return;
    Goal g;
    g.kind = Goal::Spike;
    g.at = spike_->pos();
    g.leash = 1500;
    crowd_->mind(*goes).goal = g;
}

// ---- the spike

bool FullMatch::canPlant(const Vec3& feet) const {
    if (!attacks_ || carrier_ != kMe || spike_ || wait_ > 0 || ended() || !there_) return false;
    if (setup_.site)
        if (const auto is = setup_.site(feet)) return *is;
    const RealPlace* p = rounds_->plantNear(feet);
    return p && flatDistance(p->at, feet) < 500 && std::fabs(p->at.z - feet.z) < 120;
}

void FullMatch::spikes(float dt) {
    if (spike_) return;
    const auto out = [&](const Vec3& at, float yaw) {
        spike_.emplace(SpikeSpot{at, yaw, Spike::kFuse}, attacks_);
        plantAt_ = at;
        carrier_ = kOut;
        for (size_t k = 0; k < seats_.size(); k++)
            if (crowd_->alive(k) && !crowd_->scripted(k)) orders(k);
    };
    // mine
    if (std::exchange(iPlant_, false) && canPlant(me_.feet)) {
        if (myPlant_ <= 0) crowd_->noise(Noise::Spike, me_.feet, 0, 2600);
        if ((myPlant_ += dt) >= kPlant) {
            iPlanted_ = true;
            return out(me_.feet, me_.yaw);
        }
    } else myPlant_ = 0;
    // the one of somebody else
    if (const int who = std::exchange(planting_, kFloor); who >= 0 && crowd_->alive(size_t(who))) {
        if (theirPlant_ <= 0) crowd_->noise(Noise::Spike, feetOf(size_t(who)), who + 1, 2600);
        if ((theirPlant_ += dt) >= kPlant) return out(feetOf(size_t(who)), crowd_->scene().actors[size_t(who) + 1].yaw);
    } else theirPlant_ = 0;
    // on the floor: whoever gets there has it
    if (carrier_ != kFloor) return;
    if (attacks_ && there_ && flatDistance(me_.feet, dropped_) < 130) {
        carrier_ = kMe;
        return sendAttackers();
    }
    for (size_t k = 0; k < seats_.size(); k++)
        if (crowd_->alive(k) && crowd_->member(k).team == attackers() && flatDistance(feetOf(k), dropped_) < 130) {
            carrier_ = int(k);
            crowd_->wake(k);
            return sendAttackers();
        }
}

// ---- what they learned about me

void FullMatch::remembers() {
    known_.clear();
    answer_ = Nothing;
    for (size_t k = 0; k < kills0_.size(); k++) {
        if (kills0_[k].attacked != attacks_ || number_ - kills0_[k].number > 6) continue;
        for (size_t j = 0; j < k; j++) {
            if (kills0_[j].attacked != attacks_ || number_ - kills0_[j].number > 6 || flatDistance(kills0_[j].from, kills0_[k].from) > 400) continue;
            if (std::none_of(known_.begin(), known_.end(), [&](const Vec3& p) { return flatDistance(p, kills0_[k].from) < 500; })) known_.push_back(kills0_[k].from);
            break;
        }
    }
    if (known_.empty()) return;
    answer_ = Answer(1 + int(rng_() % 3));
}

// On their way past it: a smoke on it, or the crosshair there before they can see it.
void FullMatch::looks() {
    if (answer_ != Smokes && answer_ != Expects) return;
    for (size_t p = 0; p < known_.size(); p++)
        for (size_t k = 0; k < seats_.size(); k++) {
            if (!crowd_->alive(k) || crowd_->member(k).team == 0 || flatDistance(feetOf(k), known_[p]) > 2800) continue;
            if (answer_ == Smokes && !smoked_[p]) {
                smoked_[p] = true;
                Object o;
                o.kind = Object::Smoke;
                o.id = 9000 + int(p);
                o.who = seats_[k];
                o.from = int(ms()) + 700;
                o.until = o.from + 15000;
                o.radius = 410;
                o.at = known_[p] + Vec3{0, 0, 100};
                o.name = "Smoke";
                seen_.push_back(o);
            }
            if (!told_[k] && (!crowd_->scripted(k) || flatDistance(feetOf(k), known_[p]) < kNearMe)) {
                told_[k] = true;
                crowd_->mind(k).told(0, known_[p], 120, crowd_->scene().now);
            }
        }
}

// ---- once per step

void FullMatch::tick(float dt) {
    CrowdDrill::tick(dt);
}

void FullMatch::watch(float dt) {
    if (!play_ || seats_.empty()) return finish(false, "NO ROUND TO PLAY", "time");
    wakeUps();
    spikes(dt);
    sendToSpike(dt);
    sendDefenders(dt);
    looks();
    if (waitsUntil_ > 0 && ms() > waitsUntil_) {
        waitsUntil_ = -1;
        choice_ = RealRounds::GoOn;
        sendAttackers();
    }
    // one of them met me: the ones who do not follow the match any more go on from where they are
    for (size_t k = 0; k < seats_.size() && !met_ && !attacks_; k++)
        if (crowd_->alive(k) && crowd_->member(k).team == 1 && !crowd_->mind(k).contacts().empty() && crowd_->mind(k).contacts()[0].seen) met_ = true, sendAttackers();
    if (spike_ && spike_->holder() == Spike::kPlayer && spike_->state() == Spike::Defused) iDefused_ = true;
    decide();
}

void FullMatch::decide() {
    const bool mineLive = livesIn(0), theyLive = crowd_->living(1) > 0;
    const auto ends = [&](bool won, const char* text, const char* how) {
        Told t;
        t.number = number_;
        t.won = won;
        t.attacked = attacks_;
        t.how = how;
        t.from = real_->match->id + "#" + std::to_string(play_->round().number);
        t.site = spike_ ? (rounds_->plantNear(spike_->pos()) ? rounds_->plantNear(spike_->pos())->site : site_) : site_;
        t.me = diedAt_ ? *diedAt_ : me_.feet;
        t.by = by_;
        t.kills = kills_;
        // the way most of them took: the one in the middle of them, some seconds before the fight began
        const double before = std::max(0., std::min<double>(contact_, ms()) - 4000);
        std::vector<Vec3> feet;
        for (size_t k = 0; k < seats_.size(); k++)
            if (crowd_->member(k).team == 1)
                if (const Seen s = play_->at(seats_[k], before); s.there) feet.push_back(s.feet);
        float least = 1e9f;
        for (const Vec3& a : feet) {
            float all = 0;
            for (const Vec3& b : feet) all += std::min(flatDistance(a, b), 1500.f);
            if (all < least) least = all, t.way = a, t.met = true;
        }
        story_.push_back(t);
        (won ? mine_ : theirs_)++;
        lives_ = there_;
        purse.ends(won, there_, kills_, iPlanted_ || iDefused_);
        const int alive = crowd_->living(1), all = std::max(1, setup_.enemies);
        int lost = 0;  // of mine
        for (size_t k = 0; k < seats_.size(); k++) lost += crowd_->member(k).team == 0 && !crowd_->alive(k);
        lost += !there_;
        // what they spent, less the guns they keep
        theirMoney_.credits -= int(float(std::min(real_->worth, theirMoney_.credits)) * (1 - .8f * float(alive) / float(all)));
        theirMoney_.credits = std::min(Purse::kMost, theirMoney_.credits + (won ? Purse::afterLosing(theirMoney_.lost) : 3000) + 200 * lost / all);
        theirMoney_.lost = won ? theirMoney_.lost + 1 : 0;
        finish(won, text, how);
    };
    if (ended()) return;
    if (skipped_) return ends(*skipped_, *skipped_ ? "YOUR TEAM WON IT" : "YOU DIED", "died");
    if (spike_) {
        if (spike_->state() == Spike::Defused) return ends(!spike_->ours(), "SPIKE DEFUSED", "defused");
        if (spike_->state() == Spike::Exploded) return ends(spike_->ours(), "SPIKE DETONATED", "exploded");
        // nobody is left to stop them, or to stop me
        if (spike_->ours() && !theyLive) return ends(true, "ALL OF THEM DEAD", "cleared");
        if (!spike_->ours() && !mineLive) return ends(false, "YOU DIED", "died");
        if (spike_->ours() && !mineLive && spike_->left() > 14) return ends(false, "THEY DEFUSED IT", "died");
        return;
    }
    if (!theyLive) return ends(true, "ALL OF THEM DEAD", "cleared");
    if (!mineLive) return ends(false, "YOU DIED", "died");
    if (played_ >= kRound && myPlant_ <= 0 && theirPlant_ <= 0) return ends(!attacks_, "TIME OUT", "time");
}

void FullMatch::killed(int who, bool byMe) {
    if (!play_ || ended()) return;
    if (byMe && crowd_->member(size_t(who)).team != 0) kills0_.push_back({me_.feet, number_, attacks_});
    const Vec3 at = feetOf(size_t(who));
    if (carrier_ == who) {
        carrier_ = kFloor;
        dropped_ = at;
        // the nearest one goes for it
        std::optional<size_t> goes;
        for (size_t k = 0; k < seats_.size(); k++)
            if (int(k) != who && crowd_->alive(k) && crowd_->member(k).team == attackers() && (!goes || flatDistance(feetOf(k), at) < flatDistance(feetOf(*goes), at))) goes = k;
        if (goes) crowd_->scripted(*goes) ? crowd_->wake(*goes) : orders(*goes);
    }
    if (crowd_->member(size_t(who)).team == attackers()) choose();
    else if (!spike_) alarm(at);
}

// With teammates the round goes on without me.
void FullMatch::playerDied() {
    there_ = false;
    if (attacks_ && carrier_ == kMe) carrier_ = kFloor, dropped_ = me_.feet;
    if (ended() || !crowd_) return;
    diedAt_ = by_ = me_.feet;
    for (const Crowd::Shot& s : crowd_->hits)
        if (s.to == 0) by_ = crowd_->scene().actors[size_t(s.from)].feet;
    decide();
}

// Dead, and not waiting for the rest of it: as it would end with the ones who are left.
void FullMatch::skips() {
    if (there_ || ended() || !crowd_) return;
    const int mine = crowd_->living(0), theirs = crowd_->living(1);
    const bool ours = spike_ ? spike_->ours() : !attacks_;  // who wins when nothing happens
    skipped_ = between(0, float(mine * mine + theirs * theirs) + .01f) < float(mine * mine) + (ours ? .5f : 0.f);
    decide();
}

std::string FullMatch::step() const {
    if (buys()) return "Press the weapon menu key to buy. SPACE starts the round.";
    return {};
}

std::string FullMatch::summary() const {
    if (!ended() || story_.empty() || !real_) return {};
    const Told& t = story_.back();
    const auto& date = real_->match->date;
    std::string s = attacks_ ? "They defended as in a real round" : "They came as in a real round" + (t.site.empty() ? std::string() : ", to " + t.site);
    return s + (date.empty() ? "." : ", of " + date.substr(0, 10) + ".");
}

}
