#include "bf6io/features.hpp"

#include <algorithm>
#include <cmath>

namespace bf6io {

namespace {

bool health_valid(float health) {
    // BF6-IO: 1..199 才参与绘制/自瞄；0、负数、>=200 跳过。
    return health >= 1.0f && health < 200.0f;
}

Vec3 aim_point(const Actor& actor, int aim_position) {
    if (aim_position == 2) {
        if (actor.bone_count >= 2) {
            return actor.bones[1];
        }
        return actor.position + Vec3{0.0f, 0.0f, 45.0f};
    }

    if (actor.bone_count >= 1) {
        return actor.bones[0];
    }
    return actor.position + Vec3{0.0f, 0.0f, 70.0f};
}

}  // namespace

std::optional<ScreenRect> compute_box(const Actor& actor, const Mat4& matrix, const Viewport& viewport) {
    Vec3 head = actor.position + Vec3{0.0f, 0.0f, 80.0f};
    Vec3 feet = actor.position;

    if (actor.bone_count >= 2) {
        head = actor.bones[0];
        feet = actor.bones[actor.bone_count - 1];
        if (feet.z > head.z) {
            std::swap(head, feet);
        }
    }

    const auto head_screen = world_to_screen(matrix, head, viewport);
    const auto feet_screen = world_to_screen(matrix, feet, viewport);
    if (!head_screen || !feet_screen) {
        return std::nullopt;
    }

    const float left = std::min(head_screen->x, feet_screen->x);
    const float right = std::max(head_screen->x, feet_screen->x);
    const float top = std::min(head_screen->y, feet_screen->y);
    const float bottom = std::max(head_screen->y, feet_screen->y);

    const float width = std::max(right - left, 8.0f);
    const float height = std::max(bottom - top, 16.0f);
    return ScreenRect{left, top, width, height};
}

float distance_to(const Actor& actor, const Vec3& camera) {
    return length(actor.position - camera);
}

EspResult evaluate_esp(const Actor& actor, const Mat4& matrix, const Viewport& viewport, const Settings& settings,
                       const Vec3& camera) {
    EspResult result;
    result.distance = distance_to(actor, camera);

    if (result.distance > settings.esp_distance && result.distance > 1.0f) {
        return result;
    }

    if (!health_valid(actor.health)) {
        return result;
    }

    const auto box = compute_box(actor, matrix, viewport);
    if (!box) {
        return result;
    }

    result.box = *box;
    result.covered = actor.visible.has_value() && !*actor.visible;
    result.health_ratio = std::clamp(actor.health / 100.0f, 0.0f, 1.0f);
    result.box_color = result.covered ? settings.hidden_box_color : settings.visible_box_color;
    result.bone_color = result.covered ? settings.hidden_bone_color : settings.visible_bone_color;
    result.draw = settings.players || settings.health || settings.bones || settings.distance;
    return result;
}

std::optional<AimTarget> select_aim_target(const std::vector<Actor>& actors, const Mat4& matrix,
                                           const Viewport& viewport, const Vec2& crosshair, const Vec3& camera,
                                           const Settings& settings) {
    std::optional<AimTarget> best;

    for (std::size_t i = 0; i < actors.size(); ++i) {
        const Actor& actor = actors[i];

        if (!health_valid(actor.health)) {
            continue;
        }

        if (actor.team == settings.excluded_team) {
            continue;
        }

        if (distance_to(actor, camera) > settings.aim_distance) {
            continue;
        }

        const Vec3 point = aim_point(actor, settings.aim_position);
        const auto screen = world_to_screen(matrix, point, viewport);
        if (!screen) {
            continue;
        }

        const float dx = screen->x - crosshair.x;
        const float dy = screen->y - crosshair.y;
        const float screen_distance = std::sqrt(dx * dx + dy * dy);

        if (screen_distance > settings.aim_fov) {
            continue;
        }

        if (settings.obstacle && actor.visible.has_value() && !*actor.visible) {
            continue;
        }

        if (!best || screen_distance < best->screen_distance) {
            best = AimTarget{i, *screen, screen_distance};
        }
    }

    return best;
}

Vec2 smooth_aim_delta(const Vec2& target, const Vec2& current, float speed) {
    const Vec2 delta{target.x - current.x, target.y - current.y};
    if (speed <= 0.01f) {
        return delta;
    }
    return Vec2{delta.x / speed, delta.y / speed};
}

TeamFilter::TeamFilter(std::uint32_t excluded, bool battle_royale)
    : excluded_(excluded), battle_royale_(battle_royale) {}

void TeamFilter::on_f1() {
    excluded_ = (excluded_ == 2) ? 1 : 2;
}

void TeamFilter::on_f2(const Actor& candidate) {
    if (battle_royale_) {
        excluded_ = candidate.team;
    }
}

void TeamFilter::on_f3() {
    if (battle_royale_) {
        excluded_ = 0;
    }
}

void TeamFilter::on_f4(const Actor& candidate, int distance_integer) {
    if (distance_integer == 0 || distance_integer == 1) {
        excluded_ = candidate.team;
    }
}

bool TeamFilter::accept(const Actor& actor) const {
    return actor.team != excluded_;
}

}  // namespace bf6io
