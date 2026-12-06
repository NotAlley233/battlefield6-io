#pragma once

#include <cstdint>

namespace bf6io {

// 与 BF6-IO 菜单对应的默认值。颜色是占位值，原样本的实际 RGB 未恢复。
struct Settings {
    bool players = true;       // 玩家方框
    bool health = true;        // 血量
    bool bones = false;        // 骨骼（未见初始化置 1）
    bool distance = true;      // 距离
    bool aim_circle = false;   // 自瞄圈
    bool obstacle = true;      // 障碍判断：遮挡目标排除出自瞄候选
    bool bullet_track = false; // 子弹追踪（当前样本为空实现）
    bool aim_line = false;     // 瞄准线条
    bool battle_royale = false;// 大逃杀模式

    float esp_distance = 500.0f;   // 透视距离 10..2000
    float aim_distance = 200.0f;   // 自瞄距离 1..1000
    float aim_fov = 150.0f;        // 自瞄范围（屏幕像素半径）1..1000
    float aim_speed = 2.0f;        // 自瞄速度 1..10，越高越慢

    int aim_key = 2;        // 0 关闭 / 1 左键 / 2 右键 / 16 Shift
    int aim_position = 1;   // 1 头部 / 2 胸部

    std::uint32_t excluded_team = 1;

    std::uint32_t visible_box_color = 0xFFFF0000;   // 占位
    std::uint32_t hidden_box_color = 0xFF808080;    // 占位
    std::uint32_t visible_bone_color = 0xFFFFFFFF;  // 占位
    std::uint32_t hidden_bone_color = 0xFF606060;   // 占位
    std::uint32_t distance_color = 0xFFFFFFFF;      // 占位
};

}  // namespace bf6io
