#include "bf6io/app/colors.hpp"

#include <algorithm>
#include <cmath>

namespace bf6io::app {

namespace {

std::uint32_t channel(float value) {
    return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

}  // namespace

std::uint32_t to_argb(const float color[4]) {
    return (channel(color[3]) << 24) | (channel(color[0]) << 16) | (channel(color[1]) << 8) | channel(color[2]);
}

}  // namespace bf6io::app
