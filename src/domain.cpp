#include "domain.hpp"

#include "math_utils.hpp"
#include "window.hpp"

#include <windows.h>

#include <algorithm>

namespace mws
{

WindowRecord *record_from_hwnd(HWND hwnd)
{
    return reinterpret_cast<WindowRecord *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}

int scale_for_dpi(HWND hwnd, int px96)
{
    UINT dpi = GetDpiForWindow(hwnd);
    return dpi ? MulDiv(px96, static_cast<int>(dpi), 96) : px96;
}

RECT client_rect_in_screen(HWND hwnd)
{
    RECT client {};
    GetClientRect(hwnd, &client);

    POINT lt { client.left, client.top };
    ClientToScreen(hwnd, &lt);

    POINT rb { client.right, client.bottom };
    ClientToScreen(hwnd, &rb);

    return RECT { lt.x, lt.y, rb.x, rb.y };
}

RECT effective_rect(const WindowRecord &w)
{
    return w.in_size_move ? w.proposed_screen_rect : w.screen_client_rect;
}

void update_record_rect(WindowRecord *w)
{
    if (!w || !w->hwnd || !IsWindow(w->hwnd))
        return;

    w->screen_client_rect = client_rect_in_screen(w->hwnd);

    if (!w->in_size_move)
        w->proposed_screen_rect = w->screen_client_rect;
}

void update_all_actual_rects()
{
    for (auto &item : g_windows)
    {
        WindowRecord *w = item.get();

        if (w->alive && IsWindow(w->hwnd) && !w->in_size_move)
            update_record_rect(w);
    }
}

int alive_window_count()
{
    int count = 0;

    for (const auto &item : g_windows)
    {
        const WindowRecord *w = item.get();

        if (w->alive && IsWindow(w->hwnd))
            ++count;
    }

    return count;
}

DomainSnapshot build_domain_snapshot()
{
    DomainSnapshot snapshot {};
    snapshot.rects.reserve(g_windows.size());

    for (const auto &item : g_windows)
    {
        const WindowRecord *w = item.get();

        if (!w->alive || !IsWindow(w->hwnd) || IsIconic(w->hwnd))
            continue;

        RECT r = effective_rect(*w);
        snapshot.rects.push_back(r);
    }

    return snapshot;
}

bool ball_center_inside_domain(const Ball &b, const DomainSnapshot &domain)
{
    for (const RECT &r : domain.rects)
        if (point_in_rect(r, b.x, b.y))
            return true;

    return false;
}

bool point_inside_inset_domain(float x, float y, float radius, const DomainSnapshot &domain)
{
    int diameter = static_cast<int>(radius * 2.0f);

    for (const RECT &r : domain.rects)
    {
        if (width(r) <= diameter || height(r) <= diameter)
            continue;

        if (x >= r.left + radius && x <= r.right - radius &&
            y >= r.top + radius && y <= r.bottom - radius)
            return true;
    }

    return false;
}

RECT domain_bounds(const DomainSnapshot &domain)
{
    RECT out { 0, 0, 1, 1 };

    if (domain.rects.empty())
        return out;

    out = domain.rects[0];

    for (const RECT &r : domain.rects)
    {
        out.left = std::min(out.left, r.left);
        out.top = std::min(out.top, r.top);
        out.right = std::max(out.right, r.right);
        out.bottom = std::max(out.bottom, r.bottom);
    }

    return out;
}

bool rect_contains_inset(const RECT &r, float x, float y, float radius)
{
    return x >= r.left + radius && x <= r.right - radius && y >= r.top + radius && y <= r.bottom - radius;
}

}
