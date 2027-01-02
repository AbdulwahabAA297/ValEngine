// trainer: the rhythm mode with a song that another program plays, such as Spotify.
#include "app/rhythm/rhythm_stage.h"
#include "trainer/words.h"
#include <algorithm>
#include <chrono>
#include <cmath>

using namespace trainer;

namespace {
    constexpr float kApproach = 900;
    bool isDone(const auto& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }

    // How strong each range is now, as the equalizer of the sky shows it.
    Spectrum::Levels levelsOf(const std::vector<float>& s, float& loud) {
        Spectrum::Levels r{};
        if (s.size() < 1024) return r;
        const size_t n = 1024, from = s.size() - n;
        float most = 0;
        for (size_t b = 0; b < r.size(); b++) {
            // one frequency of each range (Goertzel)
            const double hz = 45 * std::pow(9000. / 45, (double(b) + .5) / double(r.size()));
            const float k = float(2 * std::cos(6.283185307 * hz / LiveSong::kRate));
            float a = 0, c = 0;
            for (size_t i = 0; i < n; i++) {
                const float x = s[from + i] * (.5f - .5f * float(std::cos(6.283185307 * double(i) / double(n)))) + k * a - c;
                c = a, a = x;
            }
            r[b] = std::pow(std::max(0.f, a * a + c * c - k * a * c), .25f) * (1 + float(b) * .05f);
            most = std::max(most, r[b]);
        }
        loud = std::max({most, loud * .9985f, .02f});
        for (float& v : r) v = std::clamp(v / loud, 0.f, 1.f);
        return r;
    }
}

std::filesystem::path RhythmStage::songFile(const std::string& name) const { return folder_.parent_path() / L"songs" / pathOf(fileNameFor(name) + ".song"); }

void RhythmStage::startLive() {
    begin(0);
    video_.pause();
    live_ = true;
    map_ = {};
    map_.approach = kApproach;
    file_.clear();
    phase_ = Phase::Playing;
    wait_ = 0;
    heardSong_ = {};
    liveName_.clear();
    liveNotice_ = "Play a song in Spotify, on this PC.";
    ear_.open();
    freshLive();
}

void RhythmStage::stopLive() {
    if (!live_) return;
    keepLive();
    live_ = false;
    ear_.close();
    heardSong_.ends();
    map_ = {};
    phase_ = Phase::Empty;
}

// The score begins again, and the song goes on.
void RhythmStage::freshLive() {
    map_.orbs.clear();
    landed_.clear();
    game_.start(map_, 0);
    started_ = true;
    told_ = 0;
}

// What was heard whole is listened to once more, in the background, and then it is known.
void RhythmStage::keepLive() {
    if (liveName_.empty()) return;
    const auto whole = heardSong_.whole();
    if (!whole) return;
    keeping_.push_back(std::async(std::launch::async, [sound = std::move(*whole), name = liveName_, file = songFile(liveName_), look = map_] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        LiveSong::Known k{listenToSong(sound, look).orbs, double(sound.middle.size()) / LiveSong::kRate};
        if (k.orbs.size() > 20) saveText(file, songText(name, k));
    }));
}

void RhythmStage::nextLive(const Ear::Song& s) {
    keepLive();
    liveName_ = s.known ? s.name() : "";
    std::optional<LiveSong::Known> known;
    std::string text, title, error;
    LiveSong::Known k;
    if (!liveName_.empty() && readWholeFile(songFile(liveName_), text) && readSong(title, k, text, error)) known = std::move(k);
    heardSong_.begins(s.known ? s.at - s.position : Ear::clock(), std::move(known), unsigned(std::hash<std::string>{}(liveName_)));
    map_.title = liveName_.empty() ? "What this PC plays" : liveName_;
    freshLive();
}

void RhythmStage::updateLive(bool playing, const Settings& settings) {
    counting_ = false;
    showsVideo_ = false;
    std::erase_if(keeping_, [](const auto& f) { return isDone(f); });
    offset_ = settings.musicOffset / 1000;
    const double now = Ear::clock();
    const Ear::Song s = ear_.song();
    auto heard = ear_.take();
    if (!ear_.error().empty()) liveNotice_ = ear_.error();
    // another song, or another place of this one
    const bool jumped = s.known && s.playing && heardSong_.going() && std::fabs((s.at - s.position) - (now - heardSong_.time(now))) > 2.5;
    if (!heardSong_.going() ? !heard.empty() && (!s.known || s.playing) : (s.known && s.name() != liveName_) || jumped) nextLive(s);
    const bool sounds = heardSong_.going() && (!s.known || s.playing);
    if (sounds)
        for (const Ear::Heard& h : heard) {
            heardSong_.hears(h.middle.data(), h.side.data(), h.middle.size(), h.until);
            lastSound_.insert(lastSound_.end(), h.middle.begin(), h.middle.end());
        }
    if (lastSound_.size() > 4096) lastSound_.erase(lastSound_.begin(), lastSound_.end() - 2048);
    if (isDone(looking_)) {
        const auto [found, from] = looking_.get();
        heardSong_.looked(found, from);
    } else if (!looking_.valid() && sounds && heardSong_.wantsLook(now)) {
        double from = 0;
        SoundTrack piece = heardSong_.piece(from);
        looking_ = std::async(std::launch::async, [piece = std::move(piece), from, look = map_] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            return std::pair{listenToSong(piece, look), from};
        });
    }
    liveNotice_ = !ear_.error().empty() ? ear_.error() : !heardSong_.going() ? "Play a song in Spotify, on this PC." : !sounds ? "Paused." : heardSong_.ready() ? "" : heardSong_.knows() ? "I know this one. Finding where it is..." : "Listening to the song...";
    const double at = heardSong_.time(now);
    if (sounds) {
        for (Orb& o : heardSong_.orbs(at + kApproach / 1000 + .4)) {
            map_.add(o);
            game_.add(map_.orbs.back());
        }
        time_ = at - offset_;
        // in the menu the song goes on, and nothing of it counts
        if (!playing) game_.pass(time_ + .3);
        game_.update(time_);
    }
    // the bars rise at once and fall slowly
    const float dt = float(std::clamp(now - liveWas_, 0., .1));
    liveWas_ = now;
    const Spectrum::Levels level = sounds ? levelsOf(lastSound_, loud_) : Spectrum::Levels{};
    for (size_t b = 0; b < level.size(); b++) music_[b] = level[b] > music_[b] ? music_[b] + (level[b] - music_[b]) * std::min(1.f, dt * 35) : std::max(level[b], music_[b] - dt * 1.9f);
}

bool RhythmStage::liveRows(MenuKit& kit) {
    kit.section("SONGS FROM SPOTIFY");
    bool goes = false;
    if (live_) {
        const Ear::Song s = ear_.song();
        kit.note(!liveNotice_.empty() ? liveNotice_ : "Playing " + map_.title + (heardSong_.knows() ? ". I know this one." : ". It is the first time: the next one, all of its hits are known."));
        if (ear_.hearsAll()) kit.note("This Windows cannot hear one program alone, so it hears the whole PC, and the sounds of this program are off while it does.");
        const int press = kit.buttons({"GO ON", "STOP LISTENING"});
        if (press == 1) stopLive();
        goes = press == 0;
    } else {
        kit.note("Press play in Spotify, on this PC, and the orbs follow the song. The first time it listens for some seconds, and then they come on the beat. The next time it knows the whole song. Any other player works too. Only the times of the hits are kept, never the sound.");
        if (kit.buttons({"PLAY ALONG"}) == 0) startLive(), goes = true;
    }
    if (ImGui::GetTime() - keptAt_ > 3) {
        keptAt_ = ImGui::GetTime();
        kept_.clear();
        std::error_code e;
        for (const auto& f : std::filesystem::directory_iterator(folder_.parent_path() / L"songs", e)) {
            std::string text, title, error;
            LiveSong::Known k;
            if (f.path().extension() == L".song" && readWholeFile(f.path(), text) && readSong(title, k, text, error)) kept_.push_back({title, k.orbs.size()});
        }
        std::sort(kept_.begin(), kept_.end());
    }
    if (!kept_.empty()) kit.note("Songs it knows: " + std::to_string(kept_.size()) + ".");
    return goes;
}
