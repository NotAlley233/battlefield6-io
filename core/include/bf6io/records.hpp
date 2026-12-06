#pragma once

#include <cstdint>

namespace bf6io {

// 采集桩记录：步长 0x1C，字段未对齐。
#pragma pack(push, 1)
struct EntityRecord {
    std::uint32_t team;                 // +0x00
    std::uint64_t bone_component;       // +0x04
    std::uint64_t health_component;     // +0x0C
    std::uint64_t visibility_component; // +0x14
};
#pragma pack(pop)

static_assert(sizeof(EntityRecord) == 0x1C, "BF6-IO record layout must stay 0x1C");

constexpr std::uint32_t kRecordWriterCapacity = 160;
constexpr std::uint32_t kRecordReadLimit = 150;

}  // namespace bf6io
