#define NOMINMAX
#include "bf6io/driver/ltq_driver.hpp"

#include <tlhelp32.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <vector>

#include "bf6io/ltq_ioctl.hpp"

namespace bf6io::driver {
namespace {

std::wstring format_error(DWORD code) {
    wchar_t* buffer = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
        reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::wstring message = length && buffer ? std::wstring(buffer, length) : L"unknown error";
    if (buffer) {
        LocalFree(buffer);
    }
    while (!message.empty() && (message.back() == L'\r' || message.back() == L'\n')) {
        message.pop_back();
    }
    return message + L" (" + std::to_wstring(code) + L")";
}

constexpr std::size_t kMaxTransfer = 0x100000;

std::wstring hex_preview(const std::vector<std::uint8_t>& data, std::size_t count) {
    std::wstringstream stream;
    stream << std::hex << std::setfill(L'0');
    const std::size_t limit = std::min(count, data.size());
    for (std::size_t i = 0; i < limit; ++i) {
        if (i != 0) {
            stream << L' ';
        }
        stream << std::setw(2) << static_cast<unsigned>(data[i]);
    }
    return stream.str();
}

}  // namespace

std::optional<ProcessInfo> find_process(const std::wstring& exe_name) {
    ProcessInfo info{};

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, exe_name.c_str()) == 0) {
                info.pid = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    if (info.pid == 0) {
        return std::nullopt;
    }

    HANDLE modules = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, info.pid);
    if (modules == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    MODULEENTRY32W module{};
    module.dwSize = sizeof(module);
    if (Module32FirstW(modules, &module)) {
        do {
            if (_wcsicmp(module.szModule, exe_name.c_str()) == 0) {
                info.base = reinterpret_cast<std::uint64_t>(module.modBaseAddr);
                break;
            }
        } while (Module32NextW(modules, &module));
    }
    CloseHandle(modules);

    if (info.base == 0) {
        return std::nullopt;
    }
    return info;
}

LtqDriver::~LtqDriver() {
    close();
    if (owns_service_) {
        unload_service();
    }
}

void LtqDriver::close() {
    if (device_) {
        CloseHandle(device_);
        device_ = nullptr;
    }
}

bool LtqDriver::open_device(std::wstring& error) {
    close();
    device_ = CreateFileW(L"\\\\.\\LtqDevice", GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                          FILE_ATTRIBUTE_NORMAL, nullptr);
    if (device_ == INVALID_HANDLE_VALUE) {
        device_ = nullptr;
        error = L"打开 \\\\.\\LtqDevice 失败: " + format_error(GetLastError());
        return false;
    }
    return true;
}

bool LtqDriver::load_service(const std::filesystem::path& sys_path, std::wstring& error) {
    if (!std::filesystem::exists(sys_path)) {
        error = L"驱动文件不存在: " + sys_path.wstring();
        return false;
    }

    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!scm) {
        error = L"打开服务管理器失败（需要管理员权限）: " + format_error(GetLastError());
        return false;
    }

    const BOOL copied = CopyFileW(sys_path.c_str(), driver_path_.c_str(), FALSE);
    if (!copied) {
        const DWORD copy_error = GetLastError();
        if (!std::filesystem::exists(driver_path_)) {
            error = L"复制驱动失败: " + format_error(copy_error);
            CloseServiceHandle(scm);
            return false;
        }
    }

    SC_HANDLE service = CreateServiceW(
        scm, service_name_.c_str(), service_name_.c_str(), SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER,
        SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, driver_path_.c_str(), nullptr, nullptr, nullptr, nullptr, nullptr);
    if (!service) {
        const DWORD create_error = GetLastError();
        if (create_error == ERROR_SERVICE_EXISTS) {
            service = OpenServiceW(scm, service_name_.c_str(), SERVICE_ALL_ACCESS);
        }
        if (!service) {
            error = L"创建/打开驱动服务失败: " + format_error(create_error);
            CloseServiceHandle(scm);
            return false;
        }
    }

    if (!StartServiceW(service, 0, nullptr)) {
        const DWORD start_error = GetLastError();
        if (start_error != ERROR_SERVICE_ALREADY_RUNNING) {
            error = L"启动驱动服务失败: " + format_error(start_error);
            DeleteService(service);
            CloseServiceHandle(service);
            CloseServiceHandle(scm);
            DeleteFileW(driver_path_.c_str());
            return false;
        }
    }

    CloseServiceHandle(service);
    CloseServiceHandle(scm);
    owns_service_ = true;
    return true;
}

void LtqDriver::unload_service() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm) {
        SC_HANDLE service = OpenServiceW(scm, service_name_.c_str(), SERVICE_STOP | DELETE | SERVICE_QUERY_STATUS);
        if (service) {
            SERVICE_STATUS status{};
            ControlService(service, SERVICE_CONTROL_STOP, &status);
            DeleteService(service);
            CloseServiceHandle(service);
        }
        CloseServiceHandle(scm);
    }
    DeleteFileW(driver_path_.c_str());
    owns_service_ = false;
}

bool LtqDriver::ensure_loaded(const std::filesystem::path& sys_path, std::wstring& error) {
    // 0x2244C0 init 请求布局尚未确认。样本发送 0x38 字节零缓冲区，但驱动
    // 的 init 处理函数会把 +0x00/+0x08/+0x10/+0x20 当作 C 字符串指针解引用；
    // 全零请求会在内核里产生空指针读，测试机已出现 0x3B。
    // 默认不发送 init；只在隔离 VM 中用填好字符串指针的请求验证后再启用。
    if (open_device(error)) {
        return true;
    }

    if (!load_service(sys_path, error)) {
        return false;
    }

    if (!open_device(error)) {
        unload_service();
        return false;
    }
    return true;
}

bool LtqDriver::initialize(std::wstring& error) {
    if (!device_) {
        error = L"驱动未打开";
        return false;
    }

    std::array<std::uint8_t, 0x38> request{};
    DWORD bytes = 0;
    if (!DeviceIoControl(device_, ltq::kIoctlInit, request.data(), static_cast<DWORD>(request.size()), nullptr, 0,
                         &bytes, nullptr)) {
        error = L"DeviceIoControl(init) 失败: " + format_error(GetLastError());
        return false;
    }
    return true;
}

bool LtqDriver::read(DWORD pid, std::uint64_t address, void* buffer, std::size_t size, std::wstring& error) {
    if (!device_) {
        error = L"驱动未打开";
        return false;
    }
    if (size == 0 || size > kMaxTransfer) {
        error = L"读大小非法";
        return false;
    }

    ltq::Request request{};
    request.pid = pid;
    request.address = address;
    request.size = size;
    request.buffer = reinterpret_cast<std::uint64_t>(buffer);

    DWORD bytes = 0;
    if (!DeviceIoControl(device_, ltq::kIoctlRead, &request, sizeof(request), &request, sizeof(request), &bytes,
                         nullptr)) {
        error = L"DeviceIoControl(read) 失败: " + format_error(GetLastError());
        return false;
    }
    last_transfer_bytes_ = bytes;
    return true;
}

bool LtqDriver::write(DWORD pid, std::uint64_t address, const void* buffer, std::size_t size, std::wstring& error) {
    if (!device_) {
        error = L"驱动未打开";
        return false;
    }
    if (size == 0 || size > kMaxTransfer) {
        error = L"写大小非法";
        return false;
    }

    ltq::Request request{};
    request.pid = pid;
    request.address = address;
    request.size = size;
    request.buffer = reinterpret_cast<std::uint64_t>(buffer);

    DWORD bytes = 0;
    if (!DeviceIoControl(device_, ltq::kIoctlWrite, &request, sizeof(request), &request, sizeof(request), &bytes,
                         nullptr)) {
        error = L"DeviceIoControl(write) 失败: " + format_error(GetLastError());
        return false;
    }
    return true;
}

bool LtqDriver::self_test(std::wstring& error) {
    std::vector<std::uint8_t> source(0x100);
    for (std::size_t i = 0; i < source.size(); ++i) {
        source[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xFFu);
    }

    std::vector<std::uint8_t> readback(source.size(), 0);
    if (!read(GetCurrentProcessId(), reinterpret_cast<std::uint64_t>(source.data()), readback.data(), readback.size(),
              error)) {
        return false;
    }
    if (readback != source) {
        std::size_t offset = static_cast<std::size_t>(-1);
        for (std::size_t i = 0; i + 8 <= readback.size(); ++i) {
            if (std::memcmp(readback.data() + i, source.data(), 8) == 0) {
                offset = i;
                break;
            }
        }
        error = L"驱动读回内容不匹配 (bytes=" + std::to_wstring(last_transfer_bytes_) + L", source_offset=" +
                (offset == static_cast<std::size_t>(-1) ? L"not-found" : std::to_wstring(offset)) + L")\n" +
                L"source:   " + hex_preview(source, 128) + L"\n" + L"readback: " + hex_preview(readback, 128);
        return false;
    }

    std::vector<std::uint8_t> target(source.size(), 0);
    if (!write(GetCurrentProcessId(), reinterpret_cast<std::uint64_t>(target.data()), source.data(), source.size(),
               error)) {
        return false;
    }

    std::vector<std::uint8_t> written(target.size(), 0);
    if (!read(GetCurrentProcessId(), reinterpret_cast<std::uint64_t>(target.data()), written.data(), written.size(),
              error)) {
        return false;
    }
    if (written != source) {
        error = L"驱动写入后回读不匹配";
        return false;
    }

    return true;
}

}  // namespace bf6io::driver
