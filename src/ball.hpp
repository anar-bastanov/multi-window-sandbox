#pragma once

#include <windows.h>

#include <vector>

namespace mws
{

struct Ball
{
    float x = 0.0f;
    float y = 0.0f;
    float prev_x = 0.0f;
    float prev_y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float radius = 5.0f;
};

extern std::vector<Ball> g_balls;

}
