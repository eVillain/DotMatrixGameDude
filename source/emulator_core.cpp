#include "emulator_core.h"
#include "cart.h"
#include "cpu.h"
#include "cpu_instructions.h"
#include "memory.h"
#include "ppu.h"
#include "joypad.h"
#include "timer.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>

gfx_context* vram_debug_ctx = nullptr;
gfx_context* render_ctx = nullptr;

uint32_t core_frame_counter = 0;
uint32_t core_clock_counter = 0;
std::chrono::system_clock::time_point time_prev_frame;
bool core_quit_requested = false;
bool core_run_as_fast_as_possible = true;

void core_execute_clocks(uint32_t clocks_to_execute);
void core_init_gfx_contexts();
void core_on_key_press(SDL_Keycode sym, bool down);
void core_on_frame();

int core_init()
{
#if CORE_RENDER_GRAPHICS
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        printf("Unable to initialize SDL\n");
        return -1;
    }
#else
    if (SDL_Init(SDL_INIT_EVENTS) != 0)
    {
        printf("Unable to initialize SDL\n");
        return -1;
    }
#endif
    core_init_gfx_contexts();

#if CORE_LOAD_BOOT_ROM
    if (!cart_load_boot_rom("dmg_boot.bin"))
    {
        return -1;
    }
    memory_boot_rom_mapped = true;
#endif

    if (!cart_open_file())
    {
        return -1;
    }
    cart_print_info();

#if CORE_RENDER_GRAPHICS
    SDL_RaiseWindow(render_ctx->window);
#endif

    ppu_init();
#if CORE_LOAD_BOOT_ROM
    timer_init(false);
#else
    timer_init(true);
#endif
    // TODO: APU init here

    return 0;
}

void core_run()
{
    memset(memory, 0, MEMORY_SIZE);
#if CORE_LOAD_BOOT_ROM
    cpu_reset(false);
    ppu_reset(false);
#else
    cpu_reset(true);
    ppu_reset(true);
#endif
    // Set up initial timer for frame time calculation
    time_prev_frame = std::chrono::system_clock::now();

    while (!core_quit_requested)
    {
        // One frame consists of 70224 clock ticks
        const uint32_t FRAME_CLOCKS = 70224;
        core_execute_clocks(FRAME_CLOCKS);

#if CORE_RENDER_GRAPHICS
        core_on_frame();
#endif
    }
}

void core_shutdown()
{
#if CORE_RENDER_DEBUG
    gfx_destroy(vram_debug_ctx);
#endif
#if CORE_RENDER_GRAPHICS
    gfx_destroy(render_ctx);
#endif
}

void core_execute_clocks(uint32_t clocks_to_execute)
{    
    cpu_tick_clocks(clocks_to_execute);
}

void core_advance_cpu_clocks(uint8_t clocks)
{
    const bool lcd_and_ppu_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
    if (lcd_and_ppu_enabled)
    {
        ppu_advance_clocks(clocks);
    }
    timer_advance_clocks(clocks);
    core_clock_counter += clocks;
}

void core_on_frame()
{
#if CORE_RENDER_GRAPHICS
    while (SDL_PollEvent(&render_ctx->event))
    {
        switch (render_ctx->event.type)
        {
        case SDL_KEYDOWN:
            core_on_key_press(render_ctx->event.key.keysym.sym, true);
            break;

        case SDL_KEYUP:
            core_on_key_press(render_ctx->event.key.keysym.sym, false);
            break;

        case SDL_WINDOWEVENT:
            if (render_ctx->event.window.event == SDL_WINDOWEVENT_CLOSE)
                core_quit_requested = true;
            break;

        case SDL_QUIT:
            core_quit_requested = true;
            break;

        default:
            break;
        }
    }
#endif
#if  CORE_RENDER_DEBUG
    if (SDL_PollEvent(&vram_debug_ctx->event) &&
        vram_debug_ctx->event.type == SDL_WINDOWEVENT &&
        vram_debug_ctx->event.window.event == SDL_WINDOWEVENT_CLOSE)
    {
        core_quit_requested = true;
    }
#endif

    if (!core_run_as_fast_as_possible)
    {
        auto time_now = std::chrono::system_clock::now();
        auto time_elapsed = time_now - time_prev_frame;
        auto elapsed_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(time_elapsed);
        auto sleep_time = (CPU_FRAME_TIME_NS / 2) - elapsed_ns.count();
        //printf("Core Frame time: %f ms, sleep %f ms\n", (double)elapsed_ns.count() / 1000000.0, (double)sleep_time / 1000000.0);
        time_prev_frame = std::chrono::system_clock::now();
        if (sleep_time <= 0) return;
        std::this_thread::sleep_for(std::chrono::nanoseconds(sleep_time));
    }
}

void core_init_gfx_contexts()
{
#if CORE_RENDER_DEBUG
    vram_debug_ctx = gfx_init(VRAM_DEBUG_WIDTH, VRAM_DEBUG_HEIGHT);
    gfx_clear(vram_debug_ctx, COLOR_BLACK);
    gfx_update(vram_debug_ctx);
#endif
#if CORE_RENDER_GRAPHICS
    render_ctx = gfx_init(LCD_PIXELS_WIDTH * PPU_RENDER_SCALE, LCD_PIXELS_HEIGHT * PPU_RENDER_SCALE);
    gfx_clear(render_ctx, COLOR_BLACK);
    gfx_update(render_ctx);
#endif
}

void core_on_key_press(SDL_Keycode sym, bool down)
{
    switch (sym)
    {
    case SDLK_RETURN:
        on_joypad_button_start(down);
        break;
    case SDLK_SPACE:
        on_joypad_button_select(down);
        break;
    case SDLK_a:
        on_joypad_button_a(down);
        break;
    case SDLK_s:
        on_joypad_button_b(down);
        break;
    case SDLK_RIGHT:
        on_joypad_dpad_right(down);
        break;
    case SDLK_LEFT:
        on_joypad_dpad_left(down);
        break;
    case SDLK_UP:
        on_joypad_dpad_up(down);
        break;
    case SDLK_DOWN:
        on_joypad_dpad_down(down);
        break;
    case SDLK_b:
        cpu_debug_instructions = true;
        break;
    default:
        break;
    }
}