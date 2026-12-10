#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <shellapi.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "bf6io/app/app_state.hpp"
#include "bf6io/app/data_service.hpp"
#include "bf6io/app/overlay.hpp"
#include "bf6io/app/settings_store.hpp"
#include "bf6io/driver/ltq_driver.hpp"

namespace {

std::filesystem::path executable_directory() {
    wchar_t path[32768]{};
    if (!GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)))) {
        return std::filesystem::current_path();
    }
    return std::filesystem::path(path).parent_path();
}

bool has_argument(const wchar_t* name) {
    int count = 0;
    auto** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) {
        return false;
    }
    bool found = false;
    for (int i = 1; i < count; ++i) {
        if (_wcsicmp(arguments[i], name) == 0) {
            found = true;
            break;
        }
    }
    LocalFree(arguments);
    return found;
}

std::wstring argument_value(const wchar_t* name) {
    int count = 0;
    auto** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) {
        return {};
    }
    std::wstring value;
    for (int i = 1; i + 1 < count; ++i) {
        if (_wcsicmp(arguments[i], name) == 0) {
            value = arguments[i + 1];
            break;
        }
    }
    LocalFree(arguments);
    return value;
}

std::string utf8(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr,
                                         nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

void write_log(const std::filesystem::path& path, const std::wstring& text) {
    std::ofstream out(path, std::ios::trunc | std::ios::binary);
    if (out) {
        out << utf8(text);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    const auto directory = executable_directory();
    const auto settings_path = (directory / L"bf6io.ini").wstring();

    bf6io::app::AppSettings settings;
    bf6io::app::load_settings(settings, settings_path);

    auto driver_path = directory / L"LtqDrv.sys";
    if (!std::filesystem::exists(driver_path)) {
        driver_path = directory / L"driver" / L"LtqDrv.sys";
    }
    const std::wstring selected_driver = argument_value(L"--driver");
    if (!selected_driver.empty()) {
        driver_path = selected_driver;
    }

    const std::wstring self_test_log_arg = argument_value(L"--self-test-log");
    std::filesystem::path self_test_log;
    if (!self_test_log_arg.empty()) {
        self_test_log = self_test_log_arg;
        if (self_test_log.is_relative()) {
            self_test_log = directory / self_test_log;
        }
    }
    const bool self_test = has_argument(L"--self-test") || !self_test_log.empty();

    bf6io::driver::LtqDriver driver;
    std::wstring error;
    if (!driver.ensure_loaded(driver_path, error)) {
        if (!self_test_log.empty()) {
            write_log(self_test_log, L"FAIL\n" + error + L"\n");
            return 1;
        }
        MessageBoxW(nullptr, error.c_str(), L"BF6-IO Rebuild - 驱动加载失败", MB_ICONERROR | MB_OK);
        return 1;
    }

    if (self_test) {
        const bool ok = driver.self_test(error);
        if (!self_test_log.empty()) {
            write_log(self_test_log, ok ? L"OK\n" : (L"FAIL\n" + error + L"\n"));
            return ok ? 0 : 1;
        }
        MessageBoxW(nullptr, ok ? L"驱动读写自测通过" : error.c_str(), L"BF6-IO Rebuild - Self Test",
                    (ok ? MB_ICONINFORMATION : MB_ICONERROR) | MB_OK);
        return ok ? 0 : 1;
    }

    bf6io::app::DataService data(driver, L"bf6.exe");

    bf6io::app::AppState state;
    state.settings = settings;
    state.data = &data;
    state.driver = &driver;

    bf6io::app::Overlay overlay(instance, state);
    if (!overlay.initialize(error)) {
        MessageBoxW(nullptr, error.c_str(), L"BF6-IO Rebuild - Overlay 初始化失败", MB_ICONERROR | MB_OK);
        return 1;
    }

    overlay.run();
    bf6io::app::save_settings(state.settings, settings_path);
    overlay.shutdown();
    return 0;
}
