#pragma once

#include "ball.hpp"

#include <windows.h>

namespace mws
{

int width(const RECT &r);

int height(const RECT &r);

float rect_center_x(const RECT &r);

float rect_center_y(const RECT &r);

void clamp_vec_length(float &x, float &y, float max_len);

bool intersects(const RECT &a, const RECT &b);

bool point_in_rect(const RECT &r, float x, float y);

bool circle_intersects_rect(const Ball &b, const RECT &r);

long long make_cell_key(int cx, int cy);

}
