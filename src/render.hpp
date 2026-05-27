#pragma once

#include <windows.h>

namespace mws
{

void draw_one_window(HWND hwnd, HDC paint_dc);

void invalidate_all(bool immediate, HWND skip_immediate = nullptr);

}
