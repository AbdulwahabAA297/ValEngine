// What goes on when the player leaves one place for another: the window, the video card, the interface and the reading of all the skins. Everything
// else belongs to App, which is born and ends with each place.
#pragma once
#include "app/game_hud/hud_art.h"
#include "engine/audio/sound.h"
#include "engine/render/renderer.h"
#include "game/weapons/skins.h"
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct Program {
    HWND window = nullptr;
    Renderer renderer;
    std::shared_ptr<const HudPack> hud;  // the drawings of the interface
    std::unique_ptr<GameReader> extractor;
    Progress extraction;
    int extracting = -1;  // -1 nothing, 0 reading, 1 finished, 2 failed

    struct Next {
        std::wstring map;  // the name of its file, without the extension
        std::filesystem::path drill;  // one made in the editor, to play as soon as the map opens
    };
    std::wstring map;  // the one chosen in the main menu
    bool defense = false;  // and the side of its drills
    // The sounds of the menus: the click that opens a place is heard to its end while the place opens.
    std::vector<SoundEvent> menuSounds;
    Sound menuSound;
    std::optional<Next> next;  // where to go after this place; none: the program ends
};
