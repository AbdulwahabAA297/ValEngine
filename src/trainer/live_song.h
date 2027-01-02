// A song that somebody else plays, such as Spotify: this program only hears it. While it is heard for the first time its beat is found, and the orbs come on
// the beats that are still to come; the next time the whole song is known. Only the times of the hits are kept, never the sound.
#pragma once
#include "game/rhythm/auto_map.h"
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace trainer {

// How much later the live ones come than the saved ones, so that the most of them are at the same time; seconds. Nothing: they do not fit.
// likely: the one that is expected, for when several of them fit.
std::optional<double> lineUp(const std::vector<double>& saved, const std::vector<double>& live, double reach, double likely = 0);

class LiveSong {
public:
    static constexpr int kRate = 24000;
    static constexpr double kFirst = 6, kEach = 2, kPiece = 24;  // seconds: until the first look, between two, and how much of it each one hears
    struct Known { std::vector<Orb> orbs; double lasts = 0; };

    // at: the clock when its beginning was, or would have been.
    void begins(double at, std::optional<Known> known, unsigned seed = 1);
    bool going() const { return going_; }
    void ends() { going_ = false; }
    double time(double clock) const { return clock - start_; }  // of the song
    // More of its sound. until: the clock of the last one of these samples. What was not heard in between is silence.
    void hears(const float* middle, const float* side, size_t count, double until);

    // Listening takes a moment, and is done somewhere else: when it is time, its last seconds, and when they begin.
    bool wantsLook(double clock) const;
    SoundTrack piece(double& from);
    void looked(const AutoMap& found, double from);

    // The orbs until that time of the song that were not given yet.
    std::vector<Orb> orbs(double until);
    bool knows() const { return known_.has_value(); }
    bool ready() const { return bpm_ > 0 || (known_ && lined_); }
    float bpm() const { return float(bpm_); }
    // All of what was heard, to know it the next time. Nothing: not enough of it, or known already.
    std::optional<SoundTrack> whole() const;
private:
    void adopt(double bpm, double beat);
    Orb next(double time);
    bool going_ = false, lined_ = false;
    double start_ = 0, heardFrom_ = 0;  // of the song: where the sound begins
    SoundTrack sound_;
    double lookedAt_ = 0, moved_ = 0;  // moved_: how far it went from what the player said
    int looks_ = 0;
    std::optional<Known> known_;
    double bpm_ = 0, beat_ = 0;  // beat_: a moment of the song with a beat
    double otherBpm_ = 0, otherBeat_ = 0;
    double given_ = -1e9;
    std::mt19937 rng_{1};
    float x_ = .5f, y_ = .5f;
};

// songs/<name>.song
std::string songText(const std::string& title, const LiveSong::Known& k);
bool readSong(std::string& title, LiveSong::Known& k, std::string_view text, std::string& error);

}
