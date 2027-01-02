// The texts of the program (content.h): the ones inside it, and the files of the folder "content" over them, read again when one comes or goes.
#include "app/app.h"
#include "trainer/content.h"
#include <commdlg.h>
#include <shellapi.h>

using namespace trainer;
using namespace std::chrono_literals;

namespace {
    std::string_view ownTexts() {
        const HRSRC r = FindResourceW(nullptr, L"TRAINER_TEXTS", MAKEINTRESOURCEW(10));  // RT_RCDATA
        const HGLOBAL h = r ? LoadResource(nullptr, r) : nullptr;
        const void* p = h ? LockResource(h) : nullptr;
        return p ? std::string_view(static_cast<const char*>(p), SizeofResource(nullptr, r)) : std::string_view();
    }

    // The names and times of what is in the folder: another one means that something changed.
    std::string stateOf(const std::filesystem::path& folder) {
        std::string s;
        std::error_code e;
        for (const auto& f : std::filesystem::directory_iterator(folder, e))
            if (f.path().extension() == L".content") s += textOf(f.path().filename()) + std::to_string(f.last_write_time(e).time_since_epoch().count()) + '/';
        return s;
    }
}

std::filesystem::path askFile(HWND owner, const wchar_t* filter, const wchar_t* title) {
    wchar_t name[MAX_PATH]{};
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = owner;
    o.lpstrFilter = filter;
    o.lpstrFile = name;
    o.nMaxFile = MAX_PATH;
    o.lpstrTitle = title;
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&o) ? name : L"";
}

// From time to time, and when the program opens.
void App::pollTexts() {
    if (time < texts.next) return;
    texts.next = time + 2;
    const auto folder = rootFolder() / L"content";
    std::string now = stateOf(folder);
    if (texts.read && now == texts.state) return;
    texts.read = true;
    texts.state = std::move(now);
    texts.files = loadContent(ownTexts(), folder);
}

void App::textRows() {
    kit.section("CHANGES TO TEXTS AND SCENARIOS");
    kit.note("A small file can change a text, a number of an aim scenario, or add new ones, without an update. It works at once, and REMOVE takes it back.");
    std::filesystem::path doomed;
    for (const ContentFile& f : texts.files) {
        if (f.file.empty()) {
            kit.note("The texts of the program are wrong. " + f.error);
            continue;
        }
        ImGui::PushID(textOf(f.file.filename()).c_str());
        const std::string changed = f.changed.empty() ? "" : f.changed.size() == 1 ? f.changed[0] : std::to_string(f.changed.size()) + " things";
        if (kit.actions(f.title.empty() ? textOf(f.file.stem()) : f.title, f.error.empty() ? changed : "wrong", {"REMOVE"}) == 0) doomed = f.file;
        if (!f.error.empty()) kit.note("It is not used. " + f.error);
        ImGui::PopID();
    }
    if (!texts.notice.empty()) kit.note(texts.notice);
    const int press = kit.buttons({"ADD FROM A FILE", "OPEN FOLDER"});
    const auto folder = rootFolder() / L"content";
    std::error_code e;
    if (press == 0 && !ui.unattended && !texts.choice.valid())
        texts.choice = std::async(std::launch::async, [w = window] { return askFile(w, L"Changes (*.content;*.scenario)\0*.content;*.scenario\0", L"Choose the file with the changes"); });
    if (press == 1) {
        std::filesystem::create_directories(folder, e);
        ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    if (texts.choice.valid() && texts.choice.wait_for(0s) == std::future_status::ready)
        if (const auto from = texts.choice.get(); !from.empty()) {
            // checked before it goes in
            std::string text, why;
            Content trial = content();
            Scenario one;
            const bool scenario = from.extension() == L".scenario";
            if (!readWholeFile(from, text)) texts.notice = "The file could not be opened.";
            else if (scenario ? !readScenario(one, text, why) : !readContent(trial, text, why)) texts.notice = "Nothing was changed. " + why;
            else {
                const auto to = rootFolder() / (scenario ? L"scenarios" : L"content");
                std::filesystem::create_directories(to, e);
                std::filesystem::copy_file(from, to / from.filename(), std::filesystem::copy_options::overwrite_existing, e);
                texts.notice = e ? "It could not be copied." : "Done. " + (scenario ? one.title : trial.title.empty() ? std::to_string(trial.changed.size()) + " things changed" : trial.title) + ".";
            }
            texts.next = 0;
        }
    if (!doomed.empty()) {
        std::filesystem::rename(doomed, std::filesystem::path(doomed).replace_extension(L".removed"), e);
        texts.notice = "Removed. It is as it was before that file.";
        texts.next = 0;
    }
}
