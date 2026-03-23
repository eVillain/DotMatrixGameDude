#pragma once
#include "gfx.h"

#define CORE_LOAD_BOOT_ROM 0
#define CORE_RENDER_GRAPHICS 1
#define CORE_RENDER_DEBUG 1

extern gfx_context* vram_debug_ctx;
extern gfx_context* render_ctx;
extern uint32_t core_clock_counter;

/*
	The Game Boy CPU and PPU run in parallel.
	The 4.2 MHz master clock is also the dot clock.
	It's divided by 2 to form the PPU's 2.1 MHz memory access clock,
	and divided by 4 to form a multi-phase 1.05 MHz clock used by the CPU.
*/

int core_init();
void core_run();
void core_shutdown();

// called by CPU to move core clock forward
void core_advance_cpu_clocks(uint8_t clocks);