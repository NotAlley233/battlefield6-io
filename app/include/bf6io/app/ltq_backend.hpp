#pragma once

#include <windows.h>

#include <cstdint>

#include "bf6io/memory.hpp"

namespace bf6io::driver {
class LtqDriver;
}

namespace bf6io::app {

class LtqBackend : public MemoryBackend {
public:
    LtqBackend(driver::LtqDriver& driver, DWORD pid, std::uint64_t module_base);

    bool read(std::uint64_t address, void* buffer, std::size_t size) override;
    bool write(std::uint64_t address, const void* buffer, std::size_t size) override;
    std::uint64_t module_base() const override;
    bool alive() const override;

private:
    driver::LtqDriver& driver_;
    DWORD pid_ = 0;
    std::uint64_t base_ = 0;
};

}  // namespace bf6io::app
