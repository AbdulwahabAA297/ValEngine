// The ValEngine.exe the player opens. It opens the game, which has the same name, from its own folder, "play", so that building and testing never
// touch the one being played. play/next is what tools/dev.ps1 publish left ready: it goes in here, when the game is not open.
//   "ValEngine.exe" [map] [wait]     wait: the update button of the game, which is closing
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

static bool inUse(const fs::path& exe) {
    const HANDLE f = CreateFileW(exe.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    return f == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND;
}

// Moving replaces the name and never writes inside the old file, which may be a hard link to the copy of dev.ps1.
static bool moveAll(const fs::path& from, const fs::path& to) {
    std::error_code e;
    if (!fs::exists(from, e)) return !e;
    for (fs::recursive_directory_iterator i(from, e), end; !e && i != end; i.increment(e)) {
        if (i->is_directory(e)) continue;
        const fs::path target = to / i->path().lexically_relative(from);
        fs::create_directories(target.parent_path(), e);
        int tries = 0;
        while (!MoveFileExW(i->path().c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
            if (++tries == 3) return false;
            Sleep(1000);
        }
    }
    return !e;
}

static void update(const fs::path& root, bool wait) {
    std::error_code e;
    const fs::path play = root / L"play", next = play / L"next";
    if (!fs::exists(next, e)) return;
    for (int i = 0; inUse(play / L"ValEngine.exe"); ++i) {
        if (!wait || i == 80) return;
        Sleep(250);
    }
    // what could not go in stays there for the next time
    if (moveAll(next / L"data", root / L"data") && moveAll(next / L"app", play)) fs::remove_all(next, e);
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t self[32768];
    GetModuleFileNameW(nullptr, self, 32768);
    fs::path root = fs::path(self).parent_path();
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const std::wstring map = argc > 1 ? argv[1] : L"Menu";  // no map: the main menu
    const bool wait = argc > 2 && std::wstring(argv[2]) == L"wait";
    LocalFree(argv);

    // in the project folder, local/play-folder.txt says where the game is played: this one only opens that one
    std::error_code e;
    std::string player;
    std::getline(std::ifstream(root / L"local" / L"play-folder.txt"), player);
    while (!player.empty() && strchr(" \t\r", player.back())) player.pop_back();
    if (!player.empty() && fs::exists(fs::path(player) / L"play", e)) root = player;

    update(root, wait);
    fs::path game = root / L"play" / L"ValEngine.exe";
    if (!fs::exists(game, e)) game = root / L"build" / L"Release" / L"ValEngine.exe";
    if (!fs::exists(game, e)) {
        MessageBoxW(nullptr, L"The rest of the game is not next to this file.\n\n"
            L"Extract the whole .zip to a folder and open \"ValEngine\" from there.", L"ValEngine", MB_ICONINFORMATION);
        return 1;
    }
    std::wstring command = L"\"" + game.wstring() + L"\" --map \"" + (root / L"data" / (map + L".map")).wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    AllowSetForegroundWindow(ASFW_ANY);  // the game comes to the front, as this one would
    if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &si, &pi)) {
        const std::wstring text = L"Windows did not open the game (error " + std::to_wstring(GetLastError()) + L"):\n\n" + game.wstring();
        MessageBoxW(nullptr, text.c_str(), L"ValEngine", MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
