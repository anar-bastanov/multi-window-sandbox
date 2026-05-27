#include "render.hpp"

#include "config.hpp"
#include "constants.hpp"
#include "domain.hpp"
#include "math_utils.hpp"
#include "ball.hpp"
#include "window.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>

namespace mws
{

static HBRUSH g_ball_brushes[k_color_bins];

static HPEN g_ball_pens[k_color_bins];

static COLORREF interpolate_color(COLORREF a, COLORREF b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    int ar = GetRValue(a);
    int br = GetRValue(b);
    int tr = static_cast<int>(std::lround(ar + (br - ar) * t));
    int ag = GetGValue(a);
    int bg = GetGValue(b);
    int tg = static_cast<int>(std::lround(ag + (bg - ag) * t));
    int ab = GetBValue(a);
    int bb = GetBValue(b);
    int tb = static_cast<int>(std::lround(ab + (bb - ab) * t));
    return RGB(tr, tg, tb);
}

static COLORREF color_for_bin(int bin)
{
    constexpr COLORREF green = RGB(65, 224, 95);
    constexpr COLORREF yellow = RGB(245, 224, 50);
    constexpr COLORREF red = RGB(240, 65, 45);

    float t = bin / static_cast<float>(k_color_bins - 1);

    if (t < 0.5f)
        return interpolate_color(green, yellow, t * 2.0f);

    return interpolate_color(yellow, red, (t - 0.5f) * 2.0f);
}

static void ensure_ball_gdi_objects()
{
    for (int i = 0; i < k_color_bins; ++i)
    {
        if (!g_ball_brushes[i])
        {
            COLORREF c = color_for_bin(i);
            g_ball_brushes[i] = CreateSolidBrush(c);
            COLORREF outline = RGB(GetRValue(c) / 4, GetGValue(c) / 4, GetBValue(c) / 4);
            g_ball_pens[i] = CreatePen(PS_SOLID, 1, outline);
        }
    }
}

static int speed_bin(const Ball &b)
{
    float speed = std::sqrt(b.vx * b.vx + b.vy * b.vy);
    float t = std::clamp(speed / g_config.peak_hue_speed, 0.0f, 1.0f);
    return std::clamp(static_cast<int>(std::lround(t * (k_color_bins - 1))), 0, k_color_bins - 1);
}

static void draw_global_balls(HDC mem_dc, const RECT &self_rect, const DomainSnapshot &domain)
{
    ensure_ball_gdi_objects();
    HGDIOBJ old_pen = GetCurrentObject(mem_dc, OBJ_PEN);
    HGDIOBJ old_brush = GetCurrentObject(mem_dc, OBJ_BRUSH);

    int active_bin = -1;
    for (const Ball &b : g_balls)
    {
        if (!circle_intersects_rect(b, self_rect))
            continue;

        if (!ball_center_inside_domain(b, domain))
            continue;

        int bin = speed_bin(b);
        if (bin != active_bin)
        {
            SelectObject(mem_dc, g_ball_pens[bin]);
            SelectObject(mem_dc, g_ball_brushes[bin]);
            active_bin = bin;
        }

        int cx = static_cast<int>(std::lround(b.x - self_rect.left));
        int cy = static_cast<int>(std::lround(b.y - self_rect.top));
        int rr = static_cast<int>(std::ceil(b.radius));
        Ellipse(mem_dc, cx - rr, cy - rr, cx + rr + 1, cy + rr + 1);
    }

    SelectObject(mem_dc, old_brush);
    SelectObject(mem_dc, old_pen);
}

void draw_one_window(HWND hwnd, HDC paint_dc)
{
    WindowRecord *self = record_from_hwnd(hwnd);
    if (!self)
        return;

    RECT client {};
    GetClientRect(hwnd, &client);
    int cw = client.right - client.left;
    int ch = client.bottom - client.top;
    if (cw <= 0 || ch <= 0)
        return;

    HDC mem_dc = CreateCompatibleDC(paint_dc);
    if (!mem_dc)
        return;

    HBITMAP bmp = CreateCompatibleBitmap(paint_dc, cw, ch);
    if (!bmp)
    {
        DeleteDC(mem_dc);
        return;
    }

    HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

    HBRUSH black_brush = CreateSolidBrush(g_config.background_color);
    FillRect(mem_dc, &client, black_brush);
    DeleteObject(black_brush);

    RECT self_rect = effective_rect(*self);
    DomainSnapshot domain = build_domain_snapshot();

    draw_global_balls(mem_dc, self_rect, domain);

    HPEN grey_pen = CreatePen(PS_SOLID, scale_for_dpi(hwnd, 2), g_config.virtual_border_color);
    HBRUSH hollow_brush = static_cast<HBRUSH>(GetStockObject(HOLLOW_BRUSH));
    HGDIOBJ old_brush = SelectObject(mem_dc, hollow_brush);

    if (g_config.virtual_borders)
    {
        for (const auto &item : g_windows)
        {
            const WindowRecord *other = item.get();
            if (!other || other == self || !other->alive || !IsWindow(other->hwnd) || IsIconic(other->hwnd))
                continue;

            RECT r = effective_rect(*other);
            if (!intersects(self_rect, r))
                continue;

            RECT local {
                r.left - self_rect.left,
                r.top - self_rect.top,
                r.right - self_rect.left,
                r.bottom - self_rect.top
            };

            HGDIOBJ old_border_pen = SelectObject(mem_dc, grey_pen);
            Rectangle(mem_dc, local.left - 1, local.top - 1, local.right + 1, local.bottom + 1);
            Rectangle(mem_dc, local.left, local.top, local.right, local.bottom);
            SelectObject(mem_dc, old_border_pen);
        }
    }

    HPEN own_pen = CreatePen(PS_SOLID, scale_for_dpi(hwnd, 2), g_config.border_color);
    HGDIOBJ old_own_pen = SelectObject(mem_dc, own_pen);
    Rectangle(mem_dc, 0, 0, cw, ch);
    SelectObject(mem_dc, old_own_pen);
    DeleteObject(own_pen);

    SelectObject(mem_dc, old_brush);
    DeleteObject(grey_pen);

    BitBlt(paint_dc, 0, 0, cw, ch, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(mem_dc);
}

void invalidate_all(bool immediate, HWND skip_immediate)
{
    for (const auto &item : g_windows)
    {
        const WindowRecord *w = item.get();
        if (!w->alive || !IsWindow(w->hwnd) || IsIconic(w->hwnd))
            continue;

        InvalidateRect(w->hwnd, nullptr, FALSE);
    }

    if (immediate)
    {
        for (const auto &item : g_windows)
        {
            const WindowRecord *w = item.get();
            if (!w->alive || !IsWindow(w->hwnd) || IsIconic(w->hwnd))
                continue;

            if (w->hwnd == skip_immediate)
                continue;

            UpdateWindow(w->hwnd);
        }
    }
}

}
