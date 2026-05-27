#pragma once

#include <cstdint>

#include "domain.hpp"

namespace mws
{

extern uint64_t g_last_tick_ms;

void init_balls_in_domain(const DomainSnapshot &domain);

void run_physics_to_now();

}
