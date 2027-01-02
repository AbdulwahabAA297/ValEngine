#include "trainer/route.h"
#include "trainer/rest.h"
#include <algorithm>
#include <set>

namespace trainer {

std::string Route::freshId() const {
    for (int n = int(angles.size()) + 1;; n++) {
        const std::string id = "a" + std::to_string(n);
        if (std::none_of(angles.begin(), angles.end(), [&](const Angle& a) { return a.id == id; })) return id;
    }
}

bool readRoute(Route& route, std::string_view text, std::string& error) {
    Route r;
    bool first = true, ended = false;
    int end = -1;
    std::set<std::string> ids;
    error.clear();
    eachLine(text, [&](int n, std::string_view line) {
        if (std::exchange(first, false)) {
            error = wrongHeader(line, "route");
            return error.empty();
        }
        Words w(line);
        const std::string_view what = w.next();
        Angle* a = r.angles.empty() ? nullptr : &r.angles.back();
        const auto isOf = [&](std::string_view name) { return what == name; };
        if (isOf("angle")) {
            r.angles.emplace_back();
            r.angles.back().id = w.word();
            if (!isId(r.angles.back().id)) error = wrongAt(n, "the id of an angle is letters and digits");
            else if (!ids.insert(r.angles.back().id).second) error = wrongAt(n, "two angles have the same id");
            r.angles.back().stand.x = r.angles.back().enemy.x = 1e9f;  // until they are said
        } else if (isOf("end")) {
            end = w.number<int>();
            ended = true;
            return false;
        } else if (!a) {
            if (r.advice.read(what, w)) {
            } else if (isOf("title")) r.title = w.rest();
            else if (isOf("map")) r.map = w.rest();
            else if (isOf("side")) r.side = w.word() == "defense" ? "defense" : "attack";
            else if (isOf("source")) r.source = w.word();
            else if (isOf("kind")) r.attack = w.next() == "attack";
            else if (isOf("site")) r.site = w.word();
            else if (isOf("alone")) r.alone = w.number<int>() > 0;
            else if (isOf("ghost")) {
                Route::Ghost g;
                g.match = w.word();
                g.round = w.number<int>();
                g.player = w.number<int>();
                if (w.good()) r.ghost = g;
            } else if (isOf("used")) {
                std::array<int, 3> u{};
                for (int& v : u) v = w.number<int>();
                if (w.good()) r.used = u;
            } else return true;  // a line of a newer one
        } else if (isOf("stand")) a->stand = w.place();
        else if (isOf("enemy")) {
            a->enemy = w.place();
            a->crouched = w.more() && w.number<int>() > 0;
        } else if (isOf("walk")) {
            if (a->walk.size() < 60) a->walk.push_back(w.place());
        } else if (isOf("chance")) a->chance = std::clamp(w.number<int>(), 0, 100);
        else if (isOf("weapon")) a->weapon = std::clamp(w.number<int>(), -1, 19);
        else if (isOf("callout")) a->callout = w.rest();
        else if (isOf("why")) a->why = w.rest();
        else if (isOf("at")) a->at = w.number<int>();
        else if (isOf("spot")) a->spot = w.word();
        else if (isOf("after")) {
            Route::After s;
            s.feet = w.place();
            s.yaw = w.number<float>();
            r.after = s;
        } else return true;
        if (error.empty() && !w.good()) error = wrongAt(n, "\"" + std::string(what) + "\" has a value missing or that is not a number");
        return error.empty();
    });
    if (first) error = "The file is empty.";
    if (error.empty() && !ended) error = "The line \"end\" is missing: the file is not whole.";
    if (error.empty() && end != int(r.angles.size())) error = "It says it has " + std::to_string(end) + " angles, and has " + std::to_string(r.angles.size()) + ".";
    if (error.empty() && (r.angles.empty() || r.angles.size() > Route::kMost)) error = "A route has from 1 to 40 angles.";
    if (error.empty() && r.map.empty()) error = "It does not say its map.";
    if (error.empty())
        for (const Angle& a : r.angles)
            if (a.stand.x > 1e8f || a.enemy.x > 1e8f) error = "The angle " + a.id + " needs \"stand\" and \"enemy\".";
    if (!error.empty()) return false;
    if (r.title.empty()) r.title = "Route";
    route = std::move(r);
    return true;
}

bool loadRoute(Route& route, const std::filesystem::path& file, std::string& error) {
    std::string text;
    if (!readWholeFile(file, text)) return error = "The file could not be opened.", false;
    return readRoute(route, text, error);
}

std::string routeText(const Route& r) {
    std::string t = "route 1\ntitle " + r.title + "\nmap " + r.map + "\nside " + r.side + "\nsource " + r.source + '\n' + r.advice.lines();
    const auto add = [&](const std::string& what, const std::string& v) {
        if (!v.empty()) t += what + ' ' + v + '\n';
    };
    if (r.attack) t += "kind attack\n";
    add("site", r.site);
    if (r.alone) t += *r.alone ? "alone 1\n" : "alone 0\n";
    if (r.ghost) t += "ghost " + r.ghost->match + ' ' + std::to_string(r.ghost->round) + ' ' + std::to_string(r.ghost->player) + '\n';
    if (r.used) t += "used " + std::to_string((*r.used)[0]) + ' ' + std::to_string((*r.used)[1]) + ' ' + std::to_string((*r.used)[2]) + '\n';
    for (const Angle& a : r.angles) {
        t += "angle " + a.id + '\n';
        for (const Vec3& v : a.walk) t += "walk " + written(v) + '\n';
        t += "stand " + written(a.stand) + "\nenemy " + written(a.enemy) + (a.crouched ? " 1" : " 0") + "\nchance " + std::to_string(a.chance) + "\nweapon " + std::to_string(a.weapon) + '\n';
        if (a.at >= 0) t += "at " + std::to_string(a.at) + '\n';
        add("callout", a.callout);
        add("why", a.why);
        add("spot", a.spot);
    }
    if (r.after) t += "after " + written(r.after->feet) + ' ' + written(r.after->yaw, 2) + '\n';
    return t + "end " + std::to_string(r.angles.size()) + '\n';
}

Route routeFrom(const DrillPlan& plan, const World& world, const Ways& ways) {
    constexpr float kFar = 30000;
    Route r;
    r.title = plan.title;
    r.map = plan.map;
    r.site = plan.site;
    r.side = plan.defense ? "defense" : "attack";
    r.source = "drill";
    std::vector<size_t> order(plan.spots.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::vector<size_t> left = plan.places(order);
    Vec3 here = plan.start;
    while (!left.empty() && r.angles.size() < Route::kMost) {
        // the nearest one on foot, and from the way to it the first place where it can be seen
        float best = 1e9f;
        size_t which = 0;
        std::vector<Vec3> way;
        for (size_t k = 0; k < left.size(); k++) {
            const DrillSpot& s = plan.spots[left[k]];
            const float straight = flatDistance(here, s.looksFrom());
            if (straight >= best) continue;
            std::vector<Vec3> q = ways.empty() ? std::vector<Vec3>{here, s.looksFrom()} : ways.walk(world, here, s.looksFrom(), kFar);
            float far = q.empty() ? straight * 3 : 0;
            for (size_t i = 1; i < q.size(); i++) far += flatDistance(q[i - 1], q[i]);
            if (far < best) best = far, which = k, way = std::move(q);
        }
        const DrillSpot& s = plan.spots[left[which]];
        left.erase(left.begin() + std::ptrdiff_t(which));
        Angle a;
        a.id = r.freshId();
        a.enemy = s.looksFrom();
        a.crouched = s.opens ? s.way == OpenWay::Crouch : s.crouched;
        a.weapon = s.gun;
        a.stand = here;
        const auto sees = [&](const Vec3& feet) { return inSight(world, feet + Vec3{0, 0, 175}, a.enemy, a.crouched ? 156.f : 196.f, a.crouched ? 115.f : 155.f); };
        if (!sees(here) && way.size() > 1) {
            constexpr float kStep = 30;
            bool found = false;
            for (size_t i = 1; i < way.size() && !found; i++) {
                const float far = flatDistance(way[i - 1], way[i]);
                for (float at = 0; at < far && !found; at += kStep) {
                    const Vec3 p = way[i - 1] + (way[i] - way[i - 1]) * (at / std::max(1.f, far));
                    const auto feet = rest(world, p, 45, 120);
                    if (!feet || !sees(*feet)) continue;
                    a.stand = *feet;
                    found = true;
                }
                if (!found && i + 1 < way.size()) a.walk.push_back(way[i]);
            }
            if (!found) a.walk.clear();
        }
        here = a.stand;
        r.angles.push_back(std::move(a));
    }
    return r;
}

bool settleRoute(Route& route, const World& world, std::string& error) {
    constexpr float kOff = 60;
    const auto settle = [&](Vec3& p, float height, const std::string& which) {
        const auto there = rest(world, p, 45, kOff, height);
        if (there) return p = *there, true;
        // a place in the middle of something: somewhere beside it
        for (int k = 0; k < 8; k++) {
            const Vec3 q = p + heading(float(k) * 45 * kDegree) * 30;
            if (const auto near = rest(world, q, 45, kOff, height)) return p = *near, true;
        }
        error = which + " is not on the floor of this map.";
        return false;
    };
    for (Angle& a : route.angles) {
        if (!settle(a.stand, 196, "The place to stand of " + a.id)) return false;
        if (!settle(a.enemy, a.crouched ? 156.f : 196.f, "The enemy of " + a.id)) return false;
        for (Vec3& v : a.walk)
            if (const auto there = rest(world, v, 45, 120)) v = *there;
    }
    if (route.after && !settle(route.after->feet, 196, "The place after the plant")) return false;
    return true;
}

}
