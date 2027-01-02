#include "trainer/lesson.h"
#include "trainer/room.h"
#include <algorithm>

namespace trainer {

namespace {
    constexpr float kHead = 155, kEye = 175;
    Vec3 headOf(const Vec3& feet) { return feet + Vec3{0, 0, kHead}; }
    // from the corner: how far away, and how far to the side
    Vec3 past(float x, float y) { return {kCorner.x + x, kCorner.y + y, 0}; }
    std::string ms(float seconds) { return std::to_string(int(std::lround(seconds * 1000))) + " ms"; }
}

const std::vector<LessonInfo>& lessons() {
    static const std::vector<LessonInfo> all{
        {"slice", "Slicing a corner", "Step out a little at a time, so that only one place opens with each step."},
        {"jiggle", "Jiggle peek", "Out and back in less than half a second, only to see where he is."},
        {"shoulder", "Shoulder peek", "Show a shoulder, without your eyes coming out, so that he wastes his shot."},
        {"wide", "Wide swing", "Come out fast and far, stop, and shoot before he finds you."},
        {"repeek", "Peeking again", "See him, go back, and come out again with the crosshair already on him."},
        {"stop", "Stop, then shoot", "Let go of the key, wait one beat, and the first bullet goes where you aim."},
        {"isolate", "One at a time", "Two enemies. Stand where only one of them can see you."}};
    return all;
}

namespace {
    Card cardOf(const std::string& id) {
        Card c;
        c.id = id;
        for (const LessonInfo& l : lessons())
            if (id == l.id) c.title = l.title, c.advice.goal = l.what;
        if (id == "slice") c.advice.todo = {"Stand away from the corner, not against it", "Crosshair at head height, where the next place opens", "One small step, look, then the next one"}, c.advice.avoid = "Opening two places with one step";
        if (id == "jiggle") c.advice.todo = {"Strafe out until you see him", "Strafe back at once, without shooting"}, c.advice.avoid = "Staying out to look for him";
        if (id == "shoulder") c.advice.todo = {"Go to the edge until he could see your shoulder", "Go back before you see him"}, c.advice.avoid = "Coming out so far that your head shows";
        if (id == "wide") c.advice.todo = {"Crosshair at head height, where he stands", "Run out more than a metre and a half", "Let go of the key, wait one beat, shoot"}, c.advice.avoid = "Shooting while you still run";
        if (id == "repeek") c.advice.todo = {"Peek for a moment and remember where he is", "Go back, and put the crosshair there", "Swing again from another distance"}, c.advice.avoid = "Peeking twice in the same way";
        if (id == "stop") c.advice.todo = {"Strafe until he shows", "Let go of the key and wait one beat", "One short burst"}, c.advice.avoid = "Clicking the moment you let go. You need another 0.13 seconds";
        if (id == "isolate") c.advice.todo = {"Open only the first one, and kill him", "Then step out for the second one"}, c.advice.avoid = "Fighting both of them at the same time";
        return c;
    }
}

LessonDrill::LessonDrill(std::string id, Part stage, const World& world) : Exercise("lesson", id, cardOf(id), world, nullptr), stage(stage), room_(&world) {
    const auto& all = lessons();
    const auto at = std::find_if(all.begin(), all.end(), [&](const LessonInfo& l) { return id == l.id; });
    kind_ = Kind(at == all.end() ? 0 : at - all.begin());
    level = stage == Part::Test ? Grade::Test : Grade::Learn;
    counts = stage == Part::Test;
    // the way around the corner, for those who walk in the drills behind this one
    auto ways = std::make_shared<Ways>();
    ways->find(world, {kBehind + Vec3{0, 0, 1}});
    ways_ = std::move(ways);
    plan_ = draw(rng_);
}

DrillPlan LessonDrill::draw(std::mt19937& rng) {
    DrillPlan p;
    p.title = card.title;
    p.map = "Room";
    p.start = kBehind;
    p.yaw = yawTo(kBehind, past(0, 0));
    p.seconds = 0;
    p.still = true;
    p.few = p.many = 100;
    const auto roll = [&](float a, float b) { return shows() ? (a + b) / 2 : std::uniform_real_distribution<float>(a, b)(rng); };
    them_.clear();
    int gun = 13;
    switch (kind_) {
    case Slice: {
        const int n = shows() ? 2 : int(rng() % 4);
        const float sides[]{650, 220, -240, -700};
        them_ = {past(2000, sides[n])};
        break;
    }
    case Jiggle: them_ = {past(roll(1900, 2900), roll(-250, 250))}, gun = 17; break;
    case Shoulder: them_ = {past(roll(1900, 2900), roll(-150, 150))}, gun = 17; break;
    case Wide: them_ = {past(roll(1000, 1700), roll(-350, -50))}; break;
    case Repeek: them_ = {past(roll(1500, 2300), roll(-350, 150))}; break;
    case Stop: them_ = {past(roll(1200, 2300), roll(-500, 100))}; break;
    case Isolate: them_ = {past(roll(1700, 2100), roll(450, 700)), past(roll(1700, 2100), roll(-800, -600))}; break;
    }
    for (const Vec3& v : them_) {
        DrillSpot s;
        s.pos = v;
        s.yaw = yawTo(v, past(-100, 0));
        s.gun = gun;
        p.spots.push_back(s);
    }
    return p;
}

std::vector<Vec3> LessonDrill::places() const {
    if (kind_ == Slice) return {past(2000, 650), past(2000, 220), past(2000, -240), past(2000, -700)};
    return them_;
}

// The lesson itself, move by move.
std::vector<Move> LessonDrill::show() const {
    const auto go = [](const Vec3& to, const Vec3& look, bool walk, std::string says, float most = 4) {
        Move m;
        m.until = Move::There;
        m.to = to;
        m.look = look;
        m.walk = walk;
        m.seconds = most;
        m.says = std::move(says);
        return m;
    };
    const auto wait = [](float seconds, std::optional<Vec3> look = {}, std::string says = {}) {
        Move m;
        m.seconds = seconds;
        m.look = look;
        m.says = std::move(says);
        return m;
    };
    const auto shoot = [](const Vec3& look, std::string says) {
        std::vector<Move> r;
        for (int k = 0; k < 4; k++) {
            Move m;
            m.until = Move::Dead;
            m.look = look;
            m.fire = true;
            m.seconds = .16f;
            if (!k) m.says = says;
            r.push_back(m);
            m.fire = false;
            m.says.clear();
            m.seconds = .28f;
            r.push_back(m);
        }
        return r;
    };
    const auto add = [](std::vector<Move>& a, std::vector<Move> b) { a.insert(a.end(), b.begin(), b.end()); };
    const Vec3 him = headOf(them_.front());
    // the edge, at the height of the eyes and far behind it: where the next one shows up
    std::vector<Move> r;
    switch (kind_) {
    case Slice: {
        const auto all = places();
        r.push_back(go({kCorner.x - 370, kCorner.y - 260, 0}, headOf(all[0]), true, "Stay away from the corner: farther back, each step opens less."));
        const float steps[]{-95, -20, 65, 150};
        for (size_t k = 0; k < all.size(); k++) {
            r.push_back(go({kCorner.x - 370 + float(k) * 12, kCorner.y + steps[k], 0}, headOf(all[k]), true,
                k == 0 ? "Crosshair where the first place opens, at head height. Then one step." : k == 1 ? "Nobody. Now the next place, and one step more." : "Again. Only one place at a time."));
            r.push_back(wait(.35f));
            if (flatDistance(all[k], them_.front()) < 60) add(r, shoot(him, "There he is, and the crosshair was already on him."));
        }
        break;
    }
    case Jiggle:
        r.push_back(go({kCorner.x - 130, kCorner.y - 95, 0}, him, true, "Close to the edge, with the crosshair where he may be."));
        r.push_back(wait(.4f, him));
        r.push_back(go({kCorner.x - 130, kCorner.y + 120, 0}, him, false, "Out...", .6f));
        r.back().until = Move::Seen;
        r.back().place = him;
        r.push_back(go({kCorner.x - 130, kCorner.y - 190, 0}, him, false, "...and back. You saw him, and he could not hit you."));
        r.push_back(wait(1.5f, him));
        break;
    case Shoulder: {
        // where the eyes would come out, and a little less than that
        float edge = 1e9f;
        for (const float side : {-20.f, 20.f}) edge = std::min(edge, (him.y - kCorner.y) * (-110 - side) / (him.x - kCorner.x - side));
        r.push_back(go({kCorner.x - 110, kCorner.y - 120, 0}, him, true, "He holds the corner with an Operator."));
        r.push_back(wait(.5f, him));
        r.push_back(go({kCorner.x - 110, kCorner.y + edge - 4, 0}, him, false, "Only the shoulder: he sees it, and you do not see him.", .5f));
        r.push_back(go({kCorner.x - 110, kCorner.y - 190, 0}, him, false, "Back. If he shot, he needs 1.7 seconds for the next one."));
        r.push_back(wait(1.5f, him));
        break;
    }
    case Wide:
        r.push_back(go({kCorner.x - 120, kCorner.y - 200, 0}, him, true, "Crosshair where he stands, before you go."));
        r.push_back(wait(.4f, him));
        r.push_back(go({kCorner.x - 60, kCorner.y + 260, 0}, him, false, "Fast and far: he has to look for you."));
        r.push_back(wait(.16f, him, "Stop, one beat."));
        add(r, shoot(him, "And shoot."));
        break;
    case Repeek:
        r.push_back(go({kCorner.x - 130, kCorner.y - 110, 0}, him + Vec3{0, 400, 0}, true, "First only to see where he is."));
        r.push_back(go({kCorner.x - 130, kCorner.y + 130, 0}, him + Vec3{0, 200, 0}, false, "Out...", .34f));
        r.push_back(go({kCorner.x - 300, kCorner.y - 180, 0}, him, false, "...and back. Now you know. Move a step, and put the crosshair on him behind the wall."));
        r.push_back(wait(.7f, him));
        r.push_back(go({kCorner.x - 300, kCorner.y + 200, 0}, him, false, "Swing again, from farther back."));
        r.push_back(wait(.16f, him));
        add(r, shoot(him, "The crosshair was there before he was."));
        break;
    case Stop: {
        Move m = go({kCorner.x - 120, kCorner.y + 300, 0}, him, false, "Strafe until he shows.");
        r.push_back(m);
        r.push_back(wait(.16f, him, "Let go of the key. One beat."));
        add(r, shoot(him, "Now every bullet goes where you aim."));
        break;
    }
    case Isolate: {
        const Vec3 second = headOf(them_.back());
        r.push_back(go({kCorner.x - 370, kCorner.y - 250, 0}, him, true, "Two of them. From here none of them sees you."));
        r.push_back(go({kCorner.x - 370, kCorner.y - 55, 0}, him, true, "A little step: only the first one opens."));
        r.push_back(wait(.2f, him));
        add(r, shoot(him, "He is alone in this fight."));
        r.push_back(go({kCorner.x - 340, kCorner.y + 190, 0}, second, true, "Now the second one, in the same way."));
        r.push_back(wait(.2f, second));
        add(r, shoot(second, "One fight after the other."));
        break;
    }
    }
    r.push_back(wait(.8f));
    return r;
}

void LessonDrill::began() {
    shots_ = movingFirst_ = firsts_ = most_ = peeks_ = 0;
    openFor_ = hiddenFor_ = longest_ = top_ = out_ = 0;
    open_ = aimedAgain_ = sawHim_ = false;
    std::vector<AnglePlace> places;
    for (const Vec3& v : this->places()) {
        const bool bot = std::any_of(them_.begin(), them_.end(), [&](const Vec3& t) { return flatDistance(t, v) < 50; });
        places.push_back({"p" + std::to_string(places.size() + 1), "", v, false, bot});
    }
    watch_.start(std::move(places));
    if (shows()) puppet.play(show());
}

void LessonDrill::adjust(BotRules& r) const {
    if (shows()) r.shootBack = false;
}

bool LessonDrill::sees(size_t i) const { return room_->sees(me_.feet + Vec3{0, 0, me_.eye}, headOf(them_[i])); }

bool LessonDrill::seen(size_t i) const {
    const Vec3 eye = them_[i] + Vec3{0, 0, kEye}, side = heading(yawTo(eye, me_.feet) + 90 * kDegree) * 24;
    for (const Vec3& off : {Vec3{}, side, side * -1})
        if (room_->sees(eye, me_.feet + off + Vec3{0, 0, 130})) return true;
    return false;
}

void LessonDrill::fired(bool first, bool moving) {
    shots_++;
    if (!first) return;
    firsts_++;
    movingFirst_ += moving;
}

void LessonDrill::playerDied() {
    if (!ended()) done_ += stage == Part::Test, said_ = "He got you. " + card.advice.avoid + " is how it happens.";
    Exercise::playerDied();
}

void LessonDrill::tell(bool good, std::string why) {
    if (ended()) return;
    said_ = std::move(why);
    if (stage == Part::Test) done_++, right_ += good;
    std::string with = stage == Part::Test ? std::to_string(right_) + " RIGHT OF " + std::to_string(done_) : std::string();
    if (finished()) with = passed() ? "TEST PASSED: " + std::to_string(right_) + " OF 5" : "NOT YET: " + std::to_string(right_) + " OF 5, AND IT TAKES 4";
    finish(Ended{good, good ? "RIGHT" : "NOT YET", with, good ? "cleared" : "time"});
}

void LessonDrill::watch(float dt) {
    if (!sees_) return;
    constexpr float kMost = 16;  // seconds for a try
    watch_.step(*room_, me_, dt);
    int open = 0;
    bool seen = false;
    for (size_t i = 0; i < them_.size(); i++) {
        const bool s = this->seen(i);
        seen |= s;
        // the dead do not count; who is dead is known by how many are left
        open += s;
    }
    const int left = remaining(), dead = int(them_.size()) - left;
    if (dead == 0) most_ = std::max(most_, open);
    const bool sees = !them_.empty() && this->sees(0);
    const float speed = std::hypot(me_.vel.x, me_.vel.y);
    sawHim_ |= sees;
    if (seen && !open_) {
        open_ = true;
        opened_ = me_.feet;
        openFor_ = 0;
        top_ = 0;
        out_ = 0;
        if (++peeks_ == 1) firstOpened_ = me_.feet;
        else aimedAgain_ = offFrom(me_.feet + Vec3{0, 0, me_.eye}, me_.yaw, me_.pitch, headOf(them_[0])).whole() <= 6;
    }
    if (open_) {
        openFor_ += dt;
        longest_ = std::max(longest_, openFor_);
        top_ = std::max(top_, speed);
        out_ = std::max(out_, flatDistance(me_.feet, opened_));
    }
    if (!seen && open_) {
        open_ = false;
        hiddenFor_ = 0;
    }
    if (!seen) hiddenFor_ += dt;

    if (shows()) {
        if (!puppet.isPlaying()) finish(Ended{true, "THAT IS HOW", "", "walked"});
        return;
    }
    const std::string early = movingFirst_ ? "You were still moving at the first bullet. Let go of the key and wait one beat." : "";
    switch (kind_) {
    case Slice: {
        const auto& t = watch_.tries();
        int together = 0, before = 0, opened = 0;
        for (const AngleTry& q : t) together += q.opened && q.together > 1, before += q.aimed == Aimed::Before, opened += q.opened;
        if (together) tell(false, "Two places opened at the same moment. Stand farther back, and take smaller steps.");
        else if (left == 0) tell(opened == before, opened == before ? "One place at a time, and the crosshair was always there before." : std::to_string(opened - before) + " of the places opened before your crosshair was there.");
        break;
    }
    case Jiggle:
        if (shots_) tell(false, "This peek is only to see him. Keep the bullet for the next one.");
        else if (peeks_ && !open_ && hiddenFor_ > .5f)
            tell(longest_ <= .5f && sawHim_, longest_ > .5f ? "You were out for " + ms(longest_) + ". Under half a second he cannot answer." : sawHim_ ? "Out for " + ms(longest_) + ", and now you know where he is." : "He could see you, and you did not see him. Come out a little more.");
        else if (open_ && openFor_ > 1.5f) tell(false, "You stayed out. Go back as soon as you see him.");
        break;
    case Shoulder:
        if (sees) tell(false, "Your head came out: you could see him, so he could see it. Stop a little before.");
        else if (peeks_ && !open_ && hiddenFor_ > .4f) tell(longest_ <= .7f, longest_ <= .7f ? "He saw a shoulder for " + ms(longest_) + ", and nothing to hit." : "The shoulder was out for " + ms(longest_) + ". Show it and take it back.");
        break;
    case Wide:
        if (left == 0) tell(!movingFirst_ && out_ >= 150 && top_ >= 300, movingFirst_ ? early : out_ < 150 ? "You came out " + std::to_string(int(out_)) + " cm. Go farther, so that he has to look for you." : top_ < 300 ? "Too slow: run out, and stop only there." : "Far, fast, and standing for the bullet.");
        break;
    case Repeek:
        if (left == 0) {
            if (peeks_ < 2) tell(false, "You got him on the first peek. Here you practise the second: see him, go back, come again.");
            else {
                const bool other = std::fabs(opened_.x - firstOpened_.x) > 40 || flatDistance(opened_, firstOpened_) > 60;
                tell(aimedAgain_ && other, !aimedAgain_ ? "On the second peek the crosshair was not on him yet. Put it there behind the wall." : other ? "The second time the crosshair was already on him." : "Twice from the same spot: he waits for you there. Move a step before you swing again.");
            }
        }
        break;
    case Stop:
        if (left == 0) tell(!movingFirst_, movingFirst_ ? early : "You stood still for the first bullet.");
        break;
    case Isolate:
        if (dead == 0 && most_ > 1 && open_ && openFor_ > .15f) tell(false, "Both of them could see you. Go back, and open only the first one.");
        else if (left == 0) tell(true, "Two fights, one after the other.");
        break;
    }
    if (!ended() && played_ > kMost) tell(false, "Too long. Every try is a few seconds: peek, and go on.");
}

std::string LessonDrill::step() const {
    if (shows()) return puppet.says();
    if (stage == Part::Test || card.advice.todo.empty()) return {};
    const auto& t = card.advice.todo;
    const bool on = t.size() > 1 && (open_ || peeks_ > 0);
    return t[t.size() > 2 && peeks_ > 1 ? 2 : on ? 1 : 0] + ".";
}

std::optional<Vec3> LessonDrill::target() const {
    if (stage == Part::Test || shows()) return {};
    if (const auto n = watch_.next()) return watch_.head(*n);
    return {};
}

std::vector<Hint> LessonDrill::marks() const {
    std::vector<Hint> r;
    if (const auto t = target()) r.push_back({Hint::Head, *t, {}, {}, 12});
    return r;
}

std::vector<std::pair<const char*, std::string>> LessonDrill::columns() const {
    auto r = Exercise::columns();
    if (stage == Part::Test) r.push_back({"TEST", std::to_string(right_) + "/" + std::to_string(kTries)});
    return r;
}

}
