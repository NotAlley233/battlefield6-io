#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "bf6io/driver/ltq_driver.hpp"

namespace bf6io::inject {

class Injector {
public:
    Injector(driver::LtqDriver& driver, DWORD pid, std::uint64_t module_base);

    bool install(std::uint8_t excluded_team, std::wstring& error);
    bool uninstall(std::wstring& error);
    bool set_excluded_team(std::uint8_t excluded_team, std::wstring& error);
    bool verify(std::wstring& error) const;
    bool installed() const { return installed_; }

private:
    bool read(std::uint64_t address, void* buffer, std::size_t size, std::wstring& error) const;
    bool write(std::uint64_t address, const void* buffer, std::size_t size, std::wstring& error) const;

    driver::LtqDriver& driver_;
    DWORD pid_ = 0;
    std::uint64_t base_ = 0;
    std::uint64_t payload_va_ = 0;
    std::uint64_t hook_va_ = 0;
    std::uint64_t counter_va_ = 0;
    std::uint64_t record_va_ = 0;
    bool installed_ = false;
};

}  // namespace bf6io::inject
