#include "window.hpp"

#include "config.hpp"
#include "constants.hpp"
#include "domain.hpp"
#include "physics.hpp"
#include "render.hpp"

#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

namespace mws
{

static bool g_quitting = false;

static uint64_t g_last_interactive_pump_ms = 0;

std::vector<std::unique_ptr<WindowRecord>> g_windows;

static RECT monitor_work_rect_for(const RECT &reference)
{
    MONITORINFO mi {};
    mi.cbSize = sizeof mi;
    HMONITOR monitor = MonitorFromRect(&reference, MONITOR_DEFAULTTONEAREST);

    if (!monitor || !GetMonitorInfoW(monitor, &mi))
    {
        RECT fallback {};
        fallback.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
        fallback.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
        fallback.right = fallback.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
        fallback.bottom = fallback.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
        return fallback;
    }

    return mi.rcWork;
}

static bool edge_has_left(WPARAM edge)
{
    return edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT;
}

static bool edge_has_right(WPARAM edge)
{
    return edge == WMSZ_RIGHT || edge == WMSZ_TOPRIGHT || edge == WMSZ_BOTTOMRIGHT;
}

static bool edge_has_top(WPARAM edge)
{
    return edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT;
}

static bool edge_has_bottom(WPARAM edge)
{
    return edge == WMSZ_BOTTOM || edge == WMSZ_BOTTOMLEFT || edge == WMSZ_BOTTOMRIGHT;
}

static void enforce_min_size_for_sizing(HWND hwnd, WPARAM edge, RECT *r)
{
    if (!r)
        return;

    int min_w = scale_for_dpi(hwnd, k_min_width);
    int min_h = scale_for_dpi(hwnd, k_min_height);

    if ((r->right - r->left) < min_w)
    {
        if (edge_has_left(edge) && !edge_has_right(edge))
            r->left = r->right - min_w;
        else
            r->right = r->left + min_w;
    }

    if ((r->bottom - r->top) < min_h)
    {
        if (edge_has_top(edge) && !edge_has_bottom(edge))
            r->top = r->bottom - min_h;
        else
            r->bottom = r->top + min_h;
    }
}

static void clamp_moving_rect_to_monitor(RECT *r)
{
    if (!g_config.clamp_to_monitor_work_area || !r)
        return;

    RECT work = monitor_work_rect_for(*r);
    int rect_width = r->right - r->left;
    int rect_height = r->bottom - r->top;

    if (rect_width <= (work.right - work.left))
    {
        if (r->left < work.left)
        {
            r->right += work.left - r->left;
            r->left = work.left;
        }
        if (r->right > work.right)
        {
            r->left -= r->right - work.right;
            r->right = work.right;
        }
    }

    if (rect_height <= (work.bottom - work.top))
    {
        if (r->top < work.top)
        {
            r->bottom += work.top - r->top;
            r->top = work.top;
        }
        if (r->bottom > work.bottom)
        {
            r->top -= r->bottom - work.bottom;
            r->bottom = work.bottom;
        }
    }
}

static void clamp_sizing_rect_to_monitor(WPARAM edge, RECT *r)
{
    if (!g_config.clamp_to_monitor_work_area || !r)
        return;

    RECT work = monitor_work_rect_for(*r);

    if (edge_has_left(edge))
        r->left = std::max(r->left, work.left);
    if (edge_has_right(edge))
        r->right = std::min(r->right, work.right);
    if (edge_has_top(edge))
        r->top = std::max(r->top, work.top);
    if (edge_has_bottom(edge))
        r->bottom = std::min(r->bottom, work.bottom);
}

static LRESULT hit_test_borderless(HWND hwnd, LPARAM lParam)
{
    POINT pt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    RECT wr {};
    GetWindowRect(hwnd, &wr);

    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    int x = pt.x - wr.left;
    int y = pt.y - wr.top;
    int edge = scale_for_dpi(hwnd, 9);

    bool left = x >= 0 && x < edge;
    bool right = x <= w && x >= w - edge;
    bool top = y >= 0 && y < edge;
    bool bottom = y <= h && y >= h - edge;

    if (top && left)
        return HTTOPLEFT;
    if (top && right)
        return HTTOPRIGHT;
    if (bottom && left)
        return HTBOTTOMLEFT;
    if (bottom && right)
        return HTBOTTOMRIGHT;
    if (left)
        return HTLEFT;
    if (right)
        return HTRIGHT;
    if (top)
        return HTTOP;
    if (bottom)
        return HTBOTTOM;

    return HTCLIENT;
}

static LPARAM screen_point_to_lparam(POINT pt)
{
    return MAKELPARAM(static_cast<SHORT>(pt.x), static_cast<SHORT>(pt.y));
}

static void close_focused_or_quit(HWND hwnd)
{
    if (alive_window_count() <= 1)
    {
        g_quitting = true;
        PostQuitMessage(0);
        return;
    }

    DestroyWindow(hwnd);
}

static void toggle_maximize(HWND hwnd)
{
    ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
}

static bool interactive_physics_due()
{
    uint64_t now = GetTickCount64();

    if (g_last_interactive_pump_ms == 0 || now - g_last_interactive_pump_ms >= g_config.interactive_timer_ms)
    {
        g_last_interactive_pump_ms = now;
        return true;
    }

    return false;
}

static void on_interactive_timer()
{
    if (interactive_physics_due())
    {
        run_physics_to_now();
        invalidate_all(true);
    }
}

static void on_interactive_geometry_changed(HWND moving_hwnd)
{
    if (interactive_physics_due())
    {
        run_physics_to_now();
        invalidate_all(true);
    }
    else
    {
        invalidate_all(true, moving_hwnd);
    }
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_NCCREATE:
    {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
        auto *record = reinterpret_cast<WindowRecord *>(cs->lpCreateParams);
        record->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(record));
        return TRUE;
    }
    case WM_CREATE:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w)
        {
            w->alive = true;
            update_record_rect(w);
        }
        return 0;
    }
    case WM_TIMER:
    {
        if (wParam == k_interactive_timer_id)
        {
            on_interactive_timer();
            return 0;
        }
        break;
    }
    case WM_NCHITTEST:
    {
        return hit_test_borderless(hwnd, lParam);
    }
    case WM_LBUTTONDOWN:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w)
        {
            w->client_drag_candidate = true;
            w->client_drag_start_screen.x = GET_X_LPARAM(lParam);
            w->client_drag_start_screen.y = GET_Y_LPARAM(lParam);
            ClientToScreen(hwnd, &w->client_drag_start_screen);
            SetCapture(hwnd);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w && w->client_drag_candidate && GetCapture() == hwnd && (wParam & MK_LBUTTON))
        {
            POINT now { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ClientToScreen(hwnd, &now);
            int threshold = scale_for_dpi(hwnd, 4);
            int dx = now.x - w->client_drag_start_screen.x;
            int dy = now.y - w->client_drag_start_screen.y;
            if ((dx * dx + dy * dy) >= threshold * threshold)
            {
                w->client_drag_candidate = false;
                ReleaseCapture();
                SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, screen_point_to_lparam(now));
            }
        }
        return 0;
    }
    case WM_LBUTTONUP:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w && w->client_drag_candidate)
        {
            w->client_drag_candidate = false;
            if (GetCapture() == hwnd)
                ReleaseCapture();
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK:
    {
        toggle_maximize(hwnd);
        return 0;
    }
    case WM_CAPTURECHANGED:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w)
            w->client_drag_candidate = false;
        break;
    }
    case WM_NCLBUTTONDBLCLK:
    {
        if (wParam == HTCAPTION)
        {
            toggle_maximize(hwnd);
            return 0;
        }
        break;
    }
    case WM_GETMINMAXINFO:
    {
        auto *mmi = reinterpret_cast<MINMAXINFO *>(lParam);
        mmi->ptMinTrackSize.x = scale_for_dpi(hwnd, k_min_width);
        mmi->ptMinTrackSize.y = scale_for_dpi(hwnd, k_min_height);

        RECT wr {};
        GetWindowRect(hwnd, &wr);
        MONITORINFO mi {};
        mi.cbSize = sizeof mi;
        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (monitor && GetMonitorInfoW(monitor, &mi))
        {
            const RECT &mon = mi.rcMonitor;
            const RECT &work = mi.rcWork;
            mmi->ptMaxPosition.x = work.left - mon.left;
            mmi->ptMaxPosition.y = work.top - mon.top;
            mmi->ptMaxSize.x = work.right - work.left;
            mmi->ptMaxSize.y = work.bottom - work.top;
        }
        return 0;
    }
    case WM_ENTERSIZEMOVE:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w)
        {
            w->in_size_move = true;
            w->screen_client_rect = client_rect_in_screen(hwnd);
            w->proposed_screen_rect = w->screen_client_rect;
            g_last_interactive_pump_ms = 0;
            SetTimer(hwnd, k_interactive_timer_id, g_config.interactive_timer_ms, nullptr);
            invalidate_all(true, hwnd);
        }
        return 0;
    }
    case WM_MOVING:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        auto *r = reinterpret_cast<RECT *>(lParam);
        if (w && r)
        {
            clamp_moving_rect_to_monitor(r);
            w->in_size_move = true;
            w->proposed_screen_rect = *r;
            on_interactive_geometry_changed(hwnd);
        }
        return TRUE;
    }
    case WM_SIZING:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        auto *r = reinterpret_cast<RECT *>(lParam);
        if (w && r)
        {
            clamp_sizing_rect_to_monitor(wParam, r);
            enforce_min_size_for_sizing(hwnd, wParam, r);
            clamp_sizing_rect_to_monitor(wParam, r);
            w->in_size_move = true;
            w->proposed_screen_rect = *r;
            on_interactive_geometry_changed(hwnd);
        }
        return TRUE;
    }
    case WM_EXITSIZEMOVE:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w)
        {
            KillTimer(hwnd, k_interactive_timer_id);
            g_last_interactive_pump_ms = 0;
            w->in_size_move = false;
            update_record_rect(w);
            invalidate_all(true);
        }
        return 0;
    }
    case WM_WINDOWPOSCHANGED:
    case WM_MOVE:
    case WM_SIZE:
    {
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w && w->alive)
        {
            update_record_rect(w);
            invalidate_all(false);
        }
        break;
    }
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
    {
        if (msg == WM_DPICHANGED && lParam != 0)
        {
            RECT *suggested = reinterpret_cast<RECT *>(lParam);
            SetWindowPos(hwnd, nullptr,
                suggested->left, suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        update_all_actual_rects();
        invalidate_all(true);
        return 0;
    }
    case WM_ERASEBKGND:
    {
        return 1;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT ps {};
        HDC hdc = BeginPaint(hwnd, &ps);
        draw_one_window(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_KEYDOWN:
    {
        switch (wParam)
        {
        case 'N':
        {
            if (alive_window_count() < k_max_window_count)
            {
                RECT wr {};
                GetWindowRect(hwnd, &wr);
                create_app_window(wr.left + 42, wr.top - 42, k_initial_width, k_initial_height);
            }
            return 0;
        }
        case 'Q':
        {
            close_focused_or_quit(hwnd);
            return 0;
        }
        case 'M':
        {
            ShowWindow(hwnd, SW_MINIMIZE);
            return 0;
        }
        case VK_ESCAPE:
        {
            g_quitting = true;
            PostQuitMessage(0);
            return 0;
        }
        }
        break;
    }
    case WM_CLOSE:
    {
        close_focused_or_quit(hwnd);
        return 0;
    }
    case WM_DESTROY:
    {
        KillTimer(hwnd, k_interactive_timer_id);
        WindowRecord *w = record_from_hwnd(hwnd);
        if (w)
        {
            w->alive = false;
            w->hwnd = nullptr;
        }
        if (!g_quitting && alive_window_count() == 0)
        {
            PostQuitMessage(0);
        }
        invalidate_all(false);
        return 0;
    }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void on_physics_timer()
{
    run_physics_to_now();
    invalidate_all(false);
}

HWND create_app_window(int x, int y, int w, int h)
{
    auto record = std::make_unique<WindowRecord>();
    WindowRecord *raw = record.get();
    g_windows.push_back(std::move(record));

    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW,
        k_class_name,
        L"Multi Window Sandbox",
        WS_POPUP | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        x, y, w, h,
        nullptr,
        nullptr,
        nullptr,
        raw);

    if (!hwnd)
    {
        raw->alive = false;
        return nullptr;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    update_record_rect(raw);
    invalidate_all(true);
    return hwnd;
}

bool register_window_class(HINSTANCE hInstance)
{
    WNDCLASSEXW wc {};
    wc.cbSize = sizeof wc;
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = k_class_name;
    return RegisterClassExW(&wc) != 0;
}

void enable_dpi_awareness()
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

}
