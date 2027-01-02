#include "game/settings/settings.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

// start of the key lines: key.jump=32 0
static const std::string kKeyPrefix = "key.";

template <class F> static void fields(Settings& a, F f) {
    // The values of the game (movement, view, weapons, bots) are not listed here: neither the menu nor the file can change them.
    f("sens", a.sens, 0.001f, 10.f);
    f("ads_sens", a.adsSens, 0.01f, 10.f);
    f("scope_sens", a.scopeSens, 0.01f, 10.f);
    f("toggle_crouch", a.toggleCrouch, 0.f, 1.f);
    f("toggle_walk", a.toggleWalk, 0.f, 1.f);
    f("show_crosshair", a.showCrosshair, 0.f, 1.f);
    f("current_crosshair", a.currentCrosshair, 0.f, 99.f);
    f("game_fps", a.gameFps, 0.f, 500.f);
    f("menu_fps", a.menuFps, 0.f, 500.f);
    f("resolution_width", a.resolutionWidth, 0.f, 16384.f);
    f("resolution_height", a.resolutionHeight, 0.f, 16384.f);
    f("true_stretch", a.trueStretch, 0.f, 1.f);
    f("render_scale", a.renderScale, 50.f, 200.f);
    f("vsync", a.vsync, 0.f, 1.f);
    f("toggle_aim", a.toggleAim, 0.f, 1.f);
    f("toggle_scope", a.toggleScope, 0.f, 1.f);
    f("loop_kills", a.loopKills, 0.f, 1.f);
    f("endless_abilities", a.endlessAbilities, 0.f, 1.f);
    f("left_handed", a.leftHanded, 0.f, 1.f);
    f("auto_equip", a.autoEquip, 0.f, 1.f);
    f("volume", a.volume, 0.f, 1.f);
    f("narration", a.narration, 0.f, 1.f);
    f("music_volume", a.musicVolume, 0.f, 1.f);
    f("music_offset_ms", a.musicOffset, -300.f, 300.f);
    f("hit_volume", a.hitVolume, 0.f, 1.f);
    f("hit_sound", a.hitSound, 0.f, 99.f);
    f("music_video", a.musicVideo, 0.f, 1.f);
    f("editor_video", a.editorVideo, 0.f, 1.f);
    f("editor_snap", a.editorSnap, 0.f, 1.f);
    f("music_banner", a.musicBanner, 0.f, 1.f);
    f("blood", a.blood, 0.f, 1.f);
    f("tracers", a.tracers, 0.f, 1.f);
    f("show_hud", a.showHud, 0.f, 1.f);
    f("show_chat", a.showChat, 0.f, 1.f);
    f("show_info", a.showInfo, 0.f, 1.f);
    f("bots_weapon", a.botsGun, -1.f, 19.f);
    f("bots_rank", a.botsRank, 0.f, 8.f);
    f("drill_ammo", a.drillAmmo, 0.f, 2.f);
    f("bots_armor", a.botsArmor, 0.f, 1.f);
    f("bots_hitboxes", a.botsHitboxes, 0.f, 1.f);
    f("kill_banner", a.killBanner, 0.f, 1.f);
    f("skull", a.skull, 0.f, 1.f);
    f("outline", a.outline, 0.f, 1.f);
    f("outline_color", a.outlineColor, 0.f, 2.f);
    f("bots_shoot", a.botsShoot, 0.f, 1.f);
    f("stop_trainer", a.stopTrainer, 0.f, 4.f);  // trainer
    f("stop_level", a.stopLevel, 1.f, 3.f);
    f("error_graph", a.errorGraph, 0.f, 3.f);
    f("round_summary", a.roundSummary, 0.f, 1.f);
    f("help", a.help, 0.f, 2.f);
    f("guide_line", a.guideLine, 0.f, 1.f);
    f("guide_marker", a.guideMarker, 0.f, 1.f);
    f("guide_degrees", a.guideDegrees, 0.f, 1.f);
    f("guides_everywhere", a.guidesEverywhere, 0.f, 1.f);
    f("train_level", a.trainLevel, 0.f, 3.f);
    f("show_cards", a.showCards, 0.f, 1.f);
    f("show_pixels", a.showPixels, 0.f, 1.f);
    f("game_speed", a.gameSpeed, 50.f, 100.f);
    f("speed_grows", a.speedGrows, 0.f, 1.f);
    f("keep_rounds", a.keepRounds, 0.f, 1.f);
    f("real_bots", a.realBots, 0.f, 1.f);
    f("aim_rank", a.aimRank, 0.f, 8.f);
    f("aim_score", a.aimScore, 0.f, 2.f);
    f("aim_guard", a.aimGuard, 0.f, 1.f);
    f("full_who", a.fullWho, 0.f, 2.f);
    f("full_enemies", a.fullEnemies, 1.f, 5.f);
    f("full_mates", a.fullMates, 0.f, 4.f);
    f("full_attack", a.fullAttack, 0.f, 1.f);
    f("dm_enemies", a.dmEnemies, 1.f, 13.f);
    f("dm_kills", a.dmKills, 5.f, 100.f);
    f("dm_minutes", a.dmMinutes, 2.f, 30.f);
    f("burst_limit", a.burstLimit, 0.f, 10.f);
    f("burst_far", a.burstFar, 0.f, 1.f);
    f("day_minutes", a.dayMinutes, 10.f, 600.f);
    f("day_each", a.dayEach, 5.f, 30.f);
    f("day_ranked", a.dayRanked, 0.f, 1.f);
    f("day_parts", a.dayParts, 0.f, 16383.f);
    f("dash_guide", a.dashGuide, 0.f, 1.f);
    f("smoke_guide", a.smokeGuide, 0.f, 1.f);
}

bool loadSettings(Settings& a, const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) return false;
    std::string line;
    std::vector<Crosshair> crosshairs;
    std::array<bool, kActionCount> read{};
    while (std::getline(in, line)) {
        const auto p = line.find('=');
        if (p == std::string::npos) continue;
        const std::string name = line.substr(0, p);
        if (name == "language") {
            // The earlier preview used 2 for an explicit choice of Simplified Chinese.
            const auto value = line.substr(p + 1);
            a.language = value == "2" ? Language::Chinese : languageFor(value);
            continue;
        }
        if (name == "crosshair") {
            std::string v = line.substr(p + 1);
            const auto t = v.find('\t');
            Crosshair c;
            std::string e;
            if (t != v.npos && crosshairs.size() < kMaxCrosshairs && parseCode(v.substr(t + 1), c, e)) {
                c.name = v.substr(0, t);
                crosshairs.push_back(std::move(c));
            }
            continue;
        }
        if (name.starts_with(kKeyPrefix)) {
            std::istringstream ts(line.substr(p + 1));
            int k0 = 0, k1 = 0;
            if (ts >> k0 >> k1)
                for (size_t i = 0; i < kActionCount; i++)
                    if (name.substr(kKeyPrefix.size()) == kActionInfos[i].lookupKey) {
                        read[i] = true;
                        a.keys.t[i] = {k0 > 0 && k0 < kKeyCount ? k0 : 0, k1 > 0 && k1 < kKeyCount ? k1 : 0};
                    }
            continue;
        }
        std::istringstream ss(line.substr(p + 1));
        float v;
        if (!(ss >> v) || !std::isfinite(v)) continue;
        fields(a, [&](const char* n, float& target, float lo, float hi) { if (name == n) target = std::clamp(v, lo, hi); });
    }
    // an action newer than the file does not take a key that already does something
    for (size_t i = 0; i < kActionCount; i++)
        for (size_t o = 0; o < kActionCount && !read[i]; o++)
            for (int k : a.keys.t[o])
                if (read[o] && k && k == a.keys.t[i][0]) a.keys.t[i][0] = 0;
    if (!crosshairs.empty()) a.crosshairs = std::move(crosshairs);
    a.currentCrosshair = std::floor(std::min(a.currentCrosshair, float(a.crosshairs.size() - 1)));
    return true;
}

bool saveSettings(const Settings& a, const std::filesystem::path& file) {
    auto fresh = file;
    fresh += ".tmp";
    std::ofstream out(fresh, std::ios::trunc);
    out << "language=" << localeInfo(a.language).code << '\n';
    Settings copy = a;
    fields(copy, [&](const char* n, float& v, float, float) { out << n << '=' << v << '\n'; });
    for (size_t i = 0; i < kActionCount; i++)
        out << kKeyPrefix << kActionInfos[i].lookupKey << '=' << a.keys.t[i][0] << ' ' << a.keys.t[i][1] << '\n';
    for (const Crosshair& c : a.crosshairs) out << "crosshair=" << c.name << '\t' << writeCode(c) << '\n';
    out.close();
    return out && settleFile(fresh, file);
}
