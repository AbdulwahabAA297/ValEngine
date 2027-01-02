#include "trainer/read_all.h"
#include "app/app.h"
#include "engine/core/data_versions.h"
#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;

namespace trainer {

std::vector<Kept> whatIsHere(const fs::path& data) {
    std::vector<Kept> r;
    std::error_code e;
    const auto file = [&](const char* name) { return textOf(data / name); };
    const auto one = [&](const char* name, bool here, std::vector<std::string> args) { r.push_back({name, here, 1, std::move(args)}); };
    Kept maps{"Maps", 0, int(gameMaps().size()), {}};
    for (const auto& [map, title] : gameMaps())
        maps.here += std::any_of(std::begin(kMapVersions), std::end(kMapVersions), [&](const char* v) { return App::isCurrent(data / (map + L".map"), v); });
    r.push_back(maps);
    one("Sky", std::any_of(std::begin(kMapVersions), std::end(kMapVersions), [&](const char* v) { return App::isCurrent(data / "Sky.map", v); }), {"sky", file("Sky.map")});
    one("Interface", App::isCurrent(data / "Game.hud", HudArt::kVersion), {"hud", file("Game.hud")});

    Kept weapons{"Weapons and knife", 0, int(catalog().size()) + 1, {"weapons", textOf(data)}};
    std::vector<std::string> names{App::kKnife};
    for (const auto& w : catalog()) names.push_back(w.name);
    for (const std::string& n : names) {
        const bool here = App::isCurrent(data / (n + ".weapon")) && fs::exists(data / (n + ".skins"), e);
        weapons.here += here;
        if (!here) weapons.args.push_back(n);
    }
    r.push_back(weapons);
    one("Weapon numbers", fs::exists(data / "WeaponStats.txt", e), {"table", file("WeaponStats.txt")});
    Kept pictures{"Pictures of the skins", 0, int(names.size()) + 1, {"icons", textOf(data)}};
    for (const std::string& n : names) pictures.here += App::isCurrent(SkinPictures::file(data / "icons", n), SkinPictures::kVersion);
    pictures.here += App::isCurrent(SkinPictures::file(data / "icons", SkinPictures::kWallpapers), SkinPictures::kVersion);
    r.push_back(pictures);

    // the hands say which agents there are
    const auto agents = loadAgents(data / L"hands");
    const int many = std::max(1, int(agents.size()));
    Kept hands{"Hands of the agents", 0, many, {"hands", textOf(data)}}, bodies{"Agents", 0, many, {"agents", textOf(data)}}, voices{"Voices", 0, many + 1, {"voices", textOf(data), "Wushu"}};
    for (const Agent& a : agents) {
        hands.here += App::isCurrent(handsFile(data / L"hands", a.file), kHandsVersion);
        bodies.here += App::isCurrent(data / L"agents" / (a.file + ".agent"), kAgentVersion);
        voices.here += App::isCurrent(Narrator::fileOf(data / L"voices", a.file), Narrator::kVersion);
    }
    voices.here += App::isCurrent(Narrator::fileOf(data / L"voices", Narrator::kAnnouncer), Narrator::kVersion);
    r.insert(r.end(), {hands, bodies, voices});
    one("Bodies and their movements", App::isCurrent(data / "Bot.bot", BotRenderer::kVersion), {"bot", file("Bot.bot")});
    one("Spike", App::isCurrent(data / "Spike.spike", SpikeView::kVersion), {"spike", file("Spike.spike")});
    one("Jett's abilities", App::isCurrent(data / "Jett.abilities", AbilityView::kVersion), {"abilities", "Wushu", file("Jett.abilities")});
    one("Reyna's abilities", App::isCurrent(data / "Reyna.abilities", AbilityView::kVersion), {"abilities", "Vampire", file("Reyna.abilities")});
    one("Bullet marks", App::isCurrent(data / "Impacts.fx", "TRIA"), {"impacts", file("Impacts.fx")});
    one("Steps and surfaces", SurfaceSounds::isCurrent(data / L"surfaces"), {"surfaces", textOf(data)});
    one("Kill banners", fs::exists(data / L"banners" / L"list.txt", e), {"kill-banners", textOf(data)});

    Kept skins{"Skins", 0, 0, {}};
    for (const std::string& n : names)
        for (const Skin& s : loadSkins(data / (n + ".skins"))) {
            skins.all++;
            skins.here += fs::exists(skinFile(data, s), e);
        }
    r.push_back(skins);
    return r;
}

void ReadAll::look(double now) {
    if (looking_.valid()) {
        if (looking_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        list_ = looking_.get();
        next_ = now + 3;
        return;
    }
    if (now >= next_) looking_ = std::async(std::launch::async, whatIsHere, data_);
}

// The skins are apart: they are 30 to 40 GB, and the Collection reads them.
bool ReadAll::whole() const {
    return looked() && std::all_of(list_.begin(), list_.end(), [](const Kept& k) { return k.whole() || k.name == "Skins"; });
}

void ReadAll::start(MapReads& maps) {
    failures_.clear();
    going_ = true;
    for (const auto& [map, title] : gameMaps()) maps.want(map);
    queue_.clear();
    for (const Kept& k : list_)
        if (!k.whole() && !k.args.empty()) queue_.push_back(k);
}

void ReadAll::stop() {
    going_ = false;
    queue_.clear();
    reader_.stop();
    reading_.clear();
}

void ReadAll::step(MapReads& maps) {
    if (!going_) return;
    if (const int state = reader_.check(); state == 0) return;
    else if (state == 2) failures_.push_back(reading_ + ": " + (reader_.failure().empty() ? "it stopped" : reader_.failure()));
    reading_.clear();
    if (queue_.empty()) {
        if (maps.isReading()) return;
        going_ = false;
        next_ = 0;
        return;
    }
    const Kept k = queue_.front();
    queue_.erase(queue_.begin());
    if (reader_.init(k.args)) reading_ = k.name;
    else failures_.push_back(k.name + ": " + (reader_.available() ? "the reader did not start" : "the reader was not found"));
}

std::string ReadAll::now() const {
    std::string step;
    for (size_t i = reader_.log().size(); i-- && step.empty();)
        if (const std::string l = screenLogLine(reader_.log()[i]); !l.empty()) {
            const size_t from = l.find("] ") + 2;
            step = l.substr(from, l.find(": ", from) - from);
        }
    return reading_.empty() ? "" : reading_ + (step.empty() ? "" : ": " + step);
}

std::pair<int, int> addDrillPack(const fs::path& pack, const fs::path& drills) {
    int added = 0, had = 0;
    std::error_code e;
    fs::create_directories(drills, e);
    for (const auto& f : fs::directory_iterator(pack, e)) {
        if (f.path().extension() != L".drill") continue;
        std::error_code bad;
        if (fs::exists(drills / f.path().filename(), bad)) had++;
        else added += fs::copy_file(f.path(), drills / f.path().filename(), bad);
    }
    return {added, had};
}

std::string tellOf(const Told& t) {
    char b[120];
    std::string r = "trainer 1\nversion " + t.version + "\n";
    for (const char* f : {"match", "habits", "strafes", "route", "spots", "holds", "session", "progress", "places"}) r += std::string("reads ") + f + " 1\n";
    std::snprintf(b, sizeof b, "writes results 1\nhead %.1f %.1f\neyes 175.0 135.0\nbody 196.0 156.0\n", double(t.head), double(t.crouchedHead));
    r += b;
    for (const auto& [gun, speed] : t.limits) r += "limit " + gun + " " + std::to_string(speed) + "\n";
    for (const std::string& n : t.needs) r += "need " + n + "\n";
    for (const std::string& m : t.maps) r += "map " + m + "\n";
    return r + "end " + std::to_string(t.maps.size()) + "\n";
}

}
