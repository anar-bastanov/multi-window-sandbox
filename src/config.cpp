#include "config.hpp"

#include "constants.hpp"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <string>

namespace mws
{

AppConfig g_config {};

static std::wstring join_path(const std::wstring &dir, const wchar_t *file)
{
    if (dir.empty())
        return file;

    wchar_t last = dir.back();
    return last == L'\\' || last == L'/' ? dir + file : dir + L"\\" + file;
}

static std::wstring get_current_directory_path()
{
    wchar_t buffer[MAX_PATH] {};
    DWORD len = GetCurrentDirectoryW(MAX_PATH, buffer);
    return len == 0 || len >= MAX_PATH ? L"." : std::wstring(buffer, buffer + len);
}

static std::wstring get_exe_directory_path()
{
    wchar_t buffer[MAX_PATH] {};
    DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);

    if (len == 0 || len >= MAX_PATH)
        return L".";

    std::wstring path(buffer, buffer + len);
    size_t i = path.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"." : path.substr(0, i);
}

static bool file_exists(const std::wstring &path)
{
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring find_config_path()
{
    std::wstring cwd = join_path(get_current_directory_path(), L"mwsconfig.ini");
    if (file_exists(cwd))
        return cwd;

    std::wstring exe = join_path(get_exe_directory_path(), L"mwsconfig.ini");
    if (file_exists(exe))
        return exe;

    return cwd;
}

static int read_ini_int(const std::wstring &path, const wchar_t *section, const wchar_t *key, int fallback)
{
    return GetPrivateProfileIntW(section, key, fallback, path.c_str());
}

static bool read_ini_bool(const std::wstring &path, const wchar_t *section, const wchar_t *key, bool fallback)
{
    return read_ini_int(path, section, key, fallback ? 1 : 0) != 0;
}

static float read_ini_float(const std::wstring &path, const wchar_t *section, const wchar_t *key, float fallback)
{
    wchar_t out[64] {};
    GetPrivateProfileStringW(section, key, nullptr, out, sizeof out / sizeof *out, path.c_str());

    wchar_t *end = nullptr;
    float value = std::wcstof(out, &end);
    return end == out ? fallback : value;
}

static COLORREF read_ini_color(const std::wstring &path, const wchar_t *section, const wchar_t *key, COLORREF fallback)
{
    wchar_t out[64] {};
    GetPrivateProfileStringW(section, key, nullptr, out, sizeof out / sizeof *out, path.c_str());

    int r = 0, g = 0, b = 0;
    if (swscanf_s(out, L"%d,%d,%d", &r, &g, &b) != 3)
        return fallback;

    r = std::clamp(r, 0, 255);
    g = std::clamp(g, 0, 255);
    b = std::clamp(b, 0, 255);
    return RGB(r, g, b);
}

void load_config()
{
    std::wstring path = find_config_path();

    g_config.ball_count = std::clamp(read_ini_int(path, L"physics", L"ball_count", g_config.ball_count), 1, 10000);
    g_config.ball_radius = std::clamp(read_ini_float(path, L"physics", L"ball_radius", g_config.ball_radius), 1.0f, 40.0f);
    g_config.ball_gap = std::clamp(read_ini_float(path, L"physics", L"ball_gap", g_config.ball_gap), 0.0f, 20.0f);

    g_config.fixed_dt = 1.0f / std::clamp(read_ini_float(path, L"physics", L"physics_hz", 60.0f), 15.0f, 240.0f);
    g_config.max_accumulated_time = std::clamp(read_ini_float(path, L"physics", L"max_accumulated_time", g_config.max_accumulated_time), 0.01f, 0.25f);
    g_config.substeps = std::clamp(read_ini_int(path, L"physics", L"substeps", g_config.substeps), 1, 6);

    g_config.gravity = read_ini_float(path, L"physics", L"gravity", g_config.gravity);
    g_config.damping = std::clamp(read_ini_float(path, L"physics", L"damping", g_config.damping), 0.80f, 1.0f);
    g_config.bounce = std::clamp(read_ini_float(path, L"physics", L"bounce", g_config.bounce), 0.0f, 1.2f);
    g_config.wall_friction = std::clamp(read_ini_float(path, L"physics", L"wall_friction", g_config.wall_friction), 0.0f, 1.0f);
    g_config.max_speed = std::clamp(read_ini_float(path, L"physics", L"max_speed", g_config.max_speed), 50.0f, 5000.0f);

    g_config.separation_iterations = std::clamp(read_ini_int(path, L"physics", L"separation_iterations", g_config.separation_iterations), 0, 12);
    g_config.separation_stiffness = std::clamp(read_ini_float(path, L"physics", L"separation_stiffness", g_config.separation_stiffness), 0.0f, 1.0f);

    g_config.attraction_radius = std::clamp(read_ini_float(path, L"physics", L"attraction_radius", g_config.attraction_radius), 5.0f, 300.0f);
    g_config.attraction_strength = std::clamp(read_ini_float(path, L"physics", L"attraction_strength", g_config.attraction_strength), 0.0f, 5000.0f);
    g_config.pair_damping = std::clamp(read_ini_float(path, L"physics", L"pair_damping", g_config.pair_damping), 0.0f, 1.0f);
    g_config.max_attraction_impulse = std::clamp(read_ini_float(path, L"physics", L"max_attraction_impulse", g_config.max_attraction_impulse), 0.0f, 10.0f);
    g_config.max_neighbors = std::clamp(read_ini_int(path, L"physics", L"max_neighbors", g_config.max_neighbors), 0, 1024);

    g_config.window_carry = std::clamp(read_ini_float(path, L"physics", L"window_carry", g_config.window_carry), 0.0f, 1.0f);
    g_config.window_velocity_carry = std::clamp(read_ini_float(path, L"physics", L"window_velocity_carry", g_config.window_velocity_carry), 0.0f, 0.1f);
    g_config.max_window_delta = std::clamp(read_ini_float(path, L"physics", L"max_window_delta", g_config.max_window_delta), 0.0f, 400.0f);
    g_config.max_window_speed = std::clamp(read_ini_float(path, L"physics", L"max_window_speed", g_config.max_window_speed), 0.0f, 10000.0f);

    g_config.sim_timer_ms = static_cast<UINT>(std::clamp(read_ini_int(path, L"runtime", L"sim_timer_ms", static_cast<int>(g_config.sim_timer_ms)), 1, 100));
    g_config.interactive_timer_ms = static_cast<UINT>(std::clamp(read_ini_int(path, L"runtime", L"interactive_timer_ms", static_cast<int>(g_config.interactive_timer_ms)), 1, 50));

    g_config.peak_hue_speed = std::clamp(read_ini_float(path, L"visual", L"peak_hue_speed", g_config.peak_hue_speed), 10.0f, 5000.0f);
    g_config.virtual_borders = read_ini_bool(path, L"visual", L"virtual_borders", g_config.virtual_borders);
    g_config.background_color = read_ini_color(path, L"visual", L"background_color", g_config.background_color);
    g_config.border_color = read_ini_color(path, L"visual", L"border_color", g_config.border_color);
    g_config.virtual_border_color = read_ini_color(path, L"visual", L"virtual_border_color", g_config.virtual_border_color);

    g_config.initial_windows = std::clamp(read_ini_int(path, L"window", L"initial_windows", g_config.initial_windows), 1, k_max_window_count);
    g_config.clamp_to_monitor_work_area = read_ini_bool(path, L"window", L"clamp_to_monitor_work_area", g_config.clamp_to_monitor_work_area);
}

}
