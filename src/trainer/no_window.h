// What is asked for without opening a window: ValEngine.exe --check and --sight. They end with a number (trainer/order.h).
#pragma once
#include <filesystem>
#include <string>

namespace trainer {
int sightWithoutWindow(const std::filesystem::path& root, const std::string& name);  // matches/<id>.sight
int checkWithoutWindow(const std::filesystem::path& root, const std::string& name, const std::string& version);
}
