#include "trainer/backup.h"
#include "trainer/words.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>

namespace fs = std::filesystem;

namespace trainer {

namespace {
    uint32_t sumOf(std::string_view data) {
        static const auto table = [] {
            std::array<uint32_t, 256> t{};
            for (uint32_t k = 0; k < 256; k++) {
                uint32_t c = k;
                for (int b = 0; b < 8; b++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                t[k] = c;
            }
            return t;
        }();
        uint32_t c = ~0u;
        for (const char b : data) c = table[(c ^ uint8_t(b)) & 255] ^ (c >> 8);
        return ~c;
    }
    void put(std::string& s, uint32_t v, int bytes) {
        for (int k = 0; k < bytes; k++) s.push_back(char(v >> 8 * k & 255));
    }
    uint32_t get(std::string_view s, size_t at, int bytes) {
        uint32_t v = 0;
        for (int k = 0; k < bytes; k++) v |= uint32_t(uint8_t(s[at + size_t(k)])) << 8 * k;
        return v;
    }
    fs::path pathFrom(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
    std::string nameFrom(const fs::path& p) {
        const auto s = p.generic_u8string();
        return {s.begin(), s.end()};
    }
    // A place inside the folder and nothing else.
    bool isSafe(std::string_view name) {
        if (name.empty() || name.front() == '/' || name.find('\\') != name.npos || name.find(':') != name.npos) return false;
        for (size_t at = 0; at <= name.size();) {
            const size_t end = std::min(name.find('/', at), name.size());
            const auto part = name.substr(at, end - at);
            if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ') return false;
            at = end + 1;
        }
        return true;
    }
}

bool goesInBackup(std::string_view name) {
    if (!isSafe(name)) return false;
    if (name == "play/settings.ini") return true;
    static constexpr struct { std::string_view folder, extension; } kOnes[]{{"results/", ".jsonl"}, {"routes/", ".route"}, {"drills/", ".drill"}, {"spots/", ".spots"}, {"holds/", ".holds"}, {"sessions/", ".session"}, {"plans/", ".session"},
        {"pixels/", ".pixels"}, {"scenarios/", ".scenario"}, {"scenarios/", ".txt"}, {"content/", ".content"}, {"matches/", ".marks"}, {"habits/", ".habits"}, {"habits/", ".paths"}, {"progress/", ".progress"}, {"places/", ".places"}, {"beatmaps/", ""}, {"songs/", ".song"}};
    return std::any_of(std::begin(kOnes), std::end(kOnes), [&](const auto& o) { return name.starts_with(o.folder) && (o.extension.empty() || name.ends_with(o.extension)); });
}

std::string zipOf(const std::vector<ZipItem>& items) {
    std::string all, list;
    for (const ZipItem& i : items) {
        const uint32_t sum = sumOf(i.data), at = uint32_t(all.size()), size = uint32_t(i.data.size()), name = uint32_t(i.name.size());
        put(all, 0x04034b50, 4), put(all, 20, 2), put(all, 0x0800, 2), put(all, 0, 2), put(all, 0, 2), put(all, 0x21, 2);
        put(all, sum, 4), put(all, size, 4), put(all, size, 4), put(all, name, 2), put(all, 0, 2);
        all += i.name + i.data;
        put(list, 0x02014b50, 4), put(list, 20, 2), put(list, 20, 2), put(list, 0x0800, 2), put(list, 0, 2), put(list, 0, 2), put(list, 0x21, 2);
        put(list, sum, 4), put(list, size, 4), put(list, size, 4), put(list, name, 2);
        put(list, 0, 2), put(list, 0, 2), put(list, 0, 2), put(list, 0, 2), put(list, 0, 4), put(list, at, 4);
        list += i.name;
    }
    const uint32_t from = uint32_t(all.size()), count = uint32_t(items.size());
    all += list;
    put(all, 0x06054b50, 4), put(all, 0, 2), put(all, 0, 2), put(all, count, 2), put(all, count, 2), put(all, uint32_t(list.size()), 4), put(all, from, 4), put(all, 0, 2);
    return all;
}

bool readZip(std::vector<ZipItem>& into, std::string_view z, std::string& error) {
    const auto fail = [&](const char* why) { return error = why, false; };
    if (z.size() < 22) return fail("It is not a .zip.");
    size_t end = z.size() - 22;
    while (get(z, end, 4) != 0x06054b50) {
        if (end == 0 || z.size() - end > 66000) return fail("It is not a whole .zip.");
        end--;
    }
    const uint32_t count = get(z, end + 10, 2);
    size_t at = get(z, end + 16, 4);
    std::vector<ZipItem> items;
    for (uint32_t k = 0; k < count; k++) {
        if (at + 46 > z.size() || get(z, at, 4) != 0x02014b50) return fail("The list of the .zip is broken.");
        const uint32_t how = get(z, at + 10, 2), sum = get(z, at + 16, 4), packed = get(z, at + 20, 4), size = get(z, at + 24, 4), name = get(z, at + 28, 2), more = get(z, at + 30, 2), said = get(z, at + 32, 2);
        const size_t local = get(z, at + 42, 4);
        if (at + 46 + name > z.size()) return fail("The list of the .zip is broken.");
        ZipItem i;
        i.name = std::string(z.substr(at + 46, name));
        at += 46 + name + more + said;
        if (i.name.empty() || i.name.back() == '/') continue;
        if (how != 0) return fail("It was packed again by another program. Use the file as the Trainer made it.");
        if (local + 30 > z.size() || get(z, local, 4) != 0x04034b50) return fail("A file of the .zip is broken.");
        const size_t from = local + 30 + get(z, local + 26, 2) + get(z, local + 28, 2);
        if (packed != size || from + size > z.size()) return fail("A file of the .zip is broken.");
        i.data = std::string(z.substr(from, size));
        if (sumOf(i.data) != sum) return fail("A file of the .zip is damaged.");
        items.push_back(std::move(i));
    }
    into = std::move(items);
    return true;
}

Backup saveBackup(const fs::path& root, const fs::path& file) {
    Backup b;
    std::vector<ZipItem> items;
    std::error_code e;
    uint64_t size = 0;
    const auto take = [&](const fs::path& f) {
        const std::string name = nameFrom(f.lexically_relative(root));
        if (!goesInBackup(name)) return;
        ZipItem i{name, {}};
        if (!readWholeFile(f, i.data)) return void(b.error = name + " could not be read.");
        size += i.data.size();
        items.push_back(std::move(i));
    };
    for (const char* folder : {"results", "routes", "drills", "spots", "holds", "sessions", "plans", "pixels", "scenarios", "content", "matches", "habits", "progress", "places", "beatmaps", "songs"})
        for (fs::recursive_directory_iterator i(root / folder, fs::directory_options::skip_permission_denied, e), last; !e && i != last; i.increment(e))
            if (i->is_regular_file(e)) take(i->path());
    if (fs::exists(root / "play" / "settings.ini", e)) take(root / "play" / "settings.ini");
    if (!b.error.empty()) return b;
    if (items.empty()) return b.error = "There is nothing of yours to save yet.", b;
    if (items.size() > 65000 || size > 3900000000ull) return b.error = "There is too much for one file.", b;
    std::sort(items.begin(), items.end(), [](const ZipItem& x, const ZipItem& y) { return x.name < y.name; });
    b.files = int(items.size());
    if (!saveText(file, zipOf(items))) b.error = "The file could not be written.";
    return b;
}

Backup bringBack(const fs::path& root, const fs::path& file, const std::string& when) {
    Backup b;
    std::string text;
    std::vector<ZipItem> items;
    if (!readWholeFile(file, text)) return b.error = "The file could not be read.", b;
    if (!readZip(items, text, b.error)) return b;
    std::erase_if(items, [](const ZipItem& i) { return !goesInBackup(i.name); });
    if (items.empty()) return b.error = "There is nothing of the Trainer in it.", b;
    for (const ZipItem& i : items) {
        const fs::path to = root / pathFrom(i.name);
        std::string now;
        std::error_code e;
        if (fs::exists(to, e)) {
            if (readWholeFile(to, now) && now == i.data) continue;
            const fs::path old = root / "backups" / pathFrom("before " + when) / pathFrom(i.name);
            fs::create_directories(old.parent_path(), e);
            fs::copy_file(to, old, fs::copy_options::overwrite_existing, e);
            if (e) return b.error = i.name + " could not be kept first, so nothing more was changed.", b;
            b.replaced++;
        }
        if (!saveText(to, i.data)) return b.error = i.name + " could not be written.", b;
        b.files++;
    }
    return b;
}

}
