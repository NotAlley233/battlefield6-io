#pragma once

#include <string>

#include "bf6io/app/colors.hpp"
#include "bf6io/features.hpp"
#include "bf6io/settings.hpp"

namespace bf6io::driver {
class LtqDriver;
}

namespace bf6io::inject {
class Injector;
}

namespace bf6io::app {

struct AppSettings {
    Settings core;
    AppColors colors;
};

class DataService;

struct AppState {
    AppSettings settings;
    TeamFilter team_filter;
    DataService* data = nullptr;
    driver::LtqDriver* driver = nullptr;
    inject::Injector* injector = nullptr;
    bool menu_open = true;
    bool running = true;
    std::wstring status = L"等待 bf6.exe";
};

}  // namespace bf6io::app
