#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include "bf6io/app/app_state.hpp"
#include "bf6io/app/data_service.hpp"
#include "bf6io/features.hpp"
#include "bf6io/inject/injector.hpp"

namespace bf6io::app {

class Overlay {
public:
    Overlay(HINSTANCE instance, AppState& state);
    ~Overlay();

    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    bool initialize(std::wstring& error);
    int run();
    void shutdown();

private:
    bool create_window(std::wstring& error);
    bool create_graphics(std::wstring& error);
    void destroy_graphics();
    void resize_swapchain(int width, int height);

    bool ensure_attached(std::wstring& error);
    void update_window();
    void handle_hotkeys();
    void set_menu_open(bool open);
    void draw_menu();
    void draw_esp();
    void run_aim();
    void render();
    void sync_colors();
    void sync_team();

    std::optional<AimTarget> current_target(const Snapshot& snapshot, const Vec2& crosshair,
                                            const Vec3& camera) const;

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

    HINSTANCE instance_ = nullptr;
    AppState& state_;
    HWND hwnd_ = nullptr;
    HWND game_hwnd_ = nullptr;
    bool game_foreground_ = false;
    bool resize_pending_ = false;
    bool has_last_rect_ = false;
    RECT last_rect_{};
    int width_ = 0;
    int height_ = 0;
    bool imgui_ready_ = false;

    std::unique_ptr<inject::Injector> injector_;

    Microsoft::WRL::ComPtr<ID3D11Device> d3d_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> composition_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> target_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> visual_;
    HANDLE frame_waitable_ = nullptr;

    bool home_down_ = false;
    bool end_down_ = false;
    bool f1_down_ = false;
    bool f2_down_ = false;
    bool f3_down_ = false;
    bool f4_down_ = false;
    std::chrono::steady_clock::time_point last_aim_{};
};

}  // namespace bf6io::app
