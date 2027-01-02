#include "trainer/habits.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    int rankOf(std::string_view name) {
        for (size_t k = 0; k < kRanks.size(); k++)
            if (name == kRanks[k].name) return int(k);
        return -1;
    }

    std::optional<Person::After> afterOf(std::string_view w) {
        static constexpr std::string_view kNames[]{"hold", "repeek", "elsewhere", "leave", "push"};
        const auto i = std::find(std::begin(kNames), std::end(kNames), w);
        if (i == std::end(kNames)) return {};
        return Person::After(i - std::begin(kNames));
    }

    // One of the third of them that is closest.
    template <class T, class Off> const T& closest(const std::vector<T>& all, Off off, std::mt19937& rng) {
        std::vector<size_t> order(all.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = i;
        const size_t some = std::max<size_t>(1, std::min<size_t>(all.size(), std::max<size_t>(2, all.size() / 3)));
        std::partial_sort(order.begin(), order.begin() + std::ptrdiff_t(some), order.end(), [&](size_t a, size_t b) { return off(all[a]) < off(all[b]); });
        return all[order[rng() % some]];
    }
}

const Person::Fight& Person::fightAt(float metres, bool aimedThere, std::mt19937& rng) const {
    static const Fight none;
    if (shots.empty()) return none;
    // what the aim had to do counts more than the distance
    return closest(shots, [&](const Fight& f) { return std::fabs(f.away - metres) + (f.aimedThere != aimedThere ? 25.f : 0.f); }, rng);
}

const Person::Burst& Person::burstAt(int thing, float metres, std::mt19937& rng) const {
    static const Burst none;
    if (bursts.empty()) return none;
    return closest(bursts, [&](const Burst& b) { return std::fabs(b.away - metres) + (b.thing != thing ? 20.f : 0.f); }, rng);
}

bool Habits::enough(int rank) const {
    if (rank < 0 || size_t(rank) >= ranks.size()) return false;
    const Rank& r = ranks[size_t(rank)];
    const auto good = std::count_if(r.persons.begin(), r.persons.end(), [](const Person& p) { return p.fights >= kOwnFights && !p.shots.empty(); });
    return r.fights >= kFights && good >= kPersons;
}

bool readHabits(Habits& habits, std::string_view text, std::string& error) {
    Habits h;
    Habits::Rank* rank = nullptr;
    Person* p = nullptr;
    int rankNow = -1;
    long long persons = 0, ended = -1;
    error.clear();
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "habits");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        if (ended >= 0) return fail("there is something after the end");
        Words w(l);
        const std::string what = w.word();
        if (what == "date") return h.date = w.word(), true;
        if (what == "end") return ended = w.number<long long>(), true;
        if (what == "rank") {
            rankNow = rankOf(w.next());
            if (rankNow < 0) return fail("a rank nobody knows");
            rank = &h.ranks[size_t(rankNow)];
            rank->fights += w.number<int>();
            p = nullptr;
        } else if (what == "person") {
            if (!rank) return fail("a person before the first rank");
            rank->persons.emplace_back();
            p = &rank->persons.back();
            p->fights = w.number<int>();
            const RankSkill& k = kRanks[size_t(rankNow)];
            p->control = k.control, p->settle = k.settle, p->rest = k.final;
            persons++;
        } else if (!p) {
            static constexpr std::string_view kTheirs[]{"fight", "burst", "strafe", "hold", "next", "swing", "trade", "utility", "op"};
            return std::find(std::begin(kTheirs), std::end(kTheirs), what) == std::end(kTheirs) || fail("something of a person before the first one");
        } else if (what == "fight") {
            Person::Fight f;
            f.away = w.number<float>(), f.reaction = w.number<float>() / 1000, f.side = w.number<float>(), f.height = w.number<float>();
            f.hits = w.flag(), f.moving = w.flag(), f.crouched = w.flag(), f.aimedThere = w.flag();
            p->shots.push_back(f);
        } else if (what == "burst") {
            Person::Burst b;
            b.thing = thingOf(w.next());
            b.away = w.number<float>(), b.bullets = std::clamp(w.number<int>(), 1, 100);
            const std::string_view pause = w.next();
            b.pause = pause == "-" ? -1 : float(std::atof(std::string(pause).c_str())) / 1000;
            if (isGun(b.thing)) p->bursts.push_back(b);
        } else if (what == "strafe") {
            const float cm = w.number<float>(), ms = w.number<float>();
            p->strafes.push_back({std::fabs(cm), std::max(0.f, ms / 1000)});
        } else if (what == "hold") p->holds.push_back(std::max(0.f, w.number<float>() / 1000));
        else if (what == "next") {
            const auto a = afterOf(w.next());
            if (!a) return fail("something done after a fight that nobody knows");
            Person::Next q{*a, w.number<float>() / 1000};
            q.same = w.flag(), q.hurt = w.flag();
            p->nexts.push_back(q);
        } else if (what == "swing") {
            const int many = w.number<int>();
            p->swings.push_back({many, w.number<float>() / 1000});
        } else if (what == "trade") {
            Person::Trade t{w.number<float>() / 1000, w.number<float>()};
            t.done = w.flag();
            p->trades.push_back(t);
        } else if (what == "utility") {
            static constexpr std::pair<std::string_view, Object::Kind> kKinds[]{{"flash", Object::Flash}, {"smoke", Object::Smoke}, {"recon", Object::Recon}, {"molly", Object::Molly}, {"slow", Object::Slow}};
            const std::string_view k = w.next();
            const float wait = w.number<float>() / 1000;
            for (const auto& [name, kind] : kKinds)
                if (k == name) p->utility.push_back({kind, wait});
        } else if (what == "op") {
            Person::Long o;
            o.away = w.number<float>(), o.reaction = w.number<float>() / 1000, o.hits = w.flag();
            const auto a = afterOf(w.next());
            if (!a) return fail("something done after a shot that nobody knows");
            o.then = *a, o.wait = w.number<float>() / 1000;
            p->longs.push_back(o);
        }
        return w.good() || fail("\"" + what + "\" with something missing");
    });
    if (!error.empty()) return false;
    if (ended < 0) return error = "The file is not whole: its last line is missing.", false;
    if (ended != persons) return error = "The file is not whole: it has " + std::to_string(persons) + " persons and should have " + std::to_string(ended) + ".", false;
    habits = std::move(h);
    return true;
}

// Spread around the numbers of the rank, and not always the same ones: that is what makes two people of a rank different.
static Person madeUp(int rank, std::mt19937& rng) {
    const RankSkill& k = kRanks[size_t(std::clamp(rank, 0, int(kRanks.size()) - 1))];
    std::normal_distribution<float> g(0, 1);
    std::uniform_real_distribution<float> u(0, 1);
    const auto around = [&](float middle, float spread) { return middle * std::exp(spread * std::clamp(g(rng), -2.f, 2.f)); };
    Person p;
    const float hurry = around(1, .12f), skill = around(1, .15f);
    p.control = std::clamp(k.control * around(1, .06f), 0.f, .97f);
    p.settle = k.settle * skill;
    p.rest = k.final * skill;
    p.fights = 12;
    for (int i = 0; i < 12; i++) {
        Person::Fight f;
        f.away = 5 + 30 * u(rng);
        f.aimedThere = i % 3 != 0;
        f.reaction = std::clamp(around(k.reaction * hurry * (f.aimedThere ? .72f : 1.05f), .18f), .14f, 1.9f);
        // the first bullet of a better player lands closer, and closer still where the aim already waited
        const float off = k.error * skill * (f.aimedThere ? .16f : .30f), angle = 6.2831853f * u(rng), away = off * std::sqrt(u(rng)) * 1.3f;
        f.side = away * std::cos(angle);
        f.height = away * std::sin(angle) * .6f - (u(rng) < k.head + .25f ? 0.f : 500 / std::max(300.f, f.away * 100));  // many aim at the chest
        f.moving = u(rng) < .38f - .28f * k.head;
        f.crouched = u(rng) < .22f;
        p.shots.push_back(f);
        Person::Burst b;
        b.thing = 13;
        b.away = f.away;
        b.bullets = f.away > 20 ? 1 + int(rng() % 3) : f.away > 12 ? 2 + int(rng() % 4) : 4 + int(rng() % 8);
        b.pause = around(b.bullets <= 3 ? .32f : .55f, .3f);
        p.bursts.push_back(b);
        p.strafes.push_back({around(95, .45f), around(.19f, .3f)});
    }
    for (int i = 0; i < 6; i++) p.holds.push_back(around(2.6f, .5f));
    for (int i = 0; i < 10; i++) {
        const float q = u(rng);
        const bool hurt = i < 4;
        Person::Next n;
        n.what = hurt ? (q < .35f ? Person::Leaves : q < .6f ? Person::Elsewhere : q < .8f ? Person::Holds : Person::Repeeks) : (q < .4f ? Person::Holds : q < .68f ? Person::Repeeks : q < .82f ? Person::Elsewhere : q < .93f ? Person::Pushes : Person::Leaves);
        n.wait = around(.8f, .5f);
        n.same = u(rng) < .6f;
        n.hurt = hurt;
        p.nexts.push_back(n);
    }
    p.swings = {{2, around(.35f, .4f)}, {1, 0}};
    p.trades.push_back({around(1.3f, .4f), 9, u(rng) < .35f + .5f * k.head});
    p.utility.push_back({Object::Flash, around(.6f, .3f)});
    for (int i = 0; i < 3; i++) p.longs.push_back({20 + 12 * float(i), std::max(.16f, around(k.reaction * .85f, .2f)), u(rng) < k.sniper, i == 0 ? Person::Elsewhere : Person::Holds, around(1.6f, .2f)});
    return p;
}

Person personOf(const Habits* habits, int rank, std::mt19937& rng, bool* real) {
    const bool has = habits && habits->enough(rank);
    if (real) *real = has;
    Person made = madeUp(rank, rng);
    if (!has) return made;
    std::vector<const Person*> good;
    for (const Person& p : habits->ranks[size_t(rank)].persons)
        if (p.fights >= Habits::kOwnFights && !p.shots.empty()) good.push_back(&p);
    Person p = *good[rng() % good.size()];
    // what nobody saw this person do, it does as the others of its rank
    const auto fill = [&](auto member) {
        if (!(p.*member).empty()) return;
        for (size_t tries = 0; tries < 12 && (p.*member).empty(); tries++) p.*member = good[rng() % good.size()]->*member;
        if ((p.*member).empty()) p.*member = made.*member;
    };
    fill(&Person::bursts), fill(&Person::strafes), fill(&Person::holds), fill(&Person::nexts), fill(&Person::swings), fill(&Person::trades), fill(&Person::utility), fill(&Person::longs);
    return p;
}

}
