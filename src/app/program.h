// What goes on when the player leaves one place for another: the window, the video card, the interface the reading of all the skins and of the maps, and the updates.
// Everything else belongs to App, which is born and ends with each place.
#pragma once
#include "app/game_hud/hud_art.h"
#include "app/map_reads.h"
#include "app/refresher.h"
#include "engine/audio/sound.h"
#include "engine/render/renderer.h"
#include "game/weapons/skins.h"
#include "trainer/day.h"
#include "trainer/full_copy.h"
#include "trainer/history.h"
#include "trainer/read_all.h"
#include "update/updater.h"
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct Program {
    HWND window = nullptr;
    Renderer renderer;
    std::shared_ptr<const HudPack> hud;  // the drawings of the interface
    std::unique_ptr<GameReader> extractor;
    std::unique_ptr<Refresher> refresher;
    std::unique_ptr<MapReads> mapReads;
    std::unique_ptr<update::Updater> updater;  // null: not installed, as in the folder of the project
    std::unique_ptr<trainer::ReadAll> readAll;  // trainer
    std::shared_ptr<trainer::FullCopy> fullCopy;  // trainer: of its thread too
    std::shared_future<std::shared_ptr<trainer::History>> history;  // trainer: every result there is
    trainer::Day day;  // trainer: the training of today, and what my matches say
    std::map<std::string, bool> folds;  // trainer: the sections that are open
    bool trains = false;  // trainer: the page of a map shows its trainings
    std::string notOpened;  // a new version that the launcher had to take back
    bool restarted = false, pressed = false;  // for the update; pressed: by a test
    Progress extraction;
    int extracting = -1;  // -1 nothing, 0 reading, 1 finished, 2 failed

    struct Next {
        std::wstring map;  // the name of its file, without the extension
        std::filesystem::path drill;  // one made in the editor, to play as soon as the map opens
        std::filesystem::path match;  // trainer: a real one, to watch
        std::array<double, 2> matchAt{0, -1};  // trainer: its round, from 1, and the time in it, in ms
        std::string item;  // trainer: one thing of the file, such as a situation
        std::string order;  // trainer: what to start there (trainer/order.h)
    };
    std::wstring map;  // the one chosen in the main menu
    bool defense = false;  // and the side of its drills
    // The sounds of the menus: the click that opens a place is heard to its end while the place opens.
    std::vector<SoundEvent> menuSounds;
    Sound menuSound;
    std::optional<Next> next;  // where to go after this place; none: the program ends
};
