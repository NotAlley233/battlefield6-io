#define NOMINMAX
#include "bf6io/app/ltq_backend.hpp"

#include <algorithm>
#include <vector>

#include "bf6io/driver/ltq_driver.hpp"

namespace bf6io::app {
namespace {
constexpr std::size_t kChunk = 0x100000;
}

LtqBackend::LtqBackend(driver::LtqDriver& driver, DWORD pid, std::uint64_t module_base)
    : driver_(driver), pid_(pid), base_(module_base) {}

bool LtqBackend::read(std::uint64_t address, void* buffer, std::size_t size) {
    auto* out = static_cast<std::uint8_t*>(buffer);
    std::size_t done = 0;
    while (done < size) {
        const std::size_t chunk = std::min(kChunk, size - done);
        std::wstring error;
        if (!driver_.read(pid_, address + done, out + done, chunk, error)) {
            return false;
        }
        done += chunk;
    }
    return true;
}

bool LtqBackend::write(std::uint64_t address, const void* buffer, std::size_t size) {
    const auto* in = static_cast<const std::uint8_t*>(buffer);
    std::size_t done = 0;
    while (done < size) {
        const std::size_t chunk = std::min(kChunk, size - done);
        std::wstring error;
        if (!driver_.write(pid_, address + done, in + done, chunk, error)) {
            return false;
        }
        done += chunk;
    }
    return true;
}

std::uint64_t LtqBackend::module_base() const {
    return base_;
}

bool LtqBackend::alive() const {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid_);
    if (!process) {
        // 受保护进程可能拒绝 OpenProcess；不要因此停止驱动读取。
        return true;
    }
    DWORD exit_code = 0;
    const bool alive = GetExitCodeProcess(process, &exit_code) && exit_code == STILL_ACTIVE;
    CloseHandle(process);
    return alive;
}

}  // namespace bf6io::app
