#include "bf6io/types.hpp"

namespace bf6io {

std::optional<Vec2> world_to_screen(const Mat4& matrix, const Vec3& world, const Viewport& viewport,
                                    MatrixLayout layout) {
    if (viewport.width <= 0 || viewport.height <= 0) {
        return std::nullopt;
    }

    float clip_x = 0.0f;
    float clip_y = 0.0f;
    float clip_w = 0.0f;

    if (layout == MatrixLayout::RowVector) {
        clip_x = world.x * matrix.m[0] + world.y * matrix.m[4] + world.z * matrix.m[8] + matrix.m[12];
        clip_y = world.x * matrix.m[1] + world.y * matrix.m[5] + world.z * matrix.m[9] + matrix.m[13];
        clip_w = world.x * matrix.m[3] + world.y * matrix.m[7] + world.z * matrix.m[11] + matrix.m[15];
    } else {
        clip_x = world.x * matrix.m[0] + world.y * matrix.m[1] + world.z * matrix.m[2] + matrix.m[3];
        clip_y = world.x * matrix.m[4] + world.y * matrix.m[5] + world.z * matrix.m[6] + matrix.m[7];
        clip_w = world.x * matrix.m[12] + world.y * matrix.m[13] + world.z * matrix.m[14] + matrix.m[15];
    }

    if (clip_w <= 0.0001f) {
        return std::nullopt;
    }

    const float ndc_x = clip_x / clip_w;
    const float ndc_y = clip_y / clip_w;
    return Vec2{
        (ndc_x * 0.5f + 0.5f) * static_cast<float>(viewport.width),
        (0.5f - ndc_y * 0.5f) * static_cast<float>(viewport.height),
    };
}

}  // namespace bf6io
