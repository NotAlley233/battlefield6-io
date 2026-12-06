#pragma once

#include <string>

#include "bf6io/app/app_state.hpp"

namespace bf6io::app {

void load_settings(AppSettings& settings, const std::wstring& path);
void save_settings(const AppSettings& settings, const std::wstring& path);

}  // namespace bf6io::app
