#pragma once

#include "ball.hpp"
#include "window.hpp"

#include <windows.h>

#include <vector>

namespace mws
{

struct DomainSnapshot
{
    std::vector<RECT> rects {};
};

WindowRecord *record_from_hwnd(HWND hwnd);

int scale_for_dpi(HWND hwnd, int px96);

RECT client_rect_in_screen(HWND hwnd);

RECT effective_rect(const WindowRecord &w);

void update_record_rect(WindowRecord *w);

void update_all_actual_rects();

int alive_window_count();

DomainSnapshot build_domain_snapshot();

bool ball_center_inside_domain(const Ball &b, const DomainSnapshot &domain);

bool point_inside_inset_domain(float x, float y, float radius, const DomainSnapshot &domain);

RECT domain_bounds(const DomainSnapshot &domain);

bool rect_contains_inset(const RECT &r, float x, float y, float radius);

}
