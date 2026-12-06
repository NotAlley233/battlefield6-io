#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "bf6io/memory.hpp"
#include "bf6io/records.hpp"
#include "bf6io/types.hpp"

namespace bf6io {

struct Actor {
    std::uint64_t address = 0;
    std::uint32_t team = 0;
    float health = 0.0f;
    Vec3 position{};
    std::array<Vec3, 11> bones{};
    std::size_t bone_count = 0;
    // 三态：nullopt = 读取失败/未知；true = 可见；false = 遮挡。
    std::optional<bool> visible;
};

class GameReader {
public:
    GameReader(MemoryBackend& memory, std::uint64_t module_base);

    bool read_matrix(Mat4& out) const;

    // 直接读取已知实体地址（原生链表或记录中的组件指针）。
    bool read_actor(std::uint64_t entity, Actor& out) const;

    // 读取 BF6-IO 采集桩维护的记录环。
    bool read_records(std::vector<EntityRecord>& out) const;

    // 一次读取整段记录环（减少驱动 IOCTL 次数）。
    bool read_records_bulk(std::vector<EntityRecord>& out) const;

    // 从一条记录还原 Actor；位置取骨骼数组第 0 项。
    bool read_record_actor(const EntityRecord& record, Actor& out) const;

private:
    bool read_bones(std::uint64_t bone_component, Actor& out) const;

    MemoryBackend& memory_;
    std::uint64_t base_ = 0;
};

}  // namespace bf6io
