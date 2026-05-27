#pragma once

#include <windows.h>

namespace mws
{

struct AppConfig
{
    int ball_count = 700;
    float ball_radius = 5.0f;
    float ball_gap = 4.85f;

    float fixed_dt = 1.0f / 60.0f;
    float max_accumulated_time = 0.075f;
    int substeps = 2;

    float gravity = 370.0f;
    float damping = 0.995f;
    float bounce = 0.75f;
    float wall_friction = 0.56f;
    float max_speed = 980.0f;

    int separation_iterations = 2;
    float separation_stiffness = 0.5f;

    float attraction_radius = 48.0f;
    float attraction_strength = 18.0f;
    float pair_damping = 0.02f;
    float max_attraction_impulse = 0.22f;
    int max_neighbors = 96;

    float window_carry = 0.0f;
    float window_velocity_carry = 0.0035f;
    float max_window_delta = 70.0f;
    float max_window_speed = 1400.0f;

    UINT sim_timer_ms = 16;
    UINT interactive_timer_ms = 8;

    float peak_hue_speed = 780.0f;
    bool virtual_borders = true;
    COLORREF background_color = RGB(0, 0, 0);
    COLORREF border_color = RGB(235, 235, 235);
    COLORREF virtual_border_color = RGB(68, 68, 68);

    int initial_windows = 2;
    bool clamp_to_monitor_work_area = true;
};

extern AppConfig g_config;

void load_config();

}
