#pragma once

#define SDL_MAIN_HANDLED
#include <SDL.h>

struct gfx_context
{
    SDL_Window* window;
    SDL_Renderer* renderer;
    SDL_Event event;

    SDL_Texture* texture;
};

gfx_context* gfx_init(unsigned int width, unsigned int height);
void gfx_clear(gfx_context*, SDL_Color);
void gfx_putpixel(gfx_context*, unsigned int, unsigned int, SDL_Color);
void gfx_update(gfx_context*);
void gfx_destroy(gfx_context*);

#define COLOR_BLACK { 0, 0, 0, 0 }
#define COLOR_WHITE { 255, 255, 255, 255 }
#define COLOR_RED { 255, 0, 0, 0 }
#define COLOR_GREEN { 0, 255, 0, 0 }
#define COLOR_BLUE { 0, 0, 255, 0 }
