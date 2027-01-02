#include "app/app.h"
#include "trainer/no_window.h"
#include "trainer/valorant_guard.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Options options = readOptions();
    if (!options.test.on && trainer::valorantIsOpen()) {  // trainer: never at the same time
        MessageBoxW(nullptr, L"VALORANT is open. To keep your account safe, this program is never open at the same time.\n\nClose VALORANT and open this again.", L"ValEngine",
            MB_ICONINFORMATION);
        return 0;
    }
    if (!options.sight.empty()) return trainer::sightWithoutWindow(options.exe.parent_path().parent_path(), options.sight);  // trainer
    if (!options.check.empty()) return trainer::checkWithoutWindow(options.exe.parent_path().parent_path(), options.check, options.version);  // trainer
    Program program;
    while (true) {
        program.next.reset();
        // on the heap: the application is large for the stack
        const int result = std::make_unique<App>(options, program)->run(instance);
        if (!program.next) return result;
        options.map = std::filesystem::path(options.map).replace_filename(program.next->map + L".map").wstring();
        options.drill = program.next->drill;
        options.match = program.next->match;  // trainer
        options.matchAt = program.next->matchAt;
        options.item = program.next->item;
        options.start = program.next->order;
        options.order.clear();
        options.test.clicks.clear();
    }
}
