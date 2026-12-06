#include <cstdint>
#include <cstring>
#include <iostream>

#include "bf6io/inject/payload.hpp"

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            std::cerr << "FAIL line " << __LINE__ << ": " #expr << "\n";            \
            return 1;                                                               \
        }                                                                           \
    } while (0)

int main() {
    using namespace bf6io::inject;

    constexpr std::uint64_t payload_va = 0x100000;
    constexpr std::uint64_t hook_va = 0x200000;
    constexpr std::uint64_t counter_va = 0x300000;
    constexpr std::uint64_t record_va = 0x400000;

    const auto payload = build_payload(payload_va, hook_va, counter_va, record_va, 7);
    CHECK(payload.size() == kPayloadSize);
    CHECK(payload[0] == 0x0f && payload[1] == 0x11 && payload[2] == 0x8b);
    CHECK(payload[kTeamImm] == 7);

    std::int32_t counter_load = 0;
    std::memcpy(&counter_load, payload.data() + kCounterLoadDisp, sizeof(counter_load));
    CHECK(counter_load == static_cast<std::int32_t>(counter_va - (payload_va + 0x10)));

    std::uint64_t record = 0;
    std::memcpy(&record, payload.data() + kRecordBufferImm, sizeof(record));
    CHECK(record == record_va);

    std::int32_t counter_store = 0;
    std::memcpy(&counter_store, payload.data() + kCounterStoreDisp, sizeof(counter_store));
    CHECK(counter_store == static_cast<std::int32_t>(counter_va - (payload_va + 0x80)));

    std::int32_t jump_back = 0;
    std::memcpy(&jump_back, payload.data() + kJmpDisp, sizeof(jump_back));
    CHECK(jump_back == static_cast<std::int32_t>((hook_va + kHookSize) - (payload_va + kPayloadSize)));

    const auto hook = build_hook(hook_va, payload_va);
    CHECK(hook[0] == 0xE9);
    CHECK(hook[5] == 0x90 && hook[6] == 0x90);
    std::int32_t relative = 0;
    std::memcpy(&relative, hook.data() + 1, sizeof(relative));
    CHECK(relative == static_cast<std::int32_t>(payload_va - (hook_va + 5)));

    auto patched = payload;
    set_excluded_team(patched, 3);
    CHECK(patched[kTeamImm] == 3);

    std::cout << "bf6io_payload_tests: OK\n";
    return 0;
}
