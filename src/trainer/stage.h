// What is kept while a match is being watched, and the matches there are in the folder.
#pragma once
#include "engine/render/renderer.h"
#include "trainer/viewer.h"
#include <atomic>
#include <future>
#include <map>
#include <memory>

namespace trainer {

struct Stage {
    ~Stage() { stop = true; }  // what is being measured gives up, and then its future waits for it
    std::unique_ptr<Viewer> viewer;
    std::string error;  // why there is none
    SpikeReplay spike;
    double at = 0;  // the moment everybody is taken to: up to one step ahead of the time of the viewer
    int round = -1;
    std::array<bool, 256> down{};  // the keys, in the last frame
    bool names = false, clean = false;  // clean: nothing over the image
    Camera last;  // of the last one seen alive
    size_t agentsKnown = 0;
    std::vector<Moment> moments;
    std::vector<int> said;
    int asking = -1;  // the moment on the screen
    std::string notice;  // in the menu
    Measures measures;
    bool saved = false;  // the measures are in the file
    std::atomic<bool> stop{false};
    std::future<Measures> measuring;
    // one's own round, seen again in the same place, and back to the training
    bool film = false;
    std::array<int, kSeats> slots{};  // the body of each seat, as in Bot::agent
    Stage() { for (int k = 0; k < kSeats; k++) slots[size_t(k)] = k; }
};

// The .match files of a folder, each one read only once.
class MatchList {
public:
    struct Row { std::filesystem::path file; MatchHead head; };
    void poll(const std::filesystem::path& folder, double now);  // from time to time, in the background
    void soon() { next_ = 0; }
    const std::vector<Row>& rows() const { return rows_; }
    bool looked() const { return looked_; }
private:
    struct Known { std::uintmax_t size = 0; std::filesystem::file_time_type time; MatchHead head; };
    using Cache = std::map<std::filesystem::path, Known>;
    std::vector<Row> rows_;
    Cache cache_;
    std::future<std::pair<std::vector<Row>, Cache>> reading_;
    double next_ = 0;
    bool looked_ = false;
};

}
