#include "bf6io/app/settings_store.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace bf6io::app {
namespace {

void put_bool(std::ofstream& out, const char* key, bool value) {
    out << key << '=' << (value ? 1 : 0) << '\n';
}

void put_float(std::ofstream& out, const char* key, float value) {
    out << key << '=' << value << '\n';
}

void put_color(std::ofstream& out, const char* key, const float color[4]) {
    out << key << '=' << color[0] << ',' << color[1] << ',' << color[2] << ',' << color[3] << '\n';
}

bool parse_bool(const std::string& value, bool fallback) {
    try {
        return std::stoi(value) != 0;
    } catch (...) {
        return fallback;
    }
}

float parse_float(const std::string& value, float fallback) {
    try {
        return std::stof(value);
    } catch (...) {
        return fallback;
    }
}

void parse_color(const std::string& value, float color[4]) {
    std::stringstream stream(value);
    std::string part;
    for (int i = 0; i < 4 && std::getline(stream, part, ','); ++i) {
        color[i] = std::clamp(parse_float(part, color[i]), 0.0f, 1.0f);
    }
}

}  // namespace

void save_settings(const AppSettings& settings, const std::wstring& path) {
    std::ofstream out(path, std::ios::trunc);
    if (!out) {
        return;
    }

    const Settings& s = settings.core;
    put_bool(out, "players", s.players);
    put_bool(out, "health", s.health);
    put_bool(out, "bones", s.bones);
    put_bool(out, "distance", s.distance);
    put_bool(out, "aim_circle", s.aim_circle);
    put_bool(out, "obstacle", s.obstacle);
    put_bool(out, "aim_line", s.aim_line);
    put_bool(out, "battle_royale", s.battle_royale);
    put_float(out, "esp_distance", s.esp_distance);
    put_float(out, "aim_distance", s.aim_distance);
    put_float(out, "aim_fov", s.aim_fov);
    put_float(out, "aim_speed", s.aim_speed);
    out << "aim_key=" << s.aim_key << '\n';
    out << "aim_position=" << s.aim_position << '\n';
    out << "excluded_team=" << s.excluded_team << '\n';
    put_color(out, "visible_box", settings.colors.visible_box);
    put_color(out, "hidden_box", settings.colors.hidden_box);
    put_color(out, "visible_bone", settings.colors.visible_bone);
    put_color(out, "hidden_bone", settings.colors.hidden_bone);
    put_color(out, "distance_color", settings.colors.distance);
}

void load_settings(AppSettings& settings, const std::wstring& path) {
    std::ifstream in(path);
    if (!in) {
        return;
    }

    Settings& s = settings.core;
    std::string line;
    while (std::getline(in, line)) {
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);

        if (key == "players") s.players = parse_bool(value, s.players);
        else if (key == "health") s.health = parse_bool(value, s.health);
        else if (key == "bones") s.bones = parse_bool(value, s.bones);
        else if (key == "distance") s.distance = parse_bool(value, s.distance);
        else if (key == "aim_circle") s.aim_circle = parse_bool(value, s.aim_circle);
        else if (key == "obstacle") s.obstacle = parse_bool(value, s.obstacle);
        else if (key == "aim_line") s.aim_line = parse_bool(value, s.aim_line);
        else if (key == "battle_royale") s.battle_royale = parse_bool(value, s.battle_royale);
        else if (key == "esp_distance") s.esp_distance = std::clamp(parse_float(value, s.esp_distance), 10.0f, 2000.0f);
        else if (key == "aim_distance") s.aim_distance = std::clamp(parse_float(value, s.aim_distance), 1.0f, 1000.0f);
        else if (key == "aim_fov") s.aim_fov = std::clamp(parse_float(value, s.aim_fov), 1.0f, 1000.0f);
        else if (key == "aim_speed") s.aim_speed = std::clamp(parse_float(value, s.aim_speed), 1.0f, 10.0f);
        else if (key == "aim_key") {
            try { s.aim_key = std::stoi(value); } catch (...) {}
        } else if (key == "aim_position") {
            try { s.aim_position = std::stoi(value); } catch (...) {}
        } else if (key == "excluded_team") {
            try { s.excluded_team = static_cast<std::uint32_t>(std::stoul(value)); } catch (...) {}
        } else if (key == "visible_box") parse_color(value, settings.colors.visible_box);
        else if (key == "hidden_box") parse_color(value, settings.colors.hidden_box);
        else if (key == "visible_bone") parse_color(value, settings.colors.visible_bone);
        else if (key == "hidden_bone") parse_color(value, settings.colors.hidden_bone);
        else if (key == "distance_color") parse_color(value, settings.colors.distance);
    }

    s.visible_box_color = to_argb(settings.colors.visible_box);
    s.hidden_box_color = to_argb(settings.colors.hidden_box);
    s.visible_bone_color = to_argb(settings.colors.visible_bone);
    s.hidden_bone_color = to_argb(settings.colors.hidden_bone);
    s.distance_color = to_argb(settings.colors.distance);
}

}  // namespace bf6io::app
