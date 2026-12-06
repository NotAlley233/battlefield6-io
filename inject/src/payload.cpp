#include "bf6io/inject/payload.hpp"

#include <cstring>

namespace bf6io::inject {
namespace {

// 原始 139 字节采集桩模板（来自转储 embedded-code-4d69d6.bin）。
// 其中的 RIP 相对位移和 movabs 立即数在 build_payload 中重定位。
constexpr std::array<std::uint8_t, kPayloadSize> kTemplate = {
    0x0f, 0x11, 0x8b, 0xa0, 0x13, 0x00, 0x00, 0x41, 0x54, 0x4c, 0x8b, 0x25, 0x88, 0x91,
    0x22, 0xfe, 0x49, 0x83, 0xc4, 0x01, 0x49, 0x81, 0xfc, 0xa0, 0x00, 0x00, 0x00, 0x7c,
    0x0a, 0x49, 0xbc, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x48, 0xb8,
    0x08, 0x00, 0xd8, 0x49, 0x01, 0x00, 0x00, 0x00, 0x52, 0x41, 0x53, 0x4d, 0x8b, 0xdc,
    0x48, 0xba, 0x1c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4c, 0x0f, 0xaf, 0xe2,
    0x8b, 0x93, 0x38, 0x01, 0x00, 0x00, 0x83, 0xfa, 0x01, 0x74, 0x2f, 0x42, 0x89, 0x14,
    0x20, 0x48, 0x8b, 0x93, 0x50, 0x14, 0x00, 0x00, 0x4a, 0x89, 0x54, 0x20, 0x04, 0x48,
    0x8b, 0x93, 0x00, 0x01, 0x00, 0x00, 0x4a, 0x89, 0x54, 0x20, 0x0c, 0x48, 0x8b, 0x93,
    0xd0, 0x14, 0x00, 0x00, 0x4a, 0x89, 0x54, 0x20, 0x14, 0x4c, 0x89, 0x1d, 0xdd, 0x18,
    0x65, 0x00, 0x58, 0x5a, 0x41, 0x5c, 0x41, 0x5b, 0xe9, 0x18, 0x60, 0xd1, 0xfb,
};

static_assert(kTemplate.size() == kPayloadSize, "payload template size");

void put_i32(Payload& payload, std::size_t offset, std::int32_t value) {
    std::memcpy(payload.data() + offset, &value, sizeof(value));
}

void put_u64(Payload& payload, std::size_t offset, std::uint64_t value) {
    std::memcpy(payload.data() + offset, &value, sizeof(value));
}

}  // namespace

Payload build_payload(std::uint64_t payload_va, std::uint64_t hook_va, std::uint64_t counter_va,
                      std::uint64_t record_va, std::uint8_t excluded_team) {
    Payload payload = kTemplate;

    // mov r12, [rip+disp] -> counter
    const auto counter_load = static_cast<std::int32_t>(counter_va - (payload_va + 0x10));
    put_i32(payload, kCounterLoadDisp, counter_load);

    // movabs rax, record_buffer
    put_u64(payload, kRecordBufferImm, record_va);

    // cmp edx, imm8
    payload[kTeamImm] = excluded_team;

    // mov [rip+disp], r11 -> counter
    const auto counter_store = static_cast<std::int32_t>(counter_va - (payload_va + 0x80));
    put_i32(payload, kCounterStoreDisp, counter_store);

    // jmp rel32 -> hook + 7
    const auto jump_back = static_cast<std::int32_t>((hook_va + kHookSize) - (payload_va + kPayloadSize));
    put_i32(payload, kJmpDisp, jump_back);

    return payload;
}

Hook build_hook(std::uint64_t hook_va, std::uint64_t payload_va) {
    Hook hook{};
    hook[0] = 0xE9;
    const auto relative = static_cast<std::int32_t>(payload_va - (hook_va + 5));
    std::memcpy(hook.data() + 1, &relative, sizeof(relative));
    hook[5] = 0x90;
    hook[6] = 0x90;
    return hook;
}

void set_excluded_team(Payload& payload, std::uint8_t excluded_team) {
    payload[kTeamImm] = excluded_team;
}

}  // namespace bf6io::inject
