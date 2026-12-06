#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <unordered_map>
#include <vector>

#include "bf6io/features.hpp"
#include "bf6io/game_reader.hpp"
#include "bf6io/offsets.hpp"
#include "bf6io/records.hpp"

namespace {

constexpr std::uint64_t kBase = 0x140000000ULL;

class MockMemory : public bf6io::MemoryBackend {
public:
    MockMemory() = default;

    bool read(std::uint64_t address, void* buffer, std::size_t size) override {
        auto* out = static_cast<std::uint8_t*>(buffer);
        for (std::size_t i = 0; i < size; ++i) {
            const auto it = bytes_.find(address + i);
            if (it == bytes_.end()) {
                return false;
            }
            out[i] = it->second;
        }
        return true;
    }

    bool write(std::uint64_t address, const void* buffer, std::size_t size) override {
        const auto* in = static_cast<const std::uint8_t*>(buffer);
        for (std::size_t i = 0; i < size; ++i) {
            bytes_[address + i] = in[i];
        }
        return true;
    }

    std::uint64_t module_base() const override { return kBase; }
    bool alive() const override { return true; }

    template <typename T>
    void put(std::uint64_t address, const T& value) {
        write(address, &value, sizeof(T));
    }

private:
    std::unordered_map<std::uint64_t, std::uint8_t> bytes_;
};

bf6io::Mat4 test_projection_matrix() {
    // 正交缩放：世界 x=±5 映射到屏幕 x=200/600（800 宽），便于断言。
    bf6io::Mat4 matrix{};
    matrix.m = {0.1f, 0.0f, 0.0f, 0.0f,
                0.0f, 0.1f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f,
                0.0f, 0.0f, 0.0f, 1.0f};
    return matrix;
}

void setup_world(MockMemory& memory) {
    // matrix chain: B + 0xA24C430 -> root; root + 0x60 -> view; view + 0x480 -> 16 floats
    const std::uint64_t root = kBase + 0x1000;
    const std::uint64_t view = kBase + 0x2000;
    memory.put(kBase + bf6io::offsets::kRenderRootRva, root);
    memory.put(root + bf6io::offsets::kRenderViewOffset, view);
    memory.put(view + bf6io::offsets::kViewProjectionOffset, test_projection_matrix());

    // actor at 0x3000
    const std::uint64_t actor = kBase + 0x3000;
    memory.put<std::uint32_t>(actor + bf6io::offsets::kEntityTeam, 2);
    memory.put<bf6io::Vec3>(actor + bf6io::offsets::kEntityPosition, {0.0f, 0.0f, 10.0f});

    const std::uint64_t health_component = kBase + 0x5000;
    memory.put<std::uint64_t>(actor + bf6io::offsets::kEntityHealthComponent, health_component);
    memory.put<float>(health_component + bf6io::offsets::kHealthOffset, 100.0f);

    const std::uint64_t visibility_component = kBase + 0x5100;
    memory.put<std::uint64_t>(actor + bf6io::offsets::kEntityVisibilityComponent, visibility_component);
    memory.put<std::int32_t>(visibility_component + bf6io::offsets::kVisibilityOffset, 1);

    const std::uint64_t bone_component = kBase + 0x5200;
    const std::uint64_t bone_array = kBase + 0x6000;
    memory.put<std::uint64_t>(actor + bf6io::offsets::kEntityBoneComponent, bone_component);
    memory.put<std::uint64_t>(bone_component + bf6io::offsets::kBoneArrayOffset, bone_array);

    for (int i = 0; i < 11; ++i) {
        const std::uint64_t bone = bone_array + static_cast<std::uint64_t>(i) * bf6io::offsets::kBoneStride +
                                   bf6io::offsets::kBoneTranslation;
        memory.put<bf6io::Vec3>(bone, {0.0f, 0.0f, 10.0f - static_cast<float>(i) * 0.45f});
    }

    // record ring: counter + 2 records
    memory.put<std::uint32_t>(kBase + bf6io::offsets::kRecordCounterRva, 2);
    bf6io::EntityRecord first{2, bone_component, health_component, visibility_component};
    bf6io::EntityRecord second{1, bone_component, health_component, visibility_component};
    memory.put(kBase + bf6io::offsets::kRecordBufferRva, first);
    memory.put(kBase + bf6io::offsets::kRecordBufferRva + sizeof(bf6io::EntityRecord), second);
}

}  // namespace

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            std::cerr << "FAIL line " << __LINE__ << ": " #expr << "\n";            \
            return 1;                                                               \
        }                                                                           \
    } while (0)

int main() {
    CHECK(sizeof(bf6io::EntityRecord) == 0x1C);

    MockMemory memory;
    setup_world(memory);
    bf6io::GameReader reader(memory, memory.module_base());

    bf6io::Mat4 matrix{};
    CHECK(reader.read_matrix(matrix));
    const auto center = bf6io::world_to_screen(matrix, {0.0f, 0.0f, 10.0f}, {800, 600});
    CHECK(center.has_value());
    CHECK(std::fabs(center->x - 400.0f) < 0.01f);
    CHECK(std::fabs(center->y - 300.0f) < 0.01f);

    bf6io::Actor actor{};
    CHECK(reader.read_actor(kBase + 0x3000, actor));
    CHECK(actor.team == 2);
    CHECK(std::fabs(actor.health - 100.0f) < 0.01f);
    CHECK(std::fabs(actor.position.z - 10.0f) < 0.01f);
    CHECK(actor.bone_count == 11);
    CHECK(actor.visible.has_value() && *actor.visible);

    bf6io::Settings settings{};
    const auto esp = bf6io::evaluate_esp(actor, matrix, {800, 600}, settings, {0.0f, 0.0f, 0.0f});
    CHECK(esp.draw);
    CHECK(!esp.covered);
    CHECK(esp.box.w > 0.0f && esp.box.h > 0.0f);
    CHECK(esp.health_ratio > 0.99f);

    // visibility state 0 -> covered
    memory.put<std::int32_t>(kBase + 0x5100 + bf6io::offsets::kVisibilityOffset, 0);
    CHECK(reader.read_actor(kBase + 0x3000, actor));
    CHECK(actor.visible.has_value() && !*actor.visible);
    const auto covered = bf6io::evaluate_esp(actor, matrix, {800, 600}, settings, {0.0f, 0.0f, 0.0f});
    CHECK(covered.covered);
    CHECK(covered.box_color == settings.hidden_box_color);

    // health 0 -> not drawn
    memory.put<float>(kBase + 0x5000 + bf6io::offsets::kHealthOffset, 0.0f);
    CHECK(reader.read_actor(kBase + 0x3000, actor));
    const auto dead = bf6io::evaluate_esp(actor, matrix, {800, 600}, settings, {0.0f, 0.0f, 0.0f});
    CHECK(!dead.draw);

    // records
    std::vector<bf6io::EntityRecord> records;
    CHECK(reader.read_records(records));
    CHECK(records.size() == 2);
    CHECK(records[0].team == 2);
    CHECK(records[1].team == 1);

    bf6io::Actor from_record{};
    CHECK(reader.read_record_actor(records[0], from_record));
    CHECK(from_record.team == 2);
    CHECK(from_record.bone_count == 11);

    // aim: B at x=2 is closer to crosshair than A at x=-5; FOV 150 excludes A.
    bf6io::Actor a{};
    a.team = 2;
    a.health = 100.0f;
    a.position = {-5.0f, 0.0f, 10.0f};
    a.bone_count = 1;
    a.bones[0] = a.position;
    a.visible = true;

    bf6io::Actor b = a;
    b.position = {2.0f, 0.0f, 10.0f};
    b.bones[0] = b.position;

    std::vector<bf6io::Actor> actors{a, b};
    settings.aim_fov = 150.0f;
    settings.aim_distance = 500.0f;
    settings.obstacle = true;
    const auto target = bf6io::select_aim_target(actors, matrix, {800, 600}, {400.0f, 300.0f}, {0.0f, 0.0f, 0.0f}, settings);
    CHECK(target.has_value());
    CHECK(target->index == 1);

    // obstacle: B covered -> no target (A outside FOV)
    b.visible = false;
    actors[1] = b;
    const auto blocked = bf6io::select_aim_target(actors, matrix, {800, 600}, {400.0f, 300.0f}, {0.0f, 0.0f, 0.0f}, settings);
    CHECK(!blocked.has_value());

    // team filter F1/F2/F3/F4
    bf6io::TeamFilter filter(1, false);
    CHECK(filter.accept(bf6io::Actor{0, 2, 0, {}, {}, 0, std::nullopt}));
    filter.on_f1();
    CHECK(filter.excluded() == 2);
    filter.on_f1();
    CHECK(filter.excluded() == 1);
    filter.on_f2(bf6io::Actor{0, 3, 0, {}, {}, 0, std::nullopt});
    CHECK(filter.excluded() == 1);  // non-BR: no change
    filter.set_battle_royale(true);
    filter.on_f2(bf6io::Actor{0, 3, 0, {}, {}, 0, std::nullopt});
    CHECK(filter.excluded() == 3);
    filter.on_f3();
    CHECK(filter.excluded() == 0);
    filter.on_f4(bf6io::Actor{0, 4, 0, {}, {}, 0, std::nullopt}, 1);
    CHECK(filter.excluded() == 4);
    CHECK(!filter.accept(bf6io::Actor{0, 4, 0, {}, {}, 0, std::nullopt}));

    // smoothing: speed 2 halves the delta
    const auto delta = bf6io::smooth_aim_delta({10.0f, 20.0f}, {0.0f, 0.0f}, 2.0f);
    CHECK(std::fabs(delta.x - 5.0f) < 0.01f);
    CHECK(std::fabs(delta.y - 10.0f) < 0.01f);
    const auto instant = bf6io::smooth_aim_delta({10.0f, 20.0f}, {0.0f, 0.0f}, 0.0f);
    CHECK(std::fabs(instant.x - 10.0f) < 0.01f);

    std::cout << "bf6io_core_tests: OK\n";
    return 0;
}
