// One folder with everything: the program, its code, what it read from the game and what is of the person. Made for the day when nothing can be downloaded
// any more.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace trainer {

class FullCopy {
public:
    struct View {
        bool isGoing = false, isDone = false;
        uint64_t done = 0, total = 0;  // bytes
        std::string error;
        std::filesystem::path to;
    };
    // Copies, checks the size of every file and says how it went. from: the folder of the launcher; into: where the new folder goes.
    void run(const std::filesystem::path& from, const std::filesystem::path& into, const std::string& name);
    void cancel() { cancel_ = true; }
    View view() const;
private:
    void tell(const View& v);
    mutable std::mutex lock_;
    View view_;
    std::atomic<bool> cancel_{false};
};

// What does not go: what is being downloaded, the version before and the logs.
bool goesInCopy(const std::filesystem::path& relative);

}
