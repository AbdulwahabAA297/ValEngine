#include "trainer/pixels.h"

namespace trainer {

bool readPixels(std::vector<Pixel>& all, std::string_view text, std::string& error) {
    std::vector<Pixel> r;
    bool first = true;
    error.clear();
    eachLine(text, [&](int n, std::string_view line) {
        if (std::exchange(first, false)) {
            error = wrongHeader(line, "pixels");
            return error.empty();
        }
        Words w(line);
        if (w.next() != "pixel") return true;
        Pixel p;
        p.feet = w.place();
        p.yaw = w.number<float>();
        p.pitch = w.number<float>();
        p.title = w.rest();
        if (!w.good()) return error = wrongAt(n, "a place with something missing"), false;
        if (r.size() < 200) r.push_back(std::move(p));
        return true;
    });
    if (first) error = "The file is empty.";
    if (!error.empty()) return false;
    all = std::move(r);
    return true;
}

std::string pixelsText(const std::vector<Pixel>& all) {
    std::string t = "pixels 1\n";
    for (const Pixel& p : all) t += "pixel " + written(p.feet) + ' ' + written(p.yaw, 2) + ' ' + written(p.pitch, 2) + ' ' + p.title + '\n';
    return t;
}

}
