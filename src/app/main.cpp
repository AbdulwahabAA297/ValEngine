#include "app/app.h"
#include "trainer/valorant_guard.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Options options = readOptions();
    if (!options.test.on && trainer::valorantIsOpen()) {  // trainer: never at the same time
        MessageBoxW(nullptr, L"VALORANT is open. To keep your account safe, this program is never open at the same time.\n\nClose VALORANT and open this again.", L"ValEngine",
            MB_ICONINFORMATION);
        return 0;
    }
    Program program;
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.match = program.next->match;  // trainer
        options.test.clicks.clear();
    }
}
