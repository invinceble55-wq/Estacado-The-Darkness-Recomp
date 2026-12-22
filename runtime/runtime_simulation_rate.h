#pragma once

// World updates per second (display.simulation_rate; runtime_rate_hooks.cpp).
// The title reads its rate from an option (SERVER_REFRESHRATE) that its own
// data never sets, uses 30, and derives nearly everything from the step it
// computes from it. Call once, before the title runs.

#include <cstdint>

void ConfigureRuntimeSimulationRate(uint32_t rate);
