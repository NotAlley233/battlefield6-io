#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace bf6io::driver {

struct ProcessInfo {
    DWORD pid = 0;
    std::uint64_t base = 0;
};

std::optional<ProcessInfo> find_process(const std::wstring& exe_name);

class LtqDriver {
public:
    LtqDriver() = default;
    ~LtqDriver();

    LtqDriver(const LtqDriver&) = delete;
    LtqDriver& operator=(const LtqDriver&) = delete;

    // 先尝试打开已有 \\.\LtqDevice；失败则复制并加载 LtqDrv.sys。
    bool ensure_loaded(const std::filesystem::path& sys_path, std::wstring& error);

    bool read(DWORD pid, std::uint64_t address, void* buffer, std::size_t size, std::wstring& error);
    bool write(DWORD pid, std::uint64_t address, const void* buffer, std::size_t size, std::wstring& error);

    // IOCTL 0x2244C0：样本在打开设备后先发送 0x38 字节零缓冲区。
    bool initialize(std::wstring& error);

    // 读/写当前进程的已知缓冲区，验证 IOCTL 布局。
    bool self_test(std::wstring& error);

    bool ready() const { return device_ != nullptr; }
    DWORD last_transfer_bytes() const { return last_transfer_bytes_; }
    void close();

private:
    bool open_device(std::wstring& error);
    bool load_service(const std::filesystem::path& sys_path, std::wstring& error);
    void unload_service();

    HANDLE device_ = nullptr;
    DWORD last_transfer_bytes_ = 0;
    bool owns_service_ = false;
    std::wstring service_name_ = L"Bf6IoRebuild";
    std::wstring driver_path_ = L"C:\\Windows\\System32\\drivers\\Bf6IoRebuild.sys";
};

}  // namespace bf6io::driver
