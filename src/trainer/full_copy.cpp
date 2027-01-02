#include "trainer/full_copy.h"
#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;

namespace trainer {

bool goesInCopy(const fs::path& relative) {
    // compared as paths: a name may have letters that the code page of Windows does not
    const std::vector<fs::path> parts(relative.begin(), relative.end());
    if (parts.empty()) return false;
    if (parts.size() > 1 && parts[0] == fs::path("play") && (parts[1] == fs::path("update") || parts[1] == fs::path("next") || parts[1] == fs::path("previous"))) return false;
    const fs::path end = relative.extension();
    return end != fs::path(".log") && end != fs::path(".parcial") && end != fs::path(".tmp");
}

FullCopy::View FullCopy::view() const {
    const std::lock_guard hold(lock_);
    return view_;
}

void FullCopy::tell(const View& v) {
    const std::lock_guard hold(lock_);
    view_ = v;
}

void FullCopy::run(const fs::path& from, const fs::path& into, const std::string& name) {
    cancel_ = false;
    View v;
    v.isGoing = true;
    v.to = into / name;
    tell(v);
    const auto ends = [&](const std::string& why) {
        v.isGoing = false;
        v.isDone = why.empty();
        v.error = why;
        tell(v);
    };
    std::error_code e;
    const fs::path source = fs::weakly_canonical(from, e), target = fs::weakly_canonical(into, e);
    const auto inside = std::mismatch(source.begin(), source.end(), target.begin(), target.end());
    if (inside.first == source.end()) return ends("Choose a folder outside the one of the program.");
    if (fs::exists(v.to, e)) return ends("There is already a copy with this name there.");

    std::vector<std::pair<fs::path, uint64_t>> files;
    for (fs::recursive_directory_iterator i(source, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) {
        std::error_code bad;
        if (!i->is_regular_file(bad)) continue;
        const fs::path relative = i->path().lexically_relative(source);
        if (!goesInCopy(relative)) continue;
        files.emplace_back(relative, i->file_size(bad));
        v.total += files.back().second;
    }
    if (files.empty()) return ends("The folder of the program could not be read.");
    if (const auto room = fs::space(target, e); e || room.available < v.total + (uint64_t(1) << 28))
        return ends(e ? "That place could not be read." : "There is not enough space there: it needs " + std::to_string((v.total >> 30) + 1) + " GB.");
    tell(v);
    for (const auto& [relative, size] : files) {
        if (cancel_) {
            fs::remove_all(v.to, e);
            return ends("Stopped. Nothing was left there.");
        }
        const fs::path to = v.to / relative;
        fs::create_directories(to.parent_path(), e);
        fs::copy_file(source / relative, to, fs::copy_options::overwrite_existing, e);
        std::error_code bad;
        // what is being written at this moment, such as the settings, may change its size
        if (e || fs::file_size(to, bad) < size || bad) {
            const auto name8 = relative.generic_u8string();
            const std::string what(name8.begin(), name8.end());
            fs::remove_all(v.to, bad);
            return ends("This file could not be copied: " + what + ". Nothing was left there.");
        }
        v.done += size;
        tell(v);
    }
    std::ofstream(v.to / "HOW TO USE THIS COPY.txt") << "This folder has everything: the program, what it read from VALORANT, your key, and everything of yours.\n\n"
        "To play: open ValEngine.exe. It needs neither VALORANT nor the internet.\n"
        "To build the program again: play\\source has its code and the libraries it uses. Its README says how.\n\n"
        "It holds files of Riot Games and your key, so it is only for you: do not share it.\n";
    ends("");
}

}
