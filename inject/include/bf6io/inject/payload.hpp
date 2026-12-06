#pragma once

#include <array>
#include <cstdint>

namespace bf6io::inject {

constexpr std::size_t kPayloadSize = 139;
constexpr std::size_t kHookSize = 7;

constexpr std::size_t kCounterLoadDisp = 0x0C;   // next RIP = +0x10
constexpr std::size_t kRecordBufferImm = 0x2A;     // movabs rax, imm64
constexpr std::size_t kTeamImm = 0x4E;             // cmp edx, imm8
constexpr std::size_t kCounterStoreDisp = 0x7C;    // next RIP = +0x80
constexpr std::size_t kJmpDisp = 0x87;             // next RIP = +0x8B

using Payload = std::array<std::uint8_t, kPayloadSize>;
using Hook = std::array<std::uint8_t, kHookSize>;

// 生成可重定位的采集桩：
//   payload_va   采集桩在游戏中的实际地址
//   hook_va      Hook 点地址（原始 7 字节指令处）
//   counter_va   记录计数器地址
//   record_va    记录缓冲区地址
//   excluded_team 采集端阵营过滤立即数
Payload build_payload(std::uint64_t payload_va, std::uint64_t hook_va, std::uint64_t counter_va,
                      std::uint64_t record_va, std::uint8_t excluded_team);

// E9 rel32 + 2x NOP
Hook build_hook(std::uint64_t hook_va, std::uint64_t payload_va);

// 只改采集桩里的阵营立即数。
void set_excluded_team(Payload& payload, std::uint8_t excluded_team);

}  // namespace bf6io::inject
