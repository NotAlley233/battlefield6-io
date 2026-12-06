#pragma once

#include <cstdint>

namespace bf6io::app {

struct AppColors {
    float visible_box[4]{0.55f, 0.58f, 1.0f, 1.0f};
    float hidden_box[4]{0.45f, 0.45f, 0.45f, 1.0f};
    float visible_bone[4]{1.0f, 1.0f, 1.0f, 1.0f};
    float hidden_bone[4]{0.35f, 0.35f, 0.35f, 1.0f};
    float distance[4]{1.0f, 1.0f, 1.0f, 1.0f};
};

std::uint32_t to_argb(const float color[4]);

}  // namespace bf6io::app
