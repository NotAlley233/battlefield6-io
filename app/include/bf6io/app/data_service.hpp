#pragma once

#include <windows.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "bf6io/game_reader.hpp"
#include "bf6io/types.hpp"

namespace bf6io::driver {
class LtqDriver;
}

namespace bf6io::app {

struct Snapshot {
    bool attached = false;
    bool injected = false;
    DWORD pid = 0;
    std::uint64_t base = 0;
    Mat4 matrix{};
    std::vector<Actor> actors;
    std::wstring status;
    std::chrono::steady_clock::time_point updated{};
};

class DataService {
public:
    DataService(driver::LtqDriver& driver, std::wstring process_name);
    ~DataService();

    DataService(const DataService&) = delete;
    DataService& operator=(const DataService&) = delete;

    bool attach(std::wstring& error);
    void detach();

    bool attached() const { return attached_; }
    DWORD pid() const { return pid_; }
    std::uint64_t base() const { return base_; }

    Snapshot snapshot() const;
    void set_injected(bool injected) { injected_ = injected; }

private:
    void run(std::stop_token token);

    driver::LtqDriver& driver_;
    std::wstring process_name_;

    mutable std::mutex mutex_;
    Snapshot snapshot_;

    std::atomic<bool> attached_{false};
    std::atomic<bool> injected_{false};
    std::atomic<DWORD> pid_{0};
    std::atomic<std::uint64_t> base_{0};

    std::jthread thread_;
};

}  // namespace bf6io::app
