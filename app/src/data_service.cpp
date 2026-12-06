#define NOMINMAX
#include "bf6io/app/data_service.hpp"

#include <algorithm>
#include <utility>

#include "bf6io/app/ltq_backend.hpp"
#include "bf6io/driver/ltq_driver.hpp"

namespace bf6io::app {
namespace {
constexpr std::size_t kMaxActors = 32;
constexpr auto kInterval = std::chrono::milliseconds(100);
}  // namespace

DataService::DataService(driver::LtqDriver& driver, std::wstring process_name)
    : driver_(driver), process_name_(std::move(process_name)) {
    thread_ = std::jthread([this](std::stop_token token) { run(token); });
}

DataService::~DataService() {
    thread_.request_stop();
}

bool DataService::attach(std::wstring& error) {
    const auto process = driver::find_process(process_name_);
    if (!process) {
        error = L"找不到进程 " + process_name_ + L"（请先启动游戏）";
        return false;
    }

    pid_ = process->pid;
    base_ = process->base;
    attached_ = true;

    Snapshot snapshot;
    snapshot.attached = true;
    snapshot.pid = process->pid;
    snapshot.base = process->base;
    snapshot.status = L"已附加，等待采样";
    snapshot.updated = std::chrono::steady_clock::now();

    {
        std::lock_guard lock(mutex_);
        snapshot_ = std::move(snapshot);
    }

    return true;
}

void DataService::detach() {
    attached_ = false;
    pid_ = 0;
    base_ = 0;

    std::lock_guard lock(mutex_);
    snapshot_ = {};
    snapshot_.status = L"已断开";
}

Snapshot DataService::snapshot() const {
    std::lock_guard lock(mutex_);
    return snapshot_;
}

void DataService::run(std::stop_token token) {
    unsigned failures = 0;

    while (!token.stop_requested()) {
        if (!attached_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        const DWORD pid = pid_;
        const std::uint64_t base = base_;
        if (pid == 0 || base == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        LtqBackend backend(driver_, pid, base);
        if (!backend.alive()) {
            attached_ = false;
            Snapshot snapshot;
            snapshot.status = L"目标进程已退出";
            snapshot.updated = std::chrono::steady_clock::now();
            {
                std::lock_guard lock(mutex_);
                snapshot_ = std::move(snapshot);
            }
            continue;
        }

        GameReader reader(backend, base);
        Snapshot next;
        next.attached = true;
        next.injected = injected_;
        next.pid = pid;
        next.base = base;

        if (!reader.read_matrix(next.matrix)) {
            ++failures;
            next.status = failures >= 5 ? L"矩阵读取连续失败" : L"矩阵读取失败，重试中";
            next.updated = std::chrono::steady_clock::now();
            {
                std::lock_guard lock(mutex_);
                snapshot_ = std::move(next);
            }
            std::this_thread::sleep_for(kInterval);
            continue;
        }

        std::vector<EntityRecord> records;
        if (!reader.read_records_bulk(records)) {
            ++failures;
            next.status = failures >= 5 ? L"记录环读取连续失败" : L"记录环读取失败，重试中";
            next.updated = std::chrono::steady_clock::now();
            {
                std::lock_guard lock(mutex_);
                snapshot_ = std::move(next);
            }
            std::this_thread::sleep_for(kInterval);
            continue;
        }

        const std::size_t limit = std::min(records.size(), kMaxActors);
        next.actors.reserve(limit);
        for (std::size_t i = 0; i < limit; ++i) {
            Actor actor;
            if (reader.read_record_actor(records[i], actor)) {
                next.actors.push_back(actor);
            }
        }

        failures = 0;
        next.status = L"实体 " + std::to_wstring(next.actors.size()) + L" / 记录 " +
                      std::to_wstring(records.size());
        next.updated = std::chrono::steady_clock::now();
        {
            std::lock_guard lock(mutex_);
            snapshot_ = std::move(next);
        }

        std::this_thread::sleep_for(kInterval);
    }
}

}  // namespace bf6io::app
