#include "config.hpp"
#include "constants.hpp"
#include "domain.hpp"
#include "physics.hpp"
#include "render.hpp"
#include "window.hpp"

#include <windows.h>

#include <algorithm>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int)
{
    mws::enable_dpi_awareness();
    mws::load_config();

    if (!mws::register_window_class(hInstance))
    {
        MessageBoxW(nullptr, L"RegisterClassEx failed.", L"MultiWindowSandbox", MB_ICONERROR | MB_OK);
        return 1;
    }

    int sx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int sy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int sw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int sh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    int start_x = sx + std::max(40, sw / 6);
    int start_y = sy + std::max(40, sh / 6);

    for (int i = 0; i < mws::g_config.initial_windows; ++i)
        mws::create_app_window(start_x + i * 180, start_y + i * 120, mws::k_initial_width, mws::k_initial_height);

    mws::update_all_actual_rects();
    mws::init_balls_in_domain(mws::build_domain_snapshot());
    mws::g_last_tick_ms = GetTickCount64();
    mws::invalidate_all(true);

    UINT_PTR global_timer_id = SetTimer(nullptr, 0, mws::g_config.sim_timer_ms, nullptr);
    if (global_timer_id == 0)
    {
        MessageBoxW(nullptr, L"SetTimer failed.", L"MultiWindowSandbox", MB_ICONERROR | MB_OK);
        return 1;
    }

    for (MSG msg {}; GetMessageW(&msg, nullptr, 0, 0); )
    {
        if (msg.message == WM_TIMER && msg.hwnd == nullptr && msg.wParam == global_timer_id)
        {
            mws::on_physics_timer();
            continue;
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (global_timer_id != 0)
        KillTimer(nullptr, global_timer_id);

    return 0;
}
