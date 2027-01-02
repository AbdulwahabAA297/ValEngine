// The page "MY FILES" of the main menu: reading everything of the game at once, updating from a file, the copy of everything and the drills that come with
// the program. And what was asked for from outside (trainer/order.h).
#include "app/app.h"
#include "trainer/content.h"
#include "trainer/order.h"
#include "update/install.h"
#include <algorithm>
#include <commdlg.h>
#include <fstream>
#include <shlobj.h>
#include <wrl/client.h>

using namespace trainer;

namespace {
    std::filesystem::path askFolder(HWND owner) {
        std::filesystem::path chosen;
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return chosen;
        {
            Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
            Microsoft::WRL::ComPtr<IShellItem> item;
            DWORD with = 0;
            PWSTR name = nullptr;
            if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))) && SUCCEEDED(dialog->GetOptions(&with))
                && SUCCEEDED(dialog->SetOptions(with | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM)) && SUCCEEDED(dialog->SetTitle(L"Where the copy goes"))
                && SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResult(&item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &name))) {
                chosen = name;
                CoTaskMemFree(name);
            }
        }
        CoUninitialize();
        return chosen;
    }

    std::filesystem::path askPackage(HWND owner) {
        wchar_t name[MAX_PATH]{};
        OPENFILENAMEW o{};
        o.lStructSize = sizeof o;
        o.hwndOwner = owner;
        o.lpstrFilter = L"A release (*.zip)\0*.zip\0";
        o.lpstrFile = name;
        o.nMaxFile = MAX_PATH;
        o.lpstrTitle = L"Choose the .zip of a release, with SHA256SUMS.txt next to it";
        o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
        return GetOpenFileNameW(&o) ? name : L"";
    }

    std::string today() {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char b[32];
        std::snprintf(b, sizeof b, "%04d-%02d-%02d", t.wYear, t.wMonth, t.wDay);
        return b;
    }

    std::string gigabytes(uint64_t bytes) {
        char b[32];
        std::snprintf(b, sizeof b, "%.1f", double(bytes) / double(1ull << 30));
        return b;
    }

    template <class T> bool came(std::future<T>& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }
}

std::filesystem::path App::rootFolder() const { return dataFolder.parent_path(); }

// Goes on also while playing.
void App::pollMyFiles() {
    pollTexts();
    if (!program.readAll) program.readAll = std::make_unique<ReadAll>(dataFolder);
    if (!program.fullCopy) program.fullCopy = std::make_shared<FullCopy>();
    if (time < filesPolled) return;
    filesPolled = time + .5;
    program.readAll->step(mapReads);
}

void App::myFilesPage() {
    ReadAll& all = *program.readAll;
    all.look(time);
    kit.beginList("my files", MenuKit::kUnderSubtabs);
    kit.section("EVERYTHING OF THE GAME");
    if (!all.looked()) kit.note("Looking at what is here.");
    else {
        kit.note(all.whole() ? "All of it is here. The program opens without VALORANT, without the key and without the internet."
                             : "Once all of it is here, the program opens without VALORANT, without the key and without the internet, also if the key is never published again.");
        if (all.isGoing()) {
            std::string now = all.now();
            if (mapReads.isReading() && !mapReads.now().empty())
                now += (now.empty() ? "" : "  ") + mapTitle(mapReads.now()) + ": " + mapReads.doing() + ", " + std::to_string(int(mapReads.part() * 100)) + "%";
            kit.note("Reading. You can play meanwhile. " + now);
            if (kit.buttons({"STOP READING"}) == 0) all.stop();
        } else if (!all.whole() && kit.buttons({"READ EVERYTHING"}) == 0) all.start(mapReads);
        for (const std::string& f : all.failures()) kit.note("Not read. " + f);
        for (const Kept& k : all.list())
            kit.actions(k.name, k.name == "Skins" ? std::to_string(k.here) + " of " + std::to_string(k.all) + ", read in COLLECTION" : k.whole() ? "here" : std::to_string(k.here) + " of " + std::to_string(k.all), {});
    }

    bool& opens = program.folds["read a map again"];
    kit.fold("READ A MAP AGAIN", opens);
    if (opens) {
        kit.note("When a map looks wrong, or the game changed it. Yours stays until the new one is whole.");
        for (const auto& [map, title] : gameMaps()) {
            std::error_code e;
            if (!std::filesystem::exists(dataFolder / (map + L".map"), e)) continue;
            const MapReads::State s = mapReads.of(map);
            const bool goes = s == MapReads::State::Reading || s == MapReads::State::Waiting;
            if (goes) kit.actions(title, s == MapReads::State::Reading ? mapReads.doing() : "in line", {});
            else if (kit.actions(title, s == MapReads::State::Failed ? "Not read. " + mapReads.failure(map) : "", {"READ AGAIN"}) == 0) mapReads.again(map);
        }
    }

    kit.section("UPDATE FROM A FILE");
    const auto view = program.updater ? program.updater->view() : update::Updater::View{};
    using Stage = update::Updater::Stage;
    if (!program.updater) kit.note("Only in an installed copy of the program.");
    else {
        kit.note("For a release you have on this PC. Its SHA256SUMS.txt has to be in the same folder. If the new one does not open, this one comes back.");
        if (view.stage == Stage::Failed) kit.note(view.error);
        if (view.stage == Stage::Preparing) kit.note("Checking the file.");
        if (view.stage == Stage::Ready || updateReady()) kit.note("It is ready, and opens now or the next time.");
        else if (kit.buttons({"CHOOSE THE .ZIP"}) == 0 && !ui.unattended && !packageChoice.valid()) packageChoice = std::async(std::launch::async, askPackage, window);
        if (came(packageChoice))
            if (const auto chosen = packageChoice.get(); !chosen.empty()) program.updater->startFrom(chosen);
    }

    kit.section("ONE COPY OF EVERYTHING");
    const FullCopy::View copy = program.fullCopy->view();
    kit.note("The program, its code, all it read and everything of yours, in one folder on another drive. It holds files of Riot Games and your key, so it is only for you.");
    if (copy.isGoing) {
        kit.note(copy.total ? "Copying: " + gigabytes(copy.done) + " of " + gigabytes(copy.total) + " GB." : "Counting the files.");
        if (kit.buttons({"STOP COPYING"}) == 0) program.fullCopy->cancel();
    } else {
        if (!copy.error.empty()) kit.note(copy.error);
        else if (copy.isDone) kit.note("Done and checked: " + textOf(copy.to));
        if (kit.buttons({"CHOOSE WHERE"}) == 0 && !ui.unattended && !folderChoice.valid()) folderChoice = std::async(std::launch::async, askFolder, window);
        if (came(folderChoice))
            if (const auto chosen = folderChoice.get(); !chosen.empty())
                std::thread([c = program.fullCopy, from = rootFolder(), chosen, name = "ValEngine copy " + today()] { c->run(from, chosen, name); }).detach();
    }

    textRows();
    kit.section("DRILLS THAT COME WITH THE PROGRAM");
    const auto pack = options.exe.parent_path() / L"packs" / L"drills";
    std::error_code e;
    if (!std::filesystem::exists(pack, e)) kit.note("Only in an installed copy of the program.");
    else {
        kit.note(packNotice.empty() ? "470 drills for the 13 maps, made by clayprod from where professionals play. None of yours is replaced." : packNotice);
        if (kit.buttons({"ADD THEM TO MINE"}) == 0) {
            const auto [added, had] = addDrillPack(pack, drillsFolder());
            packNotice = std::to_string(added) + " added." + (had ? " " + std::to_string(had) + " were there already, and stay as they are." : "") + " They are in MAPS, in the map of each one.";
            drillLists.clear();
        }
    }
    kit.endList();
}

// ---- shared/trainer.txt

// With what it knows now. In a map the heights of the heads come from the model of the game; until then, the last ones told stay.
void App::tellTrainer() {
    if (test.on) return;
    std::error_code e;
    const auto folder = sharedFolder(), file = folder / L"trainer.txt", fresh = folder / L"trainer.tmp";
    Told t;
    t.version = options.version;
    std::ifstream old(file);
    for (std::string w; old >> w;)
        if (w == "head") old >> t.head >> t.crouchedHead;
    old.close();
    if (botRenderer.isReady() && !bots.skeleton.names.empty()) {
        Bot b;
        b.j.height = 196;
        t.head = bots.head(b);
        b.j.height = 156;
        t.crouchedHead = bots.head(b);
    }
    for (const auto& [map, title] : gameMaps())
        if (std::filesystem::exists(dataFolder / (map + L".map"), e)) t.maps.push_back(textOf(map));
    for (const auto& [gun, stats] : statsOf)
        if (isGun(thingOf(gun)) && gun != "Ability") t.limits.push_back({gun, int(accurateSpeed(stats))});
    for (const Need& n : needs())
        if (n.has < n.wants) t.needs.push_back(n.what + (n.of.empty() ? "" : " " + n.of) + " " + std::to_string(n.has) + " " + std::to_string(n.wants));
    std::filesystem::create_directories(folder, e);
    std::ofstream f(fresh, std::ios::binary);
    f << tellOf(t);
    f.close();
    if (f) std::filesystem::rename(fresh, file, e);
}

// What the program still waits for from the other one: of which rank or map, how many there are and how many it needs.
std::vector<Need> App::needs() {
    std::vector<Need> r;
    const auto people = habitsNow();
    for (size_t k = 0; k < kRanks.size(); k++) {
        const int fights = people ? people->ranks[k].fights : 0;
        if (fights > 0 || int(k) == int(settings.botsRank) || std::string(kRanks[k].name) == "Immortal") r.push_back({"habits", kRanks[k].name, fights, Habits::kFights});
    }
    const auto strafes = strafesNow();
    const int rank = std::clamp(int(settings.aimRank), 0, 8);
    r.push_back({"strafes", kRanks[size_t(rank)].name, strafes ? int(strafes->ranks[size_t(rank)].size()) : 0, 50});
    std::error_code e;
    for (const std::string& map : content().pool)
        if (std::filesystem::exists(dataFolder / pathOf(map + ".map"), e)) {
            const Holds* h = holdsOfFile(map);
            r.push_back({"holds", map, h ? int(h->all.size()) : 0, 6});
        }
    int mine = 0;
    matchList.poll(matchesFolder(), time);
    for (const auto& row : matchList.rows()) mine += !row.head.agent.empty() && row.head.whole;
    r.push_back({"matches", "mine", mine, 20});
    return r;
}

// ---- what was asked for from outside

// Opens it, also from another place. False: it could not.
bool App::follow(const Order& order) {
    if (const auto done = command(order)) return *done;
    const Target t = targetOf(order, rootFolder());
    if (t.ended != Opened) {
        matchNotice = t.why;
        return false;
    }
    if (editor) editor->save();
    // in the place that is open, with no loading
    const std::string needs = order.kind == "lesson" ? "Room" : order.kind == "aim" ? aimPlace(order) : t.map;
    if (order.kind != "match" && !level.isMenu && !watch && needs == textOf(level.name)) return startOrder(order);
    const auto number = [&](size_t i, double missing) { return i < t.more.size() ? std::atof(t.more[i].c_str()) : missing; };
    go(needs.empty() ? L"Menu" : std::wstring(pathOf(needs).wstring()));
    if (order.kind == "drill") program.next->drill = t.file;
    else if (order.kind == "match") {
        program.next->match = t.file;
        program.next->matchAt = {number(0, 0), number(1, -1)};
        program.next->item = t.item;
    } else if (!needs.empty()) program.next->order = order.text();
    return true;
}
