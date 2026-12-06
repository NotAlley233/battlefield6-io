#define NOMINMAX
#include "bf6io/app/overlay.hpp"

#include <d3d11.h>
#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include <imgui.h>
#include <backends/imgui_impl_dx11.h>
#include <backends/imgui_impl_win32.h>

#include "bf6io/app/colors.hpp"
#include "bf6io/app/settings_store.hpp"
#include "bf6io/driver/ltq_driver.hpp"
#include "bf6io/offsets.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace bf6io::app {
namespace {

constexpr wchar_t kClassName[] = L"Bf6IoRebuildOverlay";
constexpr wchar_t kWindowTitle[] = L"BF6-IO Rebuild";

void check(HRESULT result, const char* what) {
    if (FAILED(result)) {
        throw std::runtime_error(std::string(what) + " (HRESULT " + std::to_string(result) + ")");
    }
}

std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

std::string narrow(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr,
                                         nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

ImU32 to_imgui(std::uint32_t argb) {
    return IM_COL32((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, (argb >> 24) & 0xFF);
}

int key_from_index(int index) {
    switch (index) {
        case 1: return 1;
        case 2: return 2;
        case 3: return 16;
        default: return 0;
    }
}

int index_from_key(int key) {
    switch (key) {
        case 1: return 1;
        case 2: return 2;
        case 16: return 3;
        default: return 0;
    }
}

bool key_down(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

Vec3 scene_camera(const Snapshot& snapshot) {
    if (snapshot.actors.empty()) {
        return {};
    }
    Vec3 sum{};
    for (const Actor& actor : snapshot.actors) {
        sum = sum + actor.position;
    }
    return sum * (1.0f / static_cast<float>(snapshot.actors.size()));
}

int aim_vk(int setting) {
    switch (setting) {
        case 1: return VK_LBUTTON;
        case 2: return VK_RBUTTON;
        case 16: return VK_SHIFT;
        default: return 0;
    }
}

struct FindWindowData {
    DWORD pid = 0;
    HWND window = nullptr;
    LONG area = 0;
};

BOOL CALLBACK enum_window(HWND window, LPARAM param) {
    auto* data = reinterpret_cast<FindWindowData*>(param);
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != data->pid || !IsWindowVisible(window)) {
        return TRUE;
    }
    RECT rect{};
    if (!GetClientRect(window, &rect)) {
        return TRUE;
    }
    const LONG area = (rect.right - rect.left) * (rect.bottom - rect.top);
    if (area > data->area) {
        data->window = window;
        data->area = area;
    }
    return TRUE;
}

}  // namespace

Overlay::Overlay(HINSTANCE instance, AppState& state) : instance_(instance), state_(state) {}

Overlay::~Overlay() {
    shutdown();
}

bool Overlay::initialize(std::wstring& error) {
    state_.team_filter = TeamFilter(state_.settings.core.excluded_team, state_.settings.core.battle_royale);
    sync_colors();

    if (!create_window(error)) {
        return false;
    }
    if (!create_graphics(error)) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        return false;
    }

    std::wstring attach_error;
    if (!ensure_attached(attach_error)) {
        state_.status = attach_error;
    }

    set_menu_open(true);
    return true;
}

bool Overlay::create_window(std::wstring& error) {
    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = &Overlay::wnd_proc;
    window_class.hInstance = instance_;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.lpszClassName = kClassName;

    if (!RegisterClassExW(&window_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        error = L"注册 overlay 窗口类失败: " + std::to_wstring(GetLastError());
        return false;
    }

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW |
            WS_EX_NOREDIRECTIONBITMAP,
        kClassName, kWindowTitle, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance_, this);
    if (!hwnd_) {
        error = L"创建 overlay 窗口失败: " + std::to_wstring(GetLastError());
        return false;
    }

    SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd_);
    return true;
}

bool Overlay::create_graphics(std::wstring& error) {
    try {
        D3D_FEATURE_LEVEL level{};
        check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                D3D11_SDK_VERSION, &d3d_, &level, &context_),
              "D3D11CreateDevice");

        Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
        check(d3d_.As(&dxgi), "IDXGIDevice");
        Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
        check(dxgi->GetAdapter(&adapter), "GetAdapter");
        Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
        check(adapter->GetParent(IID_PPV_ARGS(&factory)), "GetParent");

        DXGI_SWAP_CHAIN_DESC1 description{};
        description.Width = 1;
        description.Height = 1;
        description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        description.SampleDesc.Count = 1;
        description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.BufferCount = 2;
        description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        description.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        description.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        check(factory->CreateSwapChainForComposition(d3d_.Get(), &description, nullptr, &swap_), "CreateSwapChain");

        Microsoft::WRL::ComPtr<IDXGISwapChain2> paced;
        check(swap_.As(&paced), "IDXGISwapChain2");
        check(paced->SetMaximumFrameLatency(1), "SetMaximumFrameLatency");
        frame_waitable_ = paced->GetFrameLatencyWaitableObject();

        check(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&composition_)), "DCompositionCreateDevice");
        check(composition_->CreateTargetForHwnd(hwnd_, TRUE, &target_), "CreateTargetForHwnd");
        check(composition_->CreateVisual(&visual_), "CreateVisual");
        check(visual_->SetContent(swap_.Get()), "SetContent");
        check(target_->SetRoot(visual_.Get()), "SetRoot");
        check(composition_->Commit(), "Commit");

        Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
        check(swap_->GetBuffer(0, IID_PPV_ARGS(&back_buffer)), "GetBuffer");
        check(d3d_->CreateRenderTargetView(back_buffer.Get(), nullptr, &rtv_), "CreateRenderTargetView");

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

        const char* fonts[] = {
            "C:\\Windows\\Fonts\\msyh.ttc",
            "C:\\Windows\\Fonts\\msyhbd.ttc",
            "C:\\Windows\\Fonts\\simhei.ttf",
        };
        bool font_loaded = false;
        for (const char* font : fonts) {
            if (GetFileAttributesA(font) != INVALID_FILE_ATTRIBUTES) {
                if (io.Fonts->AddFontFromFileTTF(font, 18.0f, nullptr, io.Fonts->GetGlyphRangesChineseFull())) {
                    font_loaded = true;
                    break;
                }
            }
        }
        if (!font_loaded) {
            io.Fonts->AddFontDefault();
        }

        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 6.0f;
        style.FrameRounding = 4.0f;
        style.Colors[ImGuiCol_WindowBg].w = 0.92f;

        check(ImGui_ImplWin32_Init(hwnd_), "ImGui_ImplWin32_Init");
        check(ImGui_ImplDX11_Init(d3d_.Get(), context_.Get()), "ImGui_ImplDX11_Init");
        imgui_ready_ = true;

        width_ = 1;
        height_ = 1;
        return true;
    } catch (const std::exception& exception) {
        error = widen(exception.what());
        destroy_graphics();
        return false;
    }
}

void Overlay::destroy_graphics() {
    if (imgui_ready_) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        imgui_ready_ = false;
    }
    if (frame_waitable_) {
        CloseHandle(frame_waitable_);
        frame_waitable_ = nullptr;
    }
    rtv_.Reset();
    visual_.Reset();
    target_.Reset();
    composition_.Reset();
    swap_.Reset();
    context_.Reset();
    d3d_.Reset();
}

void Overlay::resize_swapchain(int width, int height) {
    resize_pending_ = false;
    if (!swap_ || width <= 0 || height <= 0) {
        return;
    }
    if (width == width_ && height == height_ && rtv_) {
        return;
    }

    rtv_.Reset();
    if (FAILED(swap_->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, 0))) {
        return;
    }
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
    if (SUCCEEDED(swap_->GetBuffer(0, IID_PPV_ARGS(&back_buffer)))) {
        d3d_->CreateRenderTargetView(back_buffer.Get(), nullptr, &rtv_);
    }
    width_ = width;
    height_ = height;
}

bool Overlay::ensure_attached(std::wstring& error) {
    if (state_.data->attached() && injector_) {
        return true;
    }

    if (!state_.data->attach(error)) {
        return false;
    }

    injector_ = std::make_unique<inject::Injector>(*state_.driver, state_.data->pid(), state_.data->base());
    state_.injector = injector_.get();
    state_.status = L"已附加，等待记录环";
    return true;
}

void Overlay::sync_colors() {
    Settings& s = state_.settings.core;
    s.visible_box_color = to_argb(state_.settings.colors.visible_box);
    s.hidden_box_color = to_argb(state_.settings.colors.hidden_box);
    s.visible_bone_color = to_argb(state_.settings.colors.visible_bone);
    s.hidden_bone_color = to_argb(state_.settings.colors.hidden_bone);
    s.distance_color = to_argb(state_.settings.colors.distance);
}

void Overlay::sync_team() {
    Settings& s = state_.settings.core;
    s.excluded_team = state_.team_filter.excluded();

    if (injector_ && injector_->installed()) {
        std::wstring error;
        if (!injector_->set_excluded_team(static_cast<std::uint8_t>(s.excluded_team), error)) {
            state_.status = error;
        }
    }
    if (state_.data) {
        state_.data->set_injected(injector_ && injector_->installed());
    }
}

void Overlay::set_menu_open(bool open) {
    state_.menu_open = open;
    if (!hwnd_) {
        return;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (open) {
        style &= ~(static_cast<LONG_PTR>(WS_EX_TRANSPARENT) | WS_EX_NOACTIVATE);
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, style);
        EnableWindow(hwnd_, TRUE);
        ShowWindow(hwnd_, SW_SHOW);
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
    } else {
        style |= WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, style);
        EnableWindow(hwnd_, FALSE);
        if (game_hwnd_) {
            SetForegroundWindow(game_hwnd_);
        }
    }
}

void Overlay::update_window() {
    if (!state_.data) {
        return;
    }

    const Snapshot snapshot = state_.data->snapshot();
    if (snapshot.attached && snapshot.pid != 0) {
        FindWindowData data{snapshot.pid, nullptr, 0};
        EnumWindows(enum_window, reinterpret_cast<LPARAM>(&data));
        if (data.window) {
            game_hwnd_ = data.window;
            RECT client{};
            if (GetClientRect(game_hwnd_, &client)) {
                POINT top_left{0, 0};
                ClientToScreen(game_hwnd_, &top_left);
                const int width = client.right - client.left;
                const int height = client.bottom - client.top;
                if (width > 0 && height > 0) {
                    const RECT target{top_left.x, top_left.y, top_left.x + width, top_left.y + height};
                    const bool changed = !has_last_rect_ || target.left != last_rect_.left ||
                                         target.top != last_rect_.top || target.right != last_rect_.right ||
                                         target.bottom != last_rect_.bottom;
                    if (changed) {
                        SetWindowPos(hwnd_, HWND_TOPMOST, top_left.x, top_left.y, width, height,
                                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
                        last_rect_ = target;
                        has_last_rect_ = true;
                        resize_pending_ = true;
                    }
                }
            }
            const HWND foreground = GetForegroundWindow();
            game_foreground_ = (foreground == game_hwnd_ || foreground == hwnd_);
            return;
        }
    }

    game_hwnd_ = nullptr;
    game_foreground_ = false;

    if (width_ <= 1 || height_ <= 1) {
        SetWindowPos(hwnd_, HWND_TOPMOST, 100, 100, 900, 700, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        last_rect_ = RECT{100, 100, 1000, 800};
        has_last_rect_ = true;
        resize_pending_ = true;
    }
}

std::optional<AimTarget> Overlay::current_target(const Snapshot& snapshot, const Vec2& crosshair,
                                                 const Vec3& camera) const {
    if (snapshot.actors.empty()) {
        return std::nullopt;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const Viewport viewport{static_cast<int>(io.DisplaySize.x), static_cast<int>(io.DisplaySize.y)};
    return select_aim_target(snapshot.actors, snapshot.matrix, viewport, crosshair, camera, state_.settings.core);
}

void Overlay::draw_menu() {
    bool open = state_.menu_open;
    ImGui::SetNextWindowSize(ImVec2(460, 720), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(24, 24), ImGuiCond_FirstUseEver);
    ImGui::Begin("BF6-IO Rebuild", &open, ImGuiWindowFlags_NoCollapse);

    Settings& s = state_.settings.core;
    const Snapshot snapshot = state_.data->snapshot();

    ImGui::Text("Driver: %s", state_.driver->ready() ? "ready" : "closed");
    ImGui::Text("Game: %s  PID: %u  Base: 0x%llX", snapshot.attached ? "attached" : "waiting", snapshot.pid,
                static_cast<unsigned long long>(snapshot.base));
    ImGui::Text("Actors: %zu  Injected: %s", snapshot.actors.size(),
                (state_.injector && state_.injector->installed()) ? "yes" : "no");
    ImGui::TextWrapped("Status: %s", narrow(snapshot.status).c_str());

    if (ImGui::Button("Attach / Retry")) {
        std::wstring error;
        if (ensure_attached(error)) {
            state_.status = L"已附加";
        } else {
            state_.status = error;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Inject")) {
        std::wstring error;
        if (ensure_attached(error) && injector_) {
            if (injector_->install(static_cast<std::uint8_t>(s.excluded_team), error)) {
                state_.status = L"采集桩已安装";
                state_.data->set_injected(true);
            } else {
                state_.status = error;
            }
        } else {
            state_.status = error;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Uninject")) {
        std::wstring error;
        if (!state_.data->attached()) {
            state_.status = L"未附加，无法恢复 Hook";
        } else if (injector_ && injector_->uninstall(error)) {
            state_.status = L"Hook 已恢复";
            state_.data->set_injected(false);
        } else {
            state_.status = error;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Verify")) {
        std::wstring error;
        if (!state_.data->attached()) {
            state_.status = L"未附加，无法校验 Hook";
        } else if (injector_ && injector_->verify(error)) {
            state_.status = L"Hook 校验通过";
        } else {
            state_.status = error;
        }
    }

    ImGui::Separator();
    ImGui::Text("ESP");
    ImGui::Checkbox("玩家", &s.players);
    ImGui::SameLine();
    ImGui::Checkbox("血量", &s.health);
    ImGui::SameLine();
    ImGui::Checkbox("骨骼", &s.bones);
    ImGui::SameLine();
    ImGui::Checkbox("距离", &s.distance);

    ImGui::Checkbox("自瞄圈", &s.aim_circle);
    ImGui::SameLine();
    ImGui::Checkbox("障碍判断", &s.obstacle);
    ImGui::SameLine();
    ImGui::Checkbox("瞄准线条", &s.aim_line);

    ImGui::TextDisabled("子弹追踪（当前样本为空实现，不启用）");
    ImGui::Checkbox("大逃杀模式", &s.battle_royale);
    state_.team_filter.set_battle_royale(s.battle_royale);

    ImGui::Separator();
    ImGui::Text("Aimbot");
    int key_index = index_from_key(s.aim_key);
    const char* key_items[] = {"关闭", "左键", "右键", "Shift"};
    if (ImGui::Combo("自瞄热键", &key_index, key_items, 4)) {
        s.aim_key = key_from_index(key_index);
    }
    int position_index = s.aim_position == 2 ? 1 : 0;
    const char* position_items[] = {"头部", "胸部"};
    if (ImGui::Combo("自瞄位置", &position_index, position_items, 2)) {
        s.aim_position = position_index == 1 ? 2 : 1;
    }
    ImGui::SliderFloat("自瞄距离", &s.aim_distance, 1.0f, 1000.0f, "%.0f");
    ImGui::SliderFloat("自瞄范围", &s.aim_fov, 1.0f, 1000.0f, "%.0f");
    ImGui::SliderFloat("自瞄速度", &s.aim_speed, 1.0f, 10.0f, "%.2f");
    ImGui::TextDisabled("越高越慢，越低越快");

    ImGui::Separator();
    ImGui::Text("ESP 距离与颜色");
    ImGui::SliderFloat("透视距离", &s.esp_distance, 10.0f, 2000.0f, "%.0f");
    ImGui::ColorEdit4("可视颜色", state_.settings.colors.visible_box);
    ImGui::ColorEdit4("不可颜色", state_.settings.colors.hidden_box);
    ImGui::ColorEdit4("骨骼可视", state_.settings.colors.visible_bone);
    ImGui::ColorEdit4("骨骼不可", state_.settings.colors.hidden_bone);
    ImGui::ColorEdit4("距离颜色", state_.settings.colors.distance);
    sync_colors();

    ImGui::Separator();
    ImGui::Text("阵营过滤");
    ImGui::Text("排除阵营: %u", s.excluded_team);
    if (ImGui::Button("F1 切换")) {
        state_.team_filter.on_f1();
        sync_team();
    }
    ImGui::SameLine();
    if (ImGui::Button("F2 取目标")) {
        const ImGuiIO& io = ImGui::GetIO();
        const auto target = current_target(snapshot, {io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f}, scene_camera(snapshot));
        if (target) {
            state_.team_filter.on_f2(snapshot.actors[target->index]);
            sync_team();
        } else {
            state_.status = L"没有候选目标";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("F3 清零")) {
        state_.team_filter.on_f3();
        sync_team();
    }
    ImGui::SameLine();
    if (ImGui::Button("F4 近距离")) {
        const ImGuiIO& io = ImGui::GetIO();
        const auto target = current_target(snapshot, {io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f}, scene_camera(snapshot));
        if (target) {
            state_.team_filter.on_f4(snapshot.actors[target->index],
                                     static_cast<int>(distance_to(snapshot.actors[target->index], {})));
            sync_team();
        } else {
            state_.status = L"没有候选目标";
        }
    }

    ImGui::Separator();
    ImGui::TextWrapped("Home 隐藏菜单 / End 退出；F1 切换阵营，F2 复制目标阵营，F3 清零，F4 近距离复制。");
    ImGui::TextWrapped("障碍判断为实体级单值，读取失败/真实 0 不可区分；默认开启会放大误判。");

    ImGui::End();

    if (open != state_.menu_open) {
        set_menu_open(open);
    }
}

void Overlay::draw_esp() {
    if (!state_.menu_open && !game_foreground_) {
        return;
    }
    if (!state_.data) {
        return;
    }

    const Snapshot snapshot = state_.data->snapshot();
    if (!snapshot.attached || snapshot.actors.empty()) {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const Viewport viewport{static_cast<int>(io.DisplaySize.x), static_cast<int>(io.DisplaySize.y)};
    if (viewport.width <= 0 || viewport.height <= 0) {
        return;
    }

    const Settings& s = state_.settings.core;
    const ImVec2 center{viewport.width * 0.5f, viewport.height * 0.5f};
    const Vec3 camera = scene_camera(snapshot);
    ImDrawList* draw = ImGui::GetBackgroundDrawList();

    for (const Actor& actor : snapshot.actors) {
        const EspResult esp = evaluate_esp(actor, snapshot.matrix, viewport, s, camera);
        if (!esp.draw) {
            continue;
        }

        const ImU32 box_color = to_imgui(esp.box_color);
        if (s.players) {
            draw->AddRect(ImVec2(esp.box.x, esp.box.y), ImVec2(esp.box.x + esp.box.w, esp.box.y + esp.box.h),
                          box_color, 0.0f, 0, 1.5f);
        }

        if (s.health) {
            const float x = esp.box.x - 7.0f;
            const float y = esp.box.y;
            const float width = 4.0f;
            const float height = esp.box.h;
            draw->AddRectFilled(ImVec2(x - 1.0f, y - 1.0f), ImVec2(x + width + 1.0f, y + height + 1.0f),
                                IM_COL32(0, 0, 0, 160));
            const float filled = height * std::clamp(esp.health_ratio, 0.0f, 1.0f);
            draw->AddRectFilled(ImVec2(x, y + height - filled), ImVec2(x + width, y + height),
                                IM_COL32(0, 255, 0, 220));
        }

        if (s.bones && actor.bone_count > 0) {
            const ImU32 bone_color = to_imgui(esp.bone_color);
            std::optional<Vec2> previous;
            for (std::size_t i = 0; i < actor.bone_count; ++i) {
                const auto point = world_to_screen(snapshot.matrix, actor.bones[i], viewport);
                if (!point) {
                    previous.reset();
                    continue;
                }
                if (previous) {
                    draw->AddLine(ImVec2(previous->x, previous->y), ImVec2(point->x, point->y), bone_color, 1.0f);
                }
                draw->AddCircleFilled(ImVec2(point->x, point->y), 1.8f, bone_color);
                previous = *point;
            }
        }

        if (s.distance) {
            char text[32]{};
            std::snprintf(text, sizeof(text), "%.0f", esp.distance);
            draw->AddText(ImVec2(esp.box.x, esp.box.y + esp.box.h + 2.0f), to_imgui(s.distance_color), text);
        }

        if (esp.covered) {
            draw->AddText(ImVec2(esp.box.x, esp.box.y - 15.0f), box_color, "[C]");
        }
    }

    if (s.aim_circle) {
        draw->AddCircle(center, s.aim_fov, IM_COL32(255, 255, 255, 180), 64, 1.0f);
    }

    if (s.aim_line) {
        const auto target = current_target(snapshot, {center.x, center.y}, camera);
        if (target) {
            draw->AddLine(center, ImVec2(target->screen.x, target->screen.y), IM_COL32(255, 255, 255, 200),
                          1.0f);
        }
    }
}

void Overlay::run_aim() {
    if (state_.menu_open || !game_foreground_) {
        return;
    }
    if (!state_.data) {
        return;
    }

    const Settings& s = state_.settings.core;
    if (s.aim_key == 0) {
        return;
    }

    const Snapshot snapshot = state_.data->snapshot();
    if (!snapshot.attached || snapshot.actors.empty()) {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const Viewport viewport{static_cast<int>(io.DisplaySize.x), static_cast<int>(io.DisplaySize.y)};
    if (viewport.width <= 0 || viewport.height <= 0) {
        return;
    }

    const Vec2 crosshair{viewport.width * 0.5f, viewport.height * 0.5f};
    const Vec3 camera = scene_camera(snapshot);
    const auto target = current_target(snapshot, crosshair, camera);
    if (!target) {
        return;
    }

    const int vk = aim_vk(s.aim_key);
    if (vk == 0 || !key_down(vk)) {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (now - last_aim_ < std::chrono::milliseconds(8)) {
        return;
    }

    POINT target_screen{static_cast<LONG>(target->screen.x), static_cast<LONG>(target->screen.y)};
    ClientToScreen(hwnd_, &target_screen);

    POINT cursor{};
    if (!GetCursorPos(&cursor)) {
        return;
    }

    const Vec2 delta = smooth_aim_delta({static_cast<float>(target_screen.x), static_cast<float>(target_screen.y)},
                                        {static_cast<float>(cursor.x), static_cast<float>(cursor.y)}, s.aim_speed);
    const LONG dx = static_cast<LONG>(std::lround(delta.x));
    const LONG dy = static_cast<LONG>(std::lround(delta.y));
    if (dx == 0 && dy == 0) {
        return;
    }

    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(input));
    last_aim_ = now;
}

void Overlay::handle_hotkeys() {
    const bool home = key_down(VK_HOME);
    if (home && !home_down_) {
        set_menu_open(!state_.menu_open);
    }
    home_down_ = home;

    const bool end = key_down(VK_END);
    if (end && !end_down_) {
        state_.running = false;
        PostQuitMessage(0);
    }
    end_down_ = end;

    if (!state_.data) {
        return;
    }

    const Snapshot snapshot = state_.data->snapshot();
    const ImGuiIO& io = ImGui::GetIO();
    const Vec2 crosshair{io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f};
    const Vec3 camera = scene_camera(snapshot);
    const auto target = current_target(snapshot, crosshair, camera);

    const bool f1 = key_down(VK_F1);
    if (f1 && !f1_down_) {
        state_.team_filter.on_f1();
        sync_team();
    }
    f1_down_ = f1;

    const bool f2 = key_down(VK_F2);
    if (f2 && !f2_down_) {
        if (target) {
            state_.team_filter.on_f2(snapshot.actors[target->index]);
            sync_team();
        } else {
            state_.status = L"没有候选目标";
        }
    }
    f2_down_ = f2;

    const bool f3 = key_down(VK_F3);
    if (f3 && !f3_down_) {
        state_.team_filter.on_f3();
        sync_team();
    }
    f3_down_ = f3;

    const bool f4 = key_down(VK_F4);
    if (f4 && !f4_down_) {
        if (target) {
            state_.team_filter.on_f4(snapshot.actors[target->index],
                                     static_cast<int>(distance_to(snapshot.actors[target->index], camera)));
            sync_team();
        } else {
            state_.status = L"没有候选目标";
        }
    }
    f4_down_ = f4;
}

void Overlay::render() {
    if (frame_waitable_) {
        WaitForSingleObject(frame_waitable_, 1000);
    }
    if (resize_pending_) {
        resize_swapchain(width_, height_);
    }
    if (!rtv_) {
        return;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    run_aim();
    draw_menu();
    draw_esp();

    ImGui::Render();
    const float clear[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    context_->ClearRenderTargetView(rtv_.Get(), clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    swap_->Present(1, 0);
}

int Overlay::run() {
    while (state_.running) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                state_.running = false;
                break;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (!state_.running) {
            break;
        }

        update_window();
        handle_hotkeys();
        render();
    }
    return 0;
}

void Overlay::shutdown() {
    if (injector_ && injector_->installed() && state_.data && state_.data->attached()) {
        std::wstring error;
        injector_->uninstall(error);
        state_.data->set_injected(false);
    }
    destroy_graphics();
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

LRESULT CALLBACK Overlay::wnd_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    Overlay* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (message) {
        case WM_NCCREATE: {
            auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
            self = static_cast<Overlay*>(create->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            break;
        }
        case WM_SIZE:
            if (self) {
                self->width_ = LOWORD(lparam);
                self->height_ = HIWORD(lparam);
                self->resize_pending_ = true;
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_NCHITTEST:
            if (self && !self->state_.menu_open) {
                return HTTRANSPARENT;
            }
            break;
        case WM_CLOSE:
            if (self) {
                self->state_.running = false;
            }
            PostQuitMessage(0);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }

    if (self && self->state_.menu_open && self->imgui_ready_) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, message, wparam, lparam)) {
            return 1;
        }
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}

}  // namespace bf6io::app
