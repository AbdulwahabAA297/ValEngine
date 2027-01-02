// What to open, said from outside: ValEngine.exe --open match a7f3c21e.match 12 51000. The launcher looks whether it can be opened, and the game opens it.
// Orders that open nothing: "page need", "do skip", "set rank Immortal" (trainer/link.cpp).
// Only names of files: each kind is looked for in its own folder. Nothing here uses the window, so both of them and the tests have the same rules.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace trainer {

enum Ended : int { Opened = 0, NotOpened = 2, ValorantIsOpen = 3, MapNotRead = 4 };  // what the launcher ends with

struct Order {
    std::string kind;
    std::vector<std::string> words;  // what comes after it
    bool any() const { return !kind.empty(); }
    std::string text() const;  // in one line, for a program that is already open
};
Order orderFrom(const std::vector<std::string>& words);  // kind first
Order orderFrom(const std::string& text);

struct Target {
    Ended ended = NotOpened;
    std::string why;  // when it cannot be opened
    std::string map;  // of the game; empty: it opens in the main menu
    std::filesystem::path file;
    std::string item;  // what came after the #
    std::vector<std::string> more;
};
// root: the folder of the launcher.
Target targetOf(const Order& order, const std::filesystem::path& root);

// A name of a file and nothing else: no folder, no way out of the one it belongs to.
bool isPlainName(const std::string& name);
// The line "map" of a file of the program. Empty: it has none near its start.
std::string mapIn(const std::filesystem::path& file);

// The mark of the window of the program of this folder, for the launcher to find it.
std::wstring markOf(const std::filesystem::path& root);

}
