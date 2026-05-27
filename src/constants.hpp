#pragma once

#include <windows.h>

namespace mws
{

constexpr wchar_t k_class_name[] = L"MultiWindowSandbox.Window";

constexpr int k_max_window_count = 8;
constexpr int k_initial_width = 520;
constexpr int k_initial_height = 360;
constexpr int k_min_width = 180;
constexpr int k_min_height = 120;

constexpr UINT_PTR k_sim_timer_id = 1001;
constexpr UINT_PTR k_interactive_timer_id = 1002;

constexpr int k_color_bins = 32;

constexpr float k_pi = 3.14159265358979323846f;

}
