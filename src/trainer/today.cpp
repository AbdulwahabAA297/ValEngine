#include "trainer/today.h"
#include "trainer/results.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>


namespace trainer {

const std::array<const char*, kDayCount> kDayTitles{"Stopping before I shoot", "Aim", "Holding an angle", "Preaiming", "Clearing angles", "Repeeking", "Dash and smoke", "Places to hold", "Attack routes", "Sound", "Retakes", "Operator", "Deathmatch", "My real fights"};
const std::array<const char*, kDayCount> kDayIds{"stopping", "aim", "holding", "preaim", "clearing", "repeek", "dash_smoke", "holds", "attack_routes", "sound", "retakes", "operator", "deathmatch", "fights"};

Order PlanItem::order() const {
    Order o{kind, {}};
    if (kind == "training") {
        // "Ascent#retake", or with more of it: "Ascent#preaim#c-main"
        std::string w;
        for (const char c : what + "#") {
            if (c != '#') w += c;
            else if (!w.empty()) o.words.push_back(std::exchange(w, {}));
        }
    } else if (kind == "deathmatch") o.words = {what, level == "team" ? "team" : "free"};
    else if (kind == "lesson") o.words = {what, level == "-" ? "practice" : level};
    else if (kind == "aim") {
        o.words = {what};
        if (level != "-" && level != "auto") o.words.insert(o.words.end(), {"level", level});
    } else if (what != "-" && !what.empty()) o.words = {what};
    return o;
}

int DayPlan::minutes() const {
    int n = 0;
    for (const PlanItem& i : items) n += i.minutes ? i.amount : i.amount / 2 + 1;
    return n;
}

bool readPlan(DayPlan& into, std::string_view text, std::string& error) {
    DayPlan p;
    p.source = "sightline";
    long long ended = -1;
    error.clear();
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "session");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        if (ended >= 0) return fail("there is something after the end");
        Words w(l);
        const std::string what = w.word();
        if (what == "title") p.title = w.rest().substr(0, 100);
        else if (what == "source") p.source = w.word();
        else if (what == "date") p.date = w.word();
        else if (what == "at") p.at = size_t(std::max(0, w.number<int>()));
        else if (what == "end") ended = w.number<long long>();
        else if (what == "item") {
            PlanItem i;
            i.kind = w.word();
            std::string amount = w.word();
            i.minutes = !amount.empty() && amount.back() == 'm';
            if (i.minutes) amount.pop_back();
            Words a(amount);
            i.amount = a.number<int>();
            i.level = w.word();
            i.what = w.rest();
            if (!w.good() || !a.good() || i.amount < 1 || i.amount > 600) return fail("an item needs a kind, how many, a level and what");
            if (i.kind == "deathmatch" || i.kind == "break") i.minutes = true;
            i.title = i.kind == "break" ? "Break" : i.what;
            if (p.items.size() >= 60) return fail("a session has at most 60 things");
            p.items.push_back(std::move(i));
        } else if (what == "because") {
            if (p.items.empty()) return fail("a reason before the first thing");
            p.items.back().because = w.rest().substr(0, 200);
        } else if (what == "name" && !p.items.empty()) p.items.back().title = w.rest().substr(0, 100);
        else if (what == "part" && !p.items.empty()) {
            const std::string id = w.word();
            for (size_t k = 0; k < kDayCount; k++)
                if (id == kDayIds[k]) p.items.back().part = DayPart(k);
        } else p.advice.read(what, w);
        return w.good() || fail("a value is missing or is not a number");
    });
    if (!error.empty()) return false;
    if (ended < 0) return error = "the file is not whole: its last line is missing", false;
    if (ended != (long long)(p.items.size())) return error = "it says " + std::to_string(ended) + " things and has " + std::to_string(p.items.size()), false;
    if (p.items.empty()) return error = "there is nothing in it", false;
    into = std::move(p);
    return true;
}

std::string planText(const DayPlan& p) {
    std::ostringstream t;
    t << "session 1\ntitle " << p.title << "\nsource " << p.source << '\n' << p.advice.lines();
    if (!p.date.empty()) t << "date " << p.date << '\n';
    if (p.at) t << "at " << p.at << '\n';
    for (const PlanItem& i : p.items) {
        t << "item " << i.kind << ' ' << i.amount << (i.minutes ? "m " : " ") << i.level << ' ' << (i.what.empty() ? "-" : i.what) << '\n';
        if (!i.because.empty()) t << "because " << i.because << '\n';
        if (!i.title.empty()) t << "name " << i.title << '\n';
        t << "part " << kDayIds[size_t(i.part)] << '\n';
    }
    t << "end " << p.items.size() << '\n';
    return t.str();
}

std::optional<DayPart> partOfHabit(std::string_view h) {
    static const std::map<std::string_view, DayPart> all{{"shot_moving", DayPart::Stopping}, {"clicked_early", DayPart::Stopping}, {"too_low", DayPart::Preaim}, {"too_high", DayPart::Preaim}, {"wide_of_it", DayPart::Preaim}, {"slow_first_bullet", DayPart::Aim},
        {"open_to_two", DayPart::Clearing}, {"did_not_clear", DayPart::Clearing}, {"same_peek_twice", DayPart::Repeek}, {"skipped_angle", DayPart::Clearing}, {"dash_unused", DayPart::DashSmoke}, {"reloading", DayPart::Fights}, {"crouching", DayPart::Stopping},
        {"long_spray", DayPart::Stopping}, {"stood_too_long", DayPart::Holds}};
    const auto i = all.find(h);
    return i == all.end() ? std::nullopt : std::optional(i->second);
}

DayPlan planDay(std::vector<Choice> choices, const DayWish& wish, std::mt19937& rng) {
    DayPlan p;
    p.title = "Today, " + std::to_string(wish.minutes) + " minutes";
    std::erase_if(choices, [&](const Choice& c) { return !wish.parts[size_t(c.item.part)]; });
    const int each = std::clamp(wish.each, 3, 60), many = std::max(1, wish.minutes / each), rest = wish.minutes - many * each;
    if (choices.empty()) return p;
    // what is due and what goes worst first, and a little luck so that two days are not the same
    std::uniform_real_distribution<float> luck(0, .15f);
    std::vector<std::pair<float, size_t>> order;
    for (size_t k = 0; k < choices.size(); k++) order.push_back({choices[k].need + (choices[k].due ? 1.f : 0.f) + luck(rng), k});
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<int> used(choices.size());
    std::array<int, kDayCount> of{};
    const bool warm = wish.ranked && many > 1;
    const int habits = wish.habit && wish.parts[size_t(*wish.habit)] ? std::max(1, int(std::lround(float(many) / 3))) : 0;
    std::optional<DayPart> last;
    int aims = 0, given = 0;
    for (int n = 0; n < many - (warm ? 1 : 0); n++) {
        const bool late = n * each >= 120;
        // the main habit: a third of them, spread, and never twice in a row
        const bool habit = habits && given < habits && last != wish.habit && n * habits >= given * many;
        const size_t* best = nullptr;
        float most = -1e9f;
        for (const auto& [need, k] : order) {
            const Choice& c = choices[k];
            if (habit && c.item.part != *wish.habit) continue;
            if (!habit && habits && c.item.part == *wish.habit && of[size_t(*wish.habit)] >= habits && choices.size() > 3) continue;
            if (c.item.part == last && std::any_of(choices.begin(), choices.end(), [&](const Choice& o) { return o.item.part != last; })) continue;
            if (c.item.kind == "aim" && aims >= 3 && choices.size() > 5) continue;
            // first every kind once, and nothing new after two hours
            float worth = need - 1.3f * float(of[size_t(c.item.part)]) * (habit ? 0.f : 1.f) - 2.2f * float(used[k]);
            if (late && c.fresh && !used[k]) worth -= 6;
            if (worth > most) most = worth, best = &k;
        }
        if (!best) {
            if (habit) {
                given++;
                n--;
                continue;
            }
            break;
        }
        const Choice& c = choices[*best];
        PlanItem i = c.item;
        i.amount = each + (n == 0 ? rest : 0);
        i.minutes = true;
        if (habit && !wish.habitWhy.empty()) i.because = wish.habitWhy + (i.because.empty() ? "" : " " + i.because);
        used[*best]++;
        of[size_t(i.part)]++;
        aims += i.kind == "aim";
        given += habit;
        last = i.part;
        p.items.push_back(std::move(i));
    }
    if (warm) {
        PlanItem i;
        i.kind = "aim", i.what = "set", i.title = "Warm-up";
        i.amount = each;
        i.because = "You play ranked after this. Easy and slow: the score does not matter.";
        p.items.push_back(i);
    }
    // five minutes away from it after every hour
    int since = 0;
    for (size_t k = 0; k + 1 < p.items.size(); k++) {
        since += p.items[k].amount;
        if (since < 60) continue;
        since = 0;
        PlanItem b;
        b.kind = "break", b.what = "-", b.title = "Break";
        b.amount = 5;
        b.because = "Stand up, look far away, drink something.";
        p.items.insert(p.items.begin() + std::ptrdiff_t(k) + 1, b);
        k++;
    }
    return p;
}

bool DayRun::enough() const { return !over() && (now().minutes ? seconds_ >= float(now().amount) * 60 : rounds_ >= now().amount); }
float DayRun::left() const { return over() ? 0 : now().minutes ? std::max(0.f, float(now().amount) * 60 - seconds_) : float(std::max(0, now().amount - rounds_)); }
void DayRun::next() {
    if (over()) return;
    plan_.items[at_].done = true;
    at_++;
    seconds_ = 0;
    rounds_ = 0;
    opened = -1;
}

// ---- ready for ranked?

namespace {
    float middleOf(std::vector<float> v) {
        if (v.empty()) return 0;
        std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
        return v[v.size() / 2];
    }
}

Ready readyOf(const History& all, const ReadyNow& now, int day) {
    constexpr int kFirst = 5;
    Ready r;
    std::vector<float> bullet, height, side, moving;
    bool badToday = false;
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", "ready")) continue;
        r.before++;
        bullet.push_back(all.number(l, "first_bullet_ms", 0));
        height.push_back(std::fabs(all.number(l, "height_deg", 0)));
        side.push_back(all.number(l, "side_deg", 0));
        moving.push_back(all.number(l, "first_bullets", 0) > 0 ? all.number(l, "first_bullets_moving", 0) / all.number(l, "first_bullets") : 0);
        if (l.day() == day) badToday |= all.is(l, "verdict", "warm_up") || all.is(l, "verdict", "later");
    }
    r.goodMinutes = goodMinutes(all);
    if (r.before < kFirst) return r;
    // only the newest ones are my normal
    for (auto* v : {&bullet, &height, &side, &moving})
        if (v->size() > 20) v->erase(v->begin(), v->end() - 20);
    const float mine = now.firsts ? float(now.moving) / float(now.firsts) : 0;
    const auto percent = [](float x) { return std::to_string(int(std::lround(x * 100))) + "%"; };
    const float b = middleOf(bullet), h = middleOf(height), s = middleOf(side), m = middleOf(moving);
    if (now.firstBullet > b * 1.12f + 8) r.why.push_back("Your first bullet comes " + std::to_string(int(std::lround(now.firstBullet - b))) + " ms later than usual");
    if (mine > m + .12f) r.why.push_back("You shoot while moving more than usual: " + percent(mine) + ", and usually " + percent(m));
    if (now.side > s * 1.25f + .2f || std::fabs(now.height) > h * 1.4f + .3f) r.why.push_back("Your crosshair is farther from the head than usual");
    r.verdict = r.why.empty() ? Ready::Play : r.why.size() == 1 ? Ready::WarmUp : badToday ? Ready::Later : Ready::WarmUp;
    if (r.why.size() == 3) r.verdict = Ready::Later;
    return r;
}

std::string readyLine(const std::string& time, const Context& c, const ReadyNow& n, const Ready& r) {
    JsonLine l = lineFor("ready", time, c);
    l.text("verdict", kVerdictNames[r.verdict]).number("checks_before", r.before).number("first_bullet_ms", double(std::lround(n.firstBullet))).number("height_deg", double(n.height), 1).number("side_deg", double(n.side), 1);
    l.number("first_bullets", n.firsts).number("first_bullets_moving", n.moving).number("good_minutes", r.goodMinutes);
    return l.done();
}

std::optional<int> goodMinutes(const History& all) {
    constexpr int kEach = 15, kDays = 4;  // minutes of each piece of a day, and days that have to have one
    struct Piece { float sum = 0; int fights = 0; };
    std::map<int, std::vector<Piece>> days;  // the pieces of each day
    std::map<int, std::pair<double, double>> last;  // of each day: the last fight, and the seconds trained until it
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", "fight") || !all.counts(l) || all.is(l, "result", "broke_off")) continue;
        const int day = l.day();
        auto [i, fresh] = last.try_emplace(day, l.at, 0.);
        if (!fresh) i->second.second += std::clamp(l.at - i->second.first, 0., 300.), i->second.first = l.at;
        const size_t k = size_t(i->second.second / 60 / kEach);
        auto& p = days[day];
        if (p.size() <= k) p.resize(k + 1);
        p[k].sum += (all.is(l, "result", "won") ? 1.f : 0.f) - .5f * all.number(l, "moving", 0);
        p[k].fights++;
    }
    // each piece next to the first half hour of its own day
    std::vector<std::pair<float, int>> change(24);
    for (const auto& [day, p] : days) {
        Piece first;
        for (size_t k = 0; k < p.size() && k < 2; k++) first.sum += p[k].sum, first.fights += p[k].fights;
        if (first.fights < 8) continue;
        for (size_t k = 2; k < p.size() && k < change.size(); k++)
            if (p[k].fights >= 4) change[k].first += p[k].sum / float(p[k].fights) - first.sum / float(first.fights), change[k].second++;
    }
    for (size_t k = 2; k < change.size(); k++)
        if (change[k].second >= kDays && change[k].first / float(change[k].second) < -.1f) return int(k) * kEach;
    return {};
}

// ---- progress

bool readProgress(RealProgress& into, std::string_view text, std::string& error) {
    RealProgress p;
    RealProgress::Block* b = nullptr;
    long long blocks = 0, ended = -1;
    error.clear();
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "progress");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        Words w(l);
        const std::string what = w.word();
        if (what == "date") p.date = w.word();
        else if (what == "habit") p.habit = w.word(), p.habitText = w.rest();
        else if (what == "me" || what == "players") {
            auto& all = what == "me" ? p.me : p.players;
            all.emplace_back();
            b = &all.back();
            if (what == "me") b->week = w.word(), b->mode = w.word();
            else b->rank = w.word(), b->agent = w.word();
            b->matches = w.number<int>(), b->fights = w.number<int>();
            blocks++;
        } else if (what == "share" || what == "middle") {
            if (!b) return fail("a number before the first block");
            const std::string name = w.word();
            RealProgress::Value v;
            v.value = w.number<float>();
            v.of = w.number<int>();
            if (what == "share") {
                if (v.of > 0) v.value /= float(v.of), b->shares[name] = v;
            } else b->middles[name] = v;
        } else if (what == "end") ended = w.number<long long>();
        else return true;
        return w.good() || fail("a value is missing or is not a number");
    });
    if (!error.empty()) return false;
    if (ended != blocks) return error = ended < 0 ? "the file is not whole: its last line is missing" : "it says another number of blocks than it has", false;
    if (p.habit == "-") p.habit.clear();
    into = std::move(p);
    return true;
}

std::map<std::string, RealProgress::Block> weeksHere(const History& all) {
    std::map<std::string, RealProgress::Block> r;
    std::map<std::string, std::map<std::string, std::vector<float>>> middles;
    for (const History::Line& l : all.lines()) {
        if (!all.counts(l)) continue;
        const std::string week = weekOf(l.day());
        RealProgress::Block& b = r[week];
        b.week = week;
        const auto share = [&](const char* name, float times, float of) {
            auto& v = b.shares[name];
            v.value += times;
            v.of += int(of);
        };
        if (all.is(l, "kind", "fight") && all.has(l, "first_bullet_ms")) {
            b.fights++;
            for (const char* s : {"moving", "crouched", "same_peek_twice"})
                if (all.has(l, s)) share(s, all.number(l, s), 1);
            if (all.has(l, "click")) share("clicked_early", all.is(l, "click", "early") ? 1.f : 0.f, 1);
            if (all.has(l, "open_to")) share("open_to_two", all.number(l, "open_to") > 1 ? 1.f : 0.f, 1);
            for (const char* m : {"height_deg", "side_deg", "first_bullet_ms", "distance_m"})
                if (all.has(l, m)) middles[week][m].push_back(std::string_view(m) == "side_deg" ? std::fabs(all.number(l, m)) : all.number(l, m));
        } else if (all.is(l, "kind", "aim")) share("moving", all.number(l, "first_bullets_moving", 0), all.number(l, "first_bullets", 0));
    }
    for (auto& [week, b] : r) {
        for (auto& [name, v] : b.shares)
            if (v.of) v.value /= float(v.of);
        std::erase_if(b.shares, [](const auto& x) { return x.second.of == 0; });
        for (auto& [name, v] : middles[week]) {
            std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            b.middles[name] = {v[v.size() / 2], int(v.size())};
        }
    }
    return r;
}

}
