#pragma once

#include <windows.h>

#include <memory>
#include <vector>

namespace mws
{

struct WindowRecord
{
    HWND hwnd = nullptr;
    bool alive = false;
    bool in_size_move = false;
    RECT screen_client_rect {};
    RECT proposed_screen_rect {};
    RECT previous_physics_rect {};
    RECT motion_old_rect {};
    bool has_previous_physics_rect = false;
    bool client_drag_candidate = false;
    POINT client_drag_start_screen {};
    float delta_x = 0.0f;
    float delta_y = 0.0f;
    float velocity_x = 0.0f;
    float velocity_y = 0.0f;
};

extern std::vector<std::unique_ptr<WindowRecord>> g_windows;

void on_physics_timer();

HWND create_app_window(int x, int y, int w, int h);

bool register_window_class(HINSTANCE hInstance);

void enable_dpi_awareness();

}
