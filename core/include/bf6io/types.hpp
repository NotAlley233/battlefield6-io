#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace bf6io {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Mat4 {
    std::array<float, 16> m{};
};

enum class MatrixLayout {
    RowVector,
    ColumnVector,
};

struct Viewport {
    int width = 0;
    int height = 0;
};

struct ScreenRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }

inline Vec3 normalize(Vec3 a) {
    const float len = length(a);
    if (len <= 0.000001f) {
        return {};
    }
    return a * (1.0f / len);
}

// BF6-IO 的矩阵按行向量解释（docs/BF6.md 的离线几何检查）。
// 行向量：clip = p * M；列向量：clip = M * p。
std::optional<Vec2> world_to_screen(const Mat4& matrix, const Vec3& world, const Viewport& viewport,
                                    MatrixLayout layout = MatrixLayout::RowVector);

}  // namespace bf6io
