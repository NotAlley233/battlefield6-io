#pragma once

#include <cstdint>

namespace bf6io::offsets {

// 全部为 BF6-IO 静态恢复值，绑定 Steam build 26763170。
// B = 实际模块基址，E = 实体地址；游戏更新后必须重新核对。

constexpr std::uint64_t kRenderRootRva = 0xA24C430;
constexpr std::uint64_t kRenderViewOffset = 0x60;
constexpr std::uint64_t kViewProjectionOffset = 0x480;

constexpr std::uint64_t kEntityPosition = 0x13A0;
constexpr std::uint64_t kEntityTeam = 0x138;

constexpr std::uint64_t kEntityHealthComponent = 0x100;
constexpr std::uint64_t kHealthOffset = 0x40;

constexpr std::uint64_t kEntityBoneComponent = 0x1450;
constexpr std::uint64_t kBoneArrayOffset = 0x38;
constexpr std::uint64_t kBoneStride = 0x50;
constexpr std::uint64_t kBoneTranslation = 0x30;

constexpr std::uint64_t kEntityVisibilityComponent = 0x14D0;
constexpr std::uint64_t kVisibilityOffset = 0x40;

constexpr std::uint64_t kRecordCounterRva = 0xA5B4000;
constexpr std::uint64_t kRecordBufferRva = 0xA5B4008;

constexpr std::uint64_t kHookRva = 0x56DDDBB;
constexpr std::uint64_t kPayloadRva = 0x72C1978;
constexpr std::uint64_t kPayloadSize = 139;

constexpr std::uint8_t kOriginalHookBytes[7] = {0x0f, 0x11, 0x8b, 0xa0, 0x13, 0x00, 0x00};

}  // namespace bf6io::offsets
