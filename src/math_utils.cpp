#include "math_utils.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mws
{

int width(const RECT &r)
{
    return r.right - r.left;
}

int height(const RECT &r)
{
    return r.bottom - r.top;
}

float rect_center_x(const RECT &r)
{
    return (r.left + r.right) * 0.5f;
}

float rect_center_y(const RECT &r)
{
    return (r.top + r.bottom) * 0.5f;
}

void clamp_vec_length(float &x, float &y, float max_len)
{
    float len2 = x * x + y * y;
    float max2 = max_len * max_len;

    if (len2 <= max2 || len2 <= 0.000001f)
        return;

    float scale = max_len / std::sqrt(len2);
    x *= scale;
    y *= scale;
}

bool intersects(const RECT &a, const RECT &b)
{
    return a.left < b.right && a.right > b.left && a.top < b.bottom && a.bottom > b.top;
}

bool point_in_rect(const RECT &r, float x, float y)
{
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

bool circle_intersects_rect(const Ball &b, const RECT &r)
{
    float closest_x = std::clamp(b.x, static_cast<float>(r.left), static_cast<float>(r.right));
    float closest_y = std::clamp(b.y, static_cast<float>(r.top), static_cast<float>(r.bottom));
    float dx = b.x - closest_x;
    float dy = b.y - closest_y;
    return dx * dx + dy * dy <= b.radius * b.radius;
}

long long make_cell_key(int cx, int cy)
{
    uint64_t ux = static_cast<uint32_t>(cx);
    uint64_t uy = static_cast<uint32_t>(cy);
    return static_cast<long long>((ux << 32) | uy);
}

}
