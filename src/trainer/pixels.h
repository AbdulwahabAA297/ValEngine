// Places one marked: where to stand and what to aim at. pixels/<map>.pixels, one line each.
#pragma once
#include "trainer/words.h"

namespace trainer {

struct Pixel {
    std::string title;
    Vec3 feet;
    float yaw = 0, pitch = 0;  // degrees
};
bool readPixels(std::vector<Pixel>& all, std::string_view text, std::string& error);
std::string pixelsText(const std::vector<Pixel>& all);

}
