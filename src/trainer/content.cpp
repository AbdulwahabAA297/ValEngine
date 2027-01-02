#include "trainer/content.h"
#include <algorithm>

namespace trainer {

namespace {
    Content now;

    template <class T> T& named(std::vector<T>& all, const std::string& id) {
        const auto i = std::find_if(all.begin(), all.end(), [&](const T& x) { return x.id == id; });
        if (i != all.end()) return *i;
        all.emplace_back();
        all.back().id = id;
        return all.back();
    }
}

const Content& content() { return now; }
void useContent(Content c) { now = std::move(c); }

const Card* findCard(std::string_view id) {
    const auto at = std::find_if(now.cards.begin(), now.cards.end(), [&](const Card& c) { return c.id == id; });
    return at == now.cards.end() ? nullptr : &*at;
}
const std::vector<Scenario>& scenarios() { return now.scenarios; }
const Scenario* scenarioNamed(std::string_view id) {
    const auto at = std::find_if(now.scenarios.begin(), now.scenarios.end(), [&](const Scenario& s) { return s.id == id; });
    return at == now.scenarios.end() ? nullptr : &*at;
}
const std::vector<AimSet>& aimSets() { return now.sets; }
std::vector<std::string> scenariosOf(std::string_view set) {
    std::vector<std::string> r;
    for (const AimSet& a : now.sets)
        if (a.id == set)
            for (const std::string& id : a.has)
                if (scenarioNamed(id)) r.push_back(id);
    return r;
}

bool readContent(Content& into, std::string_view text, std::string& error) {
    Content c = into;
    c.changed.clear();
    c.title.clear();
    enum { Nothing, OfCard, OfScenario, OfSet, OfGuide } part = Nothing;
    std::string id;
    error.clear();
    const auto settle = [&] {
        if (part == OfScenario) settleScenario(named(c.scenarios, id));
    };
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "content");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        Words w(l);
        const std::string what = w.word();
        if (what == "card" || what == "scenario" || what == "set") {
            settle();
            id = w.word();
            if (id.empty() || id.size() > 60 || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != id.npos) return fail("a name can only have small letters, numbers and -");
            part = what == "card" ? OfCard : what == "scenario" ? OfScenario : OfSet;
            // it takes the place of the one with this name
            if (part == OfCard) named(c.cards, id) = Card{id, id, {}, {}};
            else if (part == OfSet) named(c.sets, id) = AimSet{id, id, {}};
            else {
                Scenario s;
                s.id = id;
                named(c.scenarios, id) = s;
            }
            c.changed.push_back(what + ' ' + id);
            return true;
        }
        if (what == "guide") {
            settle();
            id = w.word();
            const auto i = std::find_if(c.guides.begin(), c.guides.end(), [&](const MapGuide& g) { return g.map == id; });
            if (i != c.guides.end()) c.guides.erase(i);
            c.guides.push_back({id, {}, {}});
            part = OfGuide;
            c.changed.push_back("guide " + id);
            return true;
        }
        if (what == "pool") {
            c.pool.clear();
            while (w.more()) c.pool.push_back(w.word());
            c.changed.push_back("the ranked maps");
            return true;
        }
        if (part == Nothing) {
            if (what == "title") c.title = w.rest().substr(0, 100);
            return true;
        }
        if (what == "like") {
            // as it was before this file, or as another one of it
            const std::string other = w.word();
            if (part == OfScenario) {
                const auto find = [&](const std::vector<Scenario>& all) { const auto i = std::find_if(all.begin(), all.end(), [&](const Scenario& s) { return s.id == other; }); return i == all.end() ? nullptr : &*i; };
                const Scenario* s = other == id ? find(into.scenarios) : find(c.scenarios);
                if (!s) return fail("there is no scenario called " + other);
                Scenario copy = *s;
                copy.id = id;
                named(c.scenarios, id) = copy;
            } else if (part == OfCard) {
                const auto i = std::find_if(into.cards.begin(), into.cards.end(), [&](const Card& k) { return k.id == other; });
                if (i == into.cards.end()) return fail("there is no card called " + other);
                Card copy = *i;
                copy.id = id;
                named(c.cards, id) = copy;
            } else if (part == OfSet) {
                const auto i = std::find_if(into.sets.begin(), into.sets.end(), [&](const AimSet& k) { return k.id == other; });
                if (i == into.sets.end()) return fail("there is no set called " + other);
                AimSet copy = *i;
                copy.id = id;
                named(c.sets, id) = copy;
            }
            return true;
        }
        if (part == OfCard) {
            Card& k = named(c.cards, id);
            if (what == "title") k.title = w.rest().substr(0, 80);
            else if (what == "todo" && !k.advice.todo.empty() && k.advice.todo.size() >= 3) return fail("a card has room for three steps");
            else k.advice.read(what, w);
            return true;
        }
        if (part == OfGuide) {
            if (what == "attack" || what == "defense") (what == "attack" ? c.guides.back().attack : c.guides.back().defense).push_back(w.rest().substr(0, 240));
            return true;
        }
        if (part == OfSet) {
            AimSet& s = named(c.sets, id);
            if (what == "title") s.title = w.rest().substr(0, 80);
            else if (what == "has") {
                const std::string one = w.word();
                if (std::find(s.has.begin(), s.has.end(), one) == s.has.end()) s.has.push_back(one);
            } else if (what == "without") std::erase(s.has, w.word());
            return true;
        }
        std::string why;
        return scenarioLine(named(c.scenarios, id), what, w, why) || fail(why);
    });
    if (!error.empty()) return false;
    settle();
    into = std::move(c);
    return true;
}

std::vector<ContentFile> loadContent(std::string_view own, const std::filesystem::path& folder) {
    Content c;
    std::vector<ContentFile> r;
    std::string error;
    if (!readContent(c, own, error)) r.push_back({"", "What comes with the program", error, {}});
    std::error_code e;
    std::vector<std::filesystem::path> files;
    for (const auto& f : std::filesystem::directory_iterator(folder, e))
        if (f.path().extension() == L".content") files.push_back(f.path());
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        ContentFile k;
        k.file = f;
        std::string text;
        if (!readWholeFile(f, text)) k.error = "it could not be opened";
        else if (readContent(c, text, k.error)) k.title = c.title, k.changed = c.changed;
        r.push_back(std::move(k));
    }
    c.changed.clear();
    useContent(std::move(c));
    return r;
}

}
