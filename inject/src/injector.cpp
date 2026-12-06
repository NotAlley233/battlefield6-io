#include "bf6io/inject/injector.hpp"

#include <array>
#include <cstring>
#include <vector>

#include "bf6io/inject/payload.hpp"
#include "bf6io/offsets.hpp"
#include "bf6io/records.hpp"

namespace bf6io::inject {

Injector::Injector(driver::LtqDriver& driver, DWORD pid, std::uint64_t module_base)
    : driver_(driver), pid_(pid), base_(module_base) {
    payload_va_ = base_ + offsets::kPayloadRva;
    hook_va_ = base_ + offsets::kHookRva;
    counter_va_ = base_ + offsets::kRecordCounterRva;
    record_va_ = base_ + offsets::kRecordBufferRva;
}

bool Injector::read(std::uint64_t address, void* buffer, std::size_t size, std::wstring& error) const {
    return driver_.read(pid_, address, buffer, size, error);
}

bool Injector::write(std::uint64_t address, const void* buffer, std::size_t size, std::wstring& error) const {
    return driver_.write(pid_, address, buffer, size, error);
}

bool Injector::install(std::uint8_t excluded_team, std::wstring& error) {
    if (installed_) {
        error = L"采集桩已经安装";
        return false;
    }

    std::array<std::uint8_t, kHookSize> original{};
    if (!read(hook_va_, original.data(), original.size(), error)) {
        return false;
    }
    if (std::memcmp(original.data(), offsets::kOriginalHookBytes, original.size()) != 0) {
        error = L"Hook 点原始字节不匹配，游戏版本可能已更新";
        return false;
    }

    const auto payload = build_payload(payload_va_, hook_va_, counter_va_, record_va_, excluded_team);
    if (!write(payload_va_, payload.data(), payload.size(), error)) {
        return false;
    }

    std::array<std::uint8_t, kPayloadSize> verify_payload{};
    if (!read(payload_va_, verify_payload.data(), verify_payload.size(), error) ||
        verify_payload != payload) {
        error = L"采集桩写入后回读不匹配";
        return false;
    }

    std::vector<std::uint8_t> zero(kRecordWriterCapacity * sizeof(EntityRecord), 0);
    const std::uint32_t zero_counter = 0;
    if (!write(counter_va_, &zero_counter, sizeof(zero_counter), error) ||
        !write(record_va_, zero.data(), zero.size(), error)) {
        error = L"记录环初始化失败";
        return false;
    }

    const auto hook = build_hook(hook_va_, payload_va_);
    if (!write(hook_va_, hook.data(), hook.size(), error)) {
        return false;
    }

    std::array<std::uint8_t, kHookSize> verify_hook{};
    if (!read(hook_va_, verify_hook.data(), verify_hook.size(), error) || verify_hook != hook) {
        error = L"Hook 写入后回读不匹配";
        return false;
    }

    installed_ = true;
    return true;
}

bool Injector::uninstall(std::wstring& error) {
    if (!installed_) {
        error = L"采集桩未安装";
        return false;
    }

    if (!write(hook_va_, offsets::kOriginalHookBytes, kHookSize, error)) {
        return false;
    }

    std::array<std::uint8_t, kHookSize> verify{};
    if (!read(hook_va_, verify.data(), verify.size(), error) ||
        std::memcmp(verify.data(), offsets::kOriginalHookBytes, verify.size()) != 0) {
        error = L"Hook 恢复后回读不匹配";
        return false;
    }

    installed_ = false;
    return true;
}

bool Injector::set_excluded_team(std::uint8_t excluded_team, std::wstring& error) {
    if (!installed_) {
        error = L"采集桩未安装";
        return false;
    }

    const std::uint64_t address = payload_va_ + kTeamImm;
    if (!write(address, &excluded_team, sizeof(excluded_team), error)) {
        return false;
    }

    std::uint8_t verify = 0;
    if (!read(address, &verify, sizeof(verify), error) || verify != excluded_team) {
        error = L"阵营立即数回读不匹配";
        return false;
    }
    return true;
}

bool Injector::verify(std::wstring& error) const {
    std::array<std::uint8_t, kHookSize> hook{};
    if (!read(hook_va_, hook.data(), hook.size(), error)) {
        return false;
    }
    if (hook[0] != 0xE9) {
        error = L"Hook 点不是 E9 跳转";
        return false;
    }
    return true;
}

}  // namespace bf6io::inject
