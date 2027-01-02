// Everything of mine in one file, and back from it: results, routes, drills, holds, spots, plans, scenarios and settings. The file is a plain .zip, without
// compression, that any program opens. Nothing of the game goes in it, nor the key, nor my matches.
#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace trainer {

// What of the folder of the program goes in it, by its place from there, with / between folders.
bool goesInBackup(std::string_view relative);

struct ZipItem { std::string name; std::string data; };
std::string zipOf(const std::vector<ZipItem>& items);
// Only the ones made here or packed again without compression. Every file is checked.
bool readZip(std::vector<ZipItem>& items, std::string_view zip, std::string& error);

struct Backup { int files = 0, replaced = 0; std::string error; };
Backup saveBackup(const std::filesystem::path& root, const std::filesystem::path& file);
// What there is now and is different goes to a folder next to it first: backups/before <when>.
Backup bringBack(const std::filesystem::path& root, const std::filesystem::path& file, const std::string& when);

}
