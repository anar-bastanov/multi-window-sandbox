#include "physics.hpp"

#include "config.hpp"
#include "constants.hpp"
#include "domain.hpp"
#include "math_utils.hpp"
#include "ball.hpp"
#include "window.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <vector>

namespace mws
{

using SpatialGrid = std::unordered_map<long long, std::vector<int>>;

static float g_accumulator;

uint64_t g_last_tick_ms;

static uint32_t next_rand(uint32_t &state)
{
    state = state * 1664525u + 1013904223u;
    return state;
}

static float next01(uint32_t &state)
{
    return static_cast<float>((next_rand(state) >> 8) & 0x00FFFFFFu) / 0x01000000u;
}

static void limit_ball_speed(Ball &b)
{
    float s2 = b.vx * b.vx + b.vy * b.vy;
    float max2 = g_config.max_speed * g_config.max_speed;

    if (s2 > max2 && s2 > 1.0f)
    {
        float scale = g_config.max_speed / std::sqrt(s2);
        b.vx *= scale;
        b.vy *= scale;
    }
}

static void project_ball_into_domain(Ball &b, const DomainSnapshot &domain)
{
    if (domain.rects.empty())
        return;

    if (point_inside_inset_domain(b.x, b.y, b.radius, domain))
        return;

    float best_x = b.x;
    float best_y = b.y;
    float best_dist2 = std::numeric_limits<float>::max();
    int diameter = static_cast<int>(b.radius * 2.0f);
    bool found = false;

    for (const RECT &rect : domain.rects)
    {
        if (width(rect) <= diameter || height(rect) <= diameter)
            continue;

        float lx = rect.left + b.radius;
        float rx = rect.right - b.radius;
        float ty = rect.top + b.radius;
        float by = rect.bottom - b.radius;
        float px = std::clamp(b.x, lx, rx);
        float py = std::clamp(b.y, ty, by);
        float dx = px - b.x;
        float dy = py - b.y;
        float d2 = dx * dx + dy * dy;

        if (d2 < best_dist2)
        {
            best_dist2 = d2;
            best_x = px;
            best_y = py;
            found = true;
        }
    }

    if (!found)
    {
        b.vx *= 0.5f;
        b.vy *= 0.5f;
        return;
    }

    float corr_x = best_x - b.x;
    float corr_y = best_y - b.y;
    b.x = best_x;
    b.y = best_y;

    float len2 = corr_x * corr_x + corr_y * corr_y;

    if (len2 <= 0.000001f)
        return;

    float inv_len = 1.0f / std::sqrt(len2);
    float nx = corr_x * inv_len;
    float ny = corr_y * inv_len;
    float vn = b.vx * nx + b.vy * ny;

    if (vn < 0.0f)
    {
        b.vx -= (1.0f + g_config.bounce) * vn * nx;
        b.vy -= (1.0f + g_config.bounce) * vn * ny;
        float vt_x = b.vx - (b.vx * nx + b.vy * ny) * nx;
        float vt_y = b.vy - (b.vx * nx + b.vy * ny) * ny;
        b.vx = (b.vx - vt_x) + vt_x * g_config.wall_friction;
        b.vy = (b.vy - vt_y) + vt_y * g_config.wall_friction;
    }
}

static void update_window_motion_for_physics(float dt)
{
    for (auto &item : g_windows)
    {
        WindowRecord *w = item.get();

        if (!w || !w->alive || !IsWindow(w->hwnd) || IsIconic(w->hwnd))
            continue;

        RECT now_rect = effective_rect(*w);

        if (!w->has_previous_physics_rect)
        {
            w->previous_physics_rect = now_rect;
            w->motion_old_rect = now_rect;
            w->has_previous_physics_rect = true;
            w->delta_x = w->delta_y = 0.0f;
            w->velocity_x = w->velocity_y = 0.0f;
            continue;
        }

        RECT old_rect_for_motion = w->previous_physics_rect;
        w->motion_old_rect = old_rect_for_motion;
        float dx = rect_center_x(now_rect) - rect_center_x(old_rect_for_motion);
        float dy = rect_center_y(now_rect) - rect_center_y(old_rect_for_motion);
        clamp_vec_length(dx, dy, g_config.max_window_delta);
        w->delta_x = dx;
        w->delta_y = dy;

        if (dt > 0.00001f)
        {
            float vx = dx / dt;
            float vy = dy / dt;
            clamp_vec_length(vx, vy, g_config.max_window_speed);
            w->velocity_x = w->velocity_x * 0.65f + vx * 0.35f;
            w->velocity_y = w->velocity_y * 0.65f + vy * 0.35f;
        }
        else
        {
            w->velocity_x = 0.0f;
            w->velocity_y = 0.0f;
        }

        w->previous_physics_rect = now_rect;
    }
}

static void carry_balls_with_windows(const DomainSnapshot &domain)
{
    if (g_config.window_carry <= 0.0f && g_config.window_velocity_carry <= 0.0f)
        return;

    for (Ball &b : g_balls)
    {
        float carry_x = 0.0f;
        float carry_y = 0.0f;
        float vel_x = 0.0f;
        float vel_y = 0.0f;
        int count = 0;

        for (const auto &item : g_windows)
        {
            const WindowRecord *w = item.get();

            if (!w || !w->alive || !IsWindow(w->hwnd) || IsIconic(w->hwnd))
                continue;

            RECT now_rect = effective_rect(*w);
            RECT old_rect = w->has_previous_physics_rect ? w->motion_old_rect : now_rect;

            if (rect_contains_inset(now_rect, b.x, b.y, b.radius) ||
                rect_contains_inset(old_rect, b.x, b.y, b.radius))
            {
                carry_x += w->delta_x;
                carry_y += w->delta_y;
                vel_x += w->velocity_x;
                vel_y += w->velocity_y;
                ++count;
            }
        }

        if (count > 0)
        {
            float inv = 1.0f / count;
            b.x += carry_x * (g_config.window_carry * inv);
            b.y += carry_y * (g_config.window_carry * inv);
            b.vx += vel_x * (g_config.window_velocity_carry * inv);
            b.vy += vel_y * (g_config.window_velocity_carry * inv);
            project_ball_into_domain(b, domain);
        }
    }
}

static void apply_pair_forces(float dt)
{
    SpatialGrid grid;
    grid.reserve(g_balls.size() * 2);

    float min_dist_global = g_config.ball_radius * 2.0f + g_config.ball_gap;
    float cell_size = std::max(g_config.attraction_radius, min_dist_global + 2.0f);
    float inv = 1.0f / cell_size;

    for (size_t i = 0; i < g_balls.size(); ++i)
    {
        int cx = static_cast<int>(g_balls[i].x * inv);
        int cy = static_cast<int>(g_balls[i].y * inv);
        grid[make_cell_key(cx, cy)].push_back(static_cast<int>(i));
    }

    float attraction_radius = std::max(g_config.attraction_radius, min_dist_global + 1.0f);
    float attract_r2 = attraction_radius * attraction_radius;

    for (size_t i = 0; i < g_balls.size(); ++i)
    {
        Ball &a = g_balls[i];
        int base_x = static_cast<int>(a.x * inv);
        int base_y = static_cast<int>(a.y * inv);
        int used_neighbors = 0;
        bool neighbor_limit_reached = false;

        for (int oy = -1; oy <= 1 && !neighbor_limit_reached; ++oy)
        {
            for (int ox = -1; ox <= 1 && !neighbor_limit_reached; ++ox)
            {
                auto it = grid.find(make_cell_key(base_x + ox, base_y + oy));

                if (it == grid.end())
                    continue;

                for (int j : it->second)
                {
                    if (j <= static_cast<int>(i))
                        continue;

                    Ball &b = g_balls[j];
                    float dx = b.x - a.x;
                    float dy = b.y - a.y;
                    float d2 = dx * dx + dy * dy;

                    if (d2 <= 0.0001f || d2 > attract_r2)
                        continue;

                    float dist = std::sqrt(d2);
                    float min_dist = a.radius + b.radius + g_config.ball_gap;

                    if (dist <= min_dist)
                        continue;

                    float nx = dx / dist;
                    float ny = dy / dist;
                    float denom = std::max(0.001f, attraction_radius - min_dist);
                    float x = std::clamp((dist - min_dist) / denom, 0.0f, 1.0f);
                    float profile = std::sin(k_pi * x);
                    float dv_mag = std::min(g_config.attraction_strength * profile * dt, g_config.max_attraction_impulse);

                    a.vx += nx * dv_mag;
                    a.vy += ny * dv_mag;
                    b.vx -= nx * dv_mag;
                    b.vy -= ny * dv_mag;

                    float rvx = b.vx - a.vx;
                    float rvy = b.vy - a.vy;
                    float damp = g_config.pair_damping * profile;

                    a.vx += rvx * damp;
                    a.vy += rvy * damp;
                    b.vx -= rvx * damp;
                    b.vy -= rvy * damp;

                    if (++used_neighbors >= g_config.max_neighbors && g_config.max_neighbors > 0)
                    {
                        neighbor_limit_reached = true;
                        break;
                    }
                }
            }
        }
    }
}

static void separate_overlapping_balls(const DomainSnapshot &domain)
{
    float min_dist_global = g_config.ball_radius * 2.0f + g_config.ball_gap;
    float cell_size = min_dist_global + 2.0f;
    float inv = 1.0f / cell_size;

    SpatialGrid grid;
    grid.reserve(g_balls.size() * 2);

    for (int iter = 0; iter < g_config.separation_iterations; ++iter)
    {
        grid.clear();

        for (size_t i = 0; i < g_balls.size(); ++i)
        {
            int cx = static_cast<int>(g_balls[i].x * inv);
            int cy = static_cast<int>(g_balls[i].y * inv);
            grid[make_cell_key(cx, cy)].push_back(static_cast<int>(i));
        }

        for (size_t i = 0; i < g_balls.size(); ++i)
        {
            Ball &a = g_balls[i];
            int base_x = static_cast<int>(a.x * inv);
            int base_y = static_cast<int>(a.y * inv);

            for (int oy = -1; oy <= 1; ++oy)
            {
                for (int ox = -1; ox <= 1; ++ox)
                {
                    auto it = grid.find(make_cell_key(base_x + ox, base_y + oy));

                    if (it == grid.end())
                        continue;

                    for (int j : it->second)
                    {
                        if (j <= static_cast<int>(i))
                            continue;

                        Ball &b = g_balls[j];
                        float dx = b.x - a.x;
                        float dy = b.y - a.y;
                        float d2 = dx * dx + dy * dy;
                        float min_dist = a.radius + b.radius + g_config.ball_gap;

                        if (d2 >= min_dist * min_dist)
                            continue;

                        float dist = 0.0f;
                        float nx = 1.0f;
                        float ny = 0.0f;

                        if (d2 <= 0.000001f)
                        {
                            float angle = ((i * 92837111u + j * 689287499u) & 1023u) * (k_pi * 2.0f / 1023.0f);
                            nx = std::cos(angle);
                            ny = std::sin(angle);
                            dist = 0.001f;
                        }
                        else
                        {
                            dist = std::sqrt(d2);
                            nx = dx / dist;
                            ny = dy / dist;
                        }

                        float penetration = min_dist - dist;
                        float corr = 0.5f * g_config.separation_stiffness * penetration;
                        a.x -= nx * corr;
                        a.y -= ny * corr;
                        b.x += nx * corr;
                        b.y += ny * corr;
                    }
                }
            }
        }

        for (Ball &b : g_balls)
            project_ball_into_domain(b, domain);
    }
}

static void physics_step(float frame_dt)
{
    DomainSnapshot domain = build_domain_snapshot();
    if (domain.rects.empty() || g_balls.empty())
        return;

    float total_dt = std::clamp(frame_dt, 1.0f / 500.0f, 1.0f / 24.0f);
    update_window_motion_for_physics(total_dt);
    carry_balls_with_windows(domain);

    int substeps = std::max(1, g_config.substeps);
    float dt = total_dt / substeps;

    for (int s = 0; s < substeps; ++s)
    {
        domain = build_domain_snapshot();
        if (domain.rects.empty())
            return;

        float damp = std::pow(g_config.damping, dt * 60.0f);
        for (Ball &b : g_balls)
        {
            b.vy += g_config.gravity * dt;
            b.vx *= damp;
            b.vy *= damp;
            limit_ball_speed(b);
        }

        apply_pair_forces(dt);

        for (Ball &b : g_balls)
        {
            b.prev_x = b.x;
            b.prev_y = b.y;
            b.x += b.vx * dt;
            b.y += b.vy * dt;
            project_ball_into_domain(b, domain);
        }

        separate_overlapping_balls(domain);

        for (Ball &b : g_balls)
        {
            b.vx = (b.x - b.prev_x) / dt;
            b.vy = (b.y - b.prev_y) / dt;
            limit_ball_speed(b);
        }
    }
}

void init_balls_in_domain(const DomainSnapshot &domain)
{
    g_balls.clear();
    g_balls.reserve(g_config.ball_count);

    if (domain.rects.empty())
        return;

    RECT bounds = domain_bounds(domain);
    float min_x = bounds.left + g_config.ball_radius + 1.0f;
    float max_x = bounds.right - g_config.ball_radius - 1.0f;
    float min_y = bounds.top + g_config.ball_radius + 1.0f;
    float max_y = bounds.bottom - g_config.ball_radius - 1.0f;

    if (max_x <= min_x || max_y <= min_y)
        return;

    uint32_t state = 0xA341316Cu;
    int attempts = 0;

    while (static_cast<int>(g_balls.size()) < g_config.ball_count && attempts < g_config.ball_count * 200)
    {
        ++attempts;
        float x = min_x + next01(state) * (max_x - min_x);
        float y = min_y + next01(state) * (max_y - min_y);

        if (!point_inside_inset_domain(x, y, g_config.ball_radius + 1.0f, domain))
            continue;

        Ball b {};
        b.x = x;
        b.y = y;
        b.prev_x = x;
        b.prev_y = y;
        b.radius = g_config.ball_radius;
        b.vx = (next01(state) - 0.5f) * 12.0f;
        b.vy = (next01(state) - 0.5f) * 12.0f;
        g_balls.push_back(b);
    }
}

void run_physics_to_now()
{
    uint64_t now = GetTickCount64();
    if (g_last_tick_ms == 0)
    {
        g_last_tick_ms = now;
        return;
    }

    float elapsed = (now - g_last_tick_ms) / 1000.0f;
    g_last_tick_ms = now;
    elapsed = std::clamp(elapsed, 0.0f, g_config.max_accumulated_time);
    g_accumulator += elapsed;

    int steps = 0;
    while (g_accumulator >= g_config.fixed_dt && steps < 3)
    {
        physics_step(g_config.fixed_dt);
        g_accumulator -= g_config.fixed_dt;
        ++steps;
    }

    if (steps == 3 && g_accumulator > g_config.fixed_dt)
        g_accumulator = 0.0f;
}

}
