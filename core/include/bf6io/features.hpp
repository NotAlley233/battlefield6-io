#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "bf6io/game_reader.hpp"
#include "bf6io/settings.hpp"
#include "bf6io/types.hpp"

namespace bf6io {

struct EspResult {
    bool draw = false;
    bool covered = false;
    ScreenRect box{};
    float health_ratio = 0.0f;
    float distance = 0.0f;
    std::uint32_t box_color = 0;
    std::uint32_t bone_color = 0;
};

std::optional<ScreenRect> compute_box(const Actor& actor, const Mat4& matrix, const Viewport& viewport);
float distance_to(const Actor& actor, const Vec3& camera);
EspResult evaluate_esp(const Actor& actor, const Mat4& matrix, const Viewport& viewport, const Settings& settings,
                       const Vec3& camera);

struct AimTarget {
    std::size_t index = 0;
    Vec2 screen{};
    float screen_distance = 0.0f;
};

std::optional<AimTarget> select_aim_target(const std::vector<Actor>& actors, const Mat4& matrix,
                                           const Viewport& viewport, const Vec2& crosshair, const Vec3& camera,
                                           const Settings& settings);
Vec2 smooth_aim_delta(const Vec2& target, const Vec2& current, float speed);

class TeamFilter {
public:
    explicit TeamFilter(std::uint32_t excluded = 1, bool battle_royale = false);

    void on_f1();
    void on_f2(const Actor& candidate);
    void on_f3();
    void on_f4(const Actor& candidate, int distance_integer);

    bool accept(const Actor& actor) const;
    std::uint32_t excluded() const { return excluded_; }
    void set_battle_royale(bool enabled) { battle_royale_ = enabled; }
    bool battle_royale() const { return battle_royale_; }

private:
    std::uint32_t excluded_ = 1;
    bool battle_royale_ = false;
};

}  // namespace bf6io
