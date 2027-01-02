#include "trainer/results.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <random>

namespace trainer {

namespace {
    std::string escaped(const std::string& s) {
        std::string r = "\"";
        for (const char c : s) {
            if (c == '"' || c == '\\') (r += '\\') += c;
            else if (static_cast<unsigned char>(c) < 32) {
                char b[8];
                std::snprintf(b, sizeof b, "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                r += b;
            } else r += c;
        }
        return r + "\"";
    }
    const char* wentName(Went w) { return w == Went::Left ? "left" : w == Went::Right ? "right" : "other"; }
}

const char* gunOf(int gun) {
    static constexpr std::array<const char*, 20> kNames{"Classic", "Shorty", "Frenzy", "Ghost", "Bandit", "Sheriff", "Stinger", "Spectre", "Bucky", "Judge", "Bulldog", "Guardian", "Phantom", "Vandal",
        "Warden", "Marshal", "Outlaw", "Operator", "Ares", "Odin"};
    return gun >= 0 && gun < int(kNames.size()) ? kNames[size_t(gun)] : "";
}

JsonLine& JsonLine::raw(const char* key, const std::string& value) {
    if (!all_.empty()) all_ += ',';
    all_ += std::string("\"") + key + "\":" + value;
    return *this;
}
JsonLine& JsonLine::text(const char* key, const std::string& value) { return raw(key, value.empty() ? "null" : escaped(value)); }
JsonLine& JsonLine::number(const char* key, double value, int decimals) {
    if (!std::isfinite(value)) return null(key);
    char b[48];
    std::snprintf(b, sizeof b, "%.*f", decimals, value);
    const std::string s = b;
    return raw(key, s.find_first_not_of("-0.") == s.npos && s[0] == '-' ? s.substr(1) : s);  // never -0
}
JsonLine& JsonLine::number(const char* key, const std::optional<float>& value, int decimals) { return value ? number(key, double(*value), decimals) : null(key); }
JsonLine& JsonLine::number(const char* key, const std::optional<int>& value) { return value ? raw(key, std::to_string(*value)) : null(key); }
JsonLine& JsonLine::yes(const char* key, bool value) { return raw(key, value ? "true" : "false"); }
JsonLine& JsonLine::yes(const char* key, const std::optional<bool>& value) { return value ? yes(key, *value) : null(key); }
JsonLine& JsonLine::null(const char* key) { return raw(key, "null"); }

JsonLine lineFor(const char* kind, const std::string& time, const Context& c) {
    JsonLine l;
    l.number("v", 1).text("kind", kind).text("time", time).text("run", c.run).text("session", c.session).text("map", c.map).text("mode", c.mode).text("source", c.source);
    l.number("round", double(c.round)).yes("retry", c.retry).text("rank", c.rank).yes("habits", c.habits).text("weapon", c.weapon).text("ammo", c.ammo).text("abilities", c.abilities);
    l.number("burst_limit", c.burstLimit).text("stop_trainer", c.stopTrainer).text("weekly", c.weekly).text("plan", c.plan).text("help", c.help).number("game_speed", double(c.gameSpeed));
    return l.text("agent", c.agent);
}

std::string fightLine(const std::string& time, const Context& c, const Fight& f) {
    JsonLine l = lineFor("fight", time, c);
    l.number("fight", double(f.number)).number("enemy_x", double(f.enemy.x), 1).number("enemy_y", double(f.enemy.y), 1).number("enemy_z", double(f.enemy.z), 1).yes("enemy_crouched", f.enemyCrouched);
    l.number("my_x", double(f.mine.x), 1).number("my_y", double(f.mine.y), 1).number("my_z", double(f.mine.z), 1).null("callout").number("distance_m", double(f.distance), 1);
    l.number("height_deg", f.height, 1).number("side_deg", f.side, 1).number("height_cm", f.heightCm, 1).number("first_bullet_ms", f.firstBullet).number("bullets", double(f.bullets));
    l.number("moving_bullets", double(f.movingBullets)).yes("moving", f.moving).number("speed", f.speed).number("stop_ms", f.stop).text("strafe", f.strafe ? wentName(*f.strafe) : "");
    l.number("aim_off_deg", f.aimOff, 1).number("aim_speed", f.aimSpeed).text("click", !f.clickedEarly ? "" : *f.clickedEarly ? "early" : "settled");
    l.text("result", f.result == FightEnd::Won ? "won" : f.result == FightEnd::Lost ? "lost" : "broke_off").number("open_to", double(f.openTo)).yes("did_not_clear", f.didNotClear);
    l.yes("same_peek_twice", f.samePeek).yes("one_at_a_time", f.oneAtATime).text("peek", peekName(f.peek)).number("angles_open", double(f.anglesOpen)).number("seen_before_shot_ms", f.seenBeforeShot);
    l.yes("stopped", f.moving ? std::optional(!*f.moving) : std::nullopt).yes("back_to_cover", f.backToCover).yes("dash_ready", f.dashReady).text("enemy_weapon", gunOf(f.enemyGun));
    l.number("he_saw_first_ms", f.heSawFirst).number("body_shown", f.bodyShown).yes("crouched", f.crouched).yes("crouch_cost", f.crouchCost).number("reload_bullets_left", f.reloadBullets);
    return l.text("through", f.through == Fight::Wall ? "wall" : f.through == Fight::Smoke ? "smoke" : "").done();
}

std::string roundLine(const std::string& time, const Context& c, const RoundReport& r, const RoundEnd& e) {
    JsonLine l = lineFor("round", time, c);
    l.text("result", e.won ? "won" : "lost").text("ended", e.ended).number("seconds", r.seconds, 1).number("bots", double(e.bots)).number("kills", double(r.kills)).number("fights", double(r.fights.size()));
    return l.text("job", e.job).yes("job_done", e.jobDone).text("mistake", mistakeName(r.mistake())).done();
}

std::string angleLine(const std::string& time, const Context& c, const AnglePlace& p, const AngleTry& t, const char* level, const std::optional<float>& seenBeforeShot,
        const std::optional<bool>& stopped, const std::optional<bool>& backToCover) {
    JsonLine l = lineFor("angle", time, c);
    l.text("angle", p.id).text("level", level).number("enemy_x", double(p.feet.x), 1).number("enemy_y", double(p.feet.y), 1).number("enemy_z", double(p.feet.z), 1).text("callout", p.callout);
    if (t.opened) l.number("distance_m", double(t.distance), 1).number("height_deg", double(t.height), 1).number("side_deg", double(t.side), 1).number("height_cm", double(t.heightCm), 1);
    else l.null("distance_m").null("height_deg").null("side_deg").null("height_cm");
    l.text("aimed", kAimedNames[size_t(t.aimed)]).number("ms_late", t.late).yes("bot_there", p.bot).yes("good", t.good).text("peek", peekName(t.peek)).number("angles_open", double(t.together));
    return l.number("seen_before_shot_ms", seenBeforeShot).yes("stopped", stopped).yes("back_to_cover", backToCover).done();
}

std::string timeNow() {
    const std::time_t now = std::time(nullptr);
    std::tm here{}, there{};
#ifdef _WIN32
    localtime_s(&here, &now);
    gmtime_s(&there, &now);
#else
    localtime_r(&now, &here);
    gmtime_r(&now, &there);
#endif
    there.tm_isdst = here.tm_isdst;
    const int minutes = int(std::lround(std::difftime(std::mktime(&here), std::mktime(&there)) / 60));
    char b[64], zone[16];
    std::snprintf(zone, sizeof zone, "%c%02d:%02d", minutes < 0 ? '-' : '+', std::abs(minutes) / 60 % 100, std::abs(minutes) % 60);
    std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%S", &here);
    return std::string(b) + zone;
}

std::string newRun() {
    std::random_device random;
    std::string r;
    for (int k = 0; k < 8; k++) r += "abcdefghijkmnpqrstuvwxyz23456789"[random() % 32];
    return r;
}

bool addResults(const std::filesystem::path& folder, const std::string& time, const std::vector<std::string>& lines) {
    if (lines.empty()) return true;
    std::error_code e;
    std::filesystem::create_directories(folder, e);
    const auto file = folder / (time.substr(0, 7) + ".jsonl");
    std::string all;
    // a line that was cut, when the power went out in the middle of it, does not spoil the next one
    if (std::ifstream before(file, std::ios::binary); before && before.seekg(-1, std::ios::end) && before.get() != '\n') all = "\n";
    for (const std::string& l : lines) all += l + "\n";
    std::ofstream f(file, std::ios::binary | std::ios::app);
    f.write(all.data(), std::streamsize(all.size()));
    return bool(f.flush());
}

std::string fightText(const Fight& f) {
    char b[200];
    std::string r;
    const auto say = [&](const char* how, auto... v) {
        std::snprintf(b, sizeof b, how, v...);
        if (!r.empty()) r += "  ";
        r += b;
    };
    if (f.heightCm) {
        if (std::fabs(*f.heightCm) <= 15) say("Crosshair at his head.");
        else say("Crosshair %.0f cm %s his head.", double(std::fabs(*f.heightCm)), *f.heightCm > 0 ? "over" : "under");
        if (std::fabs(*f.side) > 5) say("%.0f degrees to the %s.", double(std::fabs(*f.side)), *f.side > 0 ? "right" : "left");
    } else if (f.result == FightEnd::Lost) say("You never had him on the screen.");
    if (f.firstBullet) say("First bullet after %.0f ms.", double(*f.firstBullet));
    if (f.moving) {
        if (*f.moving) say("Shot moving, at %.0f cm/s%s.", double(f.speed.value_or(0)), f.stop && *f.stop > -500 ? (", " + std::to_string(int(-*f.stop)) + " ms too early").c_str() : "");
        else if (f.stop) say("Stood for %.0f ms before it.", double(*f.stop));
    }
    if (f.clickedEarly.value_or(false)) say("Clicked %.1f degrees before his head, still turning.", double(f.aimOff.value_or(0)));
    if (f.openTo >= 2) say("Open to %d of them.", f.openTo);
    if (f.oneAtATime) say("Good: only one of them at a time.");
    for (const Mistake m : f.mistakes())
        if (m == DidNotClear || m == SamePeekTwice || m == Reloading || m == Crouching || m == DashUnused) say("%s", mistakeText(m));
    return r;
}

}
