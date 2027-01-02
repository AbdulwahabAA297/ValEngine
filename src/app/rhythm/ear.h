// trainer: hears what this PC plays, as a music visualizer does: only Spotify when Windows lets one program be heard alone (from Windows 10 2004 on), and the
// whole PC otherwise. And what Windows knows of the song: its title, its artist, where it is and whether it is paused. Nothing is saved.
#pragma once
#include <memory>
#include <string>
#include <vector>

class Ear {
public:
    Ear();
    ~Ear();
    struct Song {
        bool known = false, playing = false, isSpotify = false;
        std::string title, artist;
        double position = 0, at = 0;  // seconds of the song, at this moment of clock()
        double lasts = 0;
        std::string name() const { return artist.empty() ? title : artist + " - " + title; }
    };
    struct Heard { std::vector<float> middle, side; double until = 0; };  // 24000 per second; until: clock() of the last one
    static double clock();  // seconds
    void open();  // both begin, in the background
    void close();
    std::vector<Heard> take();  // since the last time
    Song song() const;
    bool hearsAll() const;  // also this program: its own sounds have to be off
    std::string error() const;  // why nothing is heard; empty: all is well
private:
    struct Data;
    std::unique_ptr<Data> d_;
};
