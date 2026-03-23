#include "ppu.h"
#include "constants.h"
#include "memory.h"
#include "gfx.h"
#include "interrupts.h"
#include "emulator_core.h"
#include "cpu.h"
#include <iostream>

constexpr uint32_t PPU_SCANLINE_DOTS = 114 * 4;
constexpr uint32_t PPU_SCANLINES = 154;
constexpr uint32_t PPU_CLOCK_TIMING = PPU_SCANLINE_DOTS * PPU_SCANLINES;
//constexpr uint16_t LCD_CONTROL_ADDRESS = 0xFF40;
//constexpr uint16_t LCD_STAT_ADDRESS = 0xFF41;
//constexpr uint16_t LCD_Y_COORD_ADDRESS = 0xFF44;
//constexpr uint16_t LCD_Y_COMPARE_ADDRESS = 0xFF45;
constexpr uint16_t OBJECT_ATTRIBUTE_ADDRESS = 0xFE00;
constexpr uint8_t PPU_CLOCK_MULTIPLIER = 4;
constexpr uint32_t BACKGROUND_CACHE_WIDTH = 256;
constexpr uint32_t BACKGROUND_CACHE_HEIGHT = 256;

extern gfx_context* vram_debug_ctx;
extern gfx_context* render_ctx;
lcd_registers* ppu_lcd_registers = (lcd_registers*)(memory + 0xFF40);
uint8_t frame_pixels[LCD_PIXELS_WIDTH * LCD_PIXELS_HEIGHT];
uint8_t sprite_palette_0[4] = { 0, 1, 2, 3 };
uint8_t sprite_palette_1[4] = { 0, 1, 2, 3 };
uint8_t background_palette[4] = { 0, 1, 2, 3 };
uint16_t ppu_scanline_dot = 0;
uint32_t ppu_frames_rendered = 0;
uint8_t pixel_buffer[8] = { 0,0,0,0,0,0,0,0 };
bool ppu_current_scanline_drawn = false;

const SDL_Color gfx_gb_colors[4] = {
	{ 185, 200, 90, 255 },
	{ 131, 145, 0, 255 },
	{ 74, 82, 4, 255 },
	{ 40, 44, 4, 255 },
};
const SDL_Color gfx_gb_colors_grey[4] = {
	{ 200, 200, 200, 255 },
	{ 145, 145, 145, 255 },
	{ 82, 82, 82, 255 },
	{ 44, 44, 44, 255 },
};
const SDL_Color gfx_gb_color_lcd_lit = { 223, 230, 179, 255 };

void extract_palette(uint16_t address, uint8_t* palette);
void ppu_render_current_line();
void ppu_check_ly_compare();
void ppu_check_stat_signal();
void render_vram_debug(void* pixels, int pitch);
void render_background_debug(void* pixels, int pitch);
void render_window_debug(void* pixels, int pitch);
void render_screen_extents_debug(void* pixels);
void render_sprites_debug(void* pixels, int pitch);

void ppu_init()
{
	memset(frame_pixels, 0, LCD_PIXELS_WIDTH * LCD_PIXELS_HEIGHT);
}

void ppu_reset(bool skip_boot_rom)
{
	memory[ADDR_IO_PPU_LCDC] = skip_boot_rom ? 0x91 : 0x00;
	memory[ADDR_IO_PPU_LCDS] = skip_boot_rom ? 0x85 : 0x00;
	ppu_scanline_dot = 0;
	ppu_lcd_registers->ly = 0;
	ppu_lcd_registers->control = skip_boot_rom ? 0x91 : 0x00;
	ppu_lcd_registers->bgp = skip_boot_rom ? 0xFC : 0x00;
	ppu_lcd_registers->obp0 = skip_boot_rom ? 0xFF : 0x00;
	ppu_lcd_registers->obp1 = skip_boot_rom ? 0xFF : 0x00;
	ppu_lcd_registers->status = skip_boot_rom ? 0x01 : 0x00;
	ppu_current_scanline_drawn = 0;
	ppu_scanline_dot = skip_boot_rom ? 456 - 8 : 0; // unverified
}

void ppu_advance_clocks(const uint8_t clocks)
{
	ppu_scanline_dot += clocks;

	const uint8_t ppu_mode = ppu_get_lcd_mode();
	uint8_t new_mode = ppu_mode;

	if (ppu_mode == LCDS_MODE_2_OAM_SEARCH)
	{
		if (ppu_scanline_dot >= 82)
		{
			new_mode = LCDS_MODE_3_DRAWING;
		}
	}
	else if (ppu_mode == LCDS_MODE_3_DRAWING)
	{
		if (ppu_scanline_dot >= 252)
		{
			ppu_render_current_line();
			new_mode = LCDS_MODE_0_H_BLANK;
			ppu_current_scanline_drawn = true;
		}
	}
	else if (ppu_mode == LCDS_MODE_0_H_BLANK)
	{
		if (ppu_current_scanline_drawn == false)
		{
			if (ppu_scanline_dot >= 4)
			{
				if (ppu_lcd_registers->ly == 144)
				{
					new_mode = LCDS_MODE_1_V_BLANK;
					interrupt_raise_flag(INTERRUPT_FLAG_VBLANK);
				}
				else
				{
					new_mode = LCDS_MODE_2_OAM_SEARCH;
					ppu_check_ly_compare();
				}
			}
		}
		else
		{
			if (ppu_scanline_dot >= 456)
			{
				ppu_scanline_dot -= 456;

				ppu_lcd_registers->ly++;
				ppu_current_scanline_drawn = false;

				if (ppu_lcd_registers->ly == 144)
				{
					ppu_check_ly_compare();
				}
			}
		}
	}
	else if (ppu_mode == LCDS_MODE_1_V_BLANK)
	{
		if (ppu_scanline_dot >= 456)
		{
			ppu_scanline_dot -= 456;

			ppu_lcd_registers->ly++;

			ppu_check_ly_compare();

			if (ppu_lcd_registers->ly == 153)
			{
				// 8 clocks this scanline
				ppu_scanline_dot += (456 - 8);
			}
			else if (ppu_lcd_registers->ly == 154)
			{
				ppu_lcd_registers->ly = 0;
#if CORE_RENDER_GRAPHICS
				render_frame();
#endif
#if CORE_RENDER_DEBUG
				render_debug();
#endif

				// 456 - 8 cycles left of vblank...
				ppu_scanline_dot += 8;
			}

			if (ppu_lcd_registers->ly == 0)
			{
				new_mode = LCDS_MODE_2_OAM_SEARCH;
			}

			ppu_check_ly_compare();
		}
	}

	const uint8_t prev_lcd_status = memory[ADDR_IO_PPU_LCDS]; // 0xFF41
	const uint8_t new_lcd_status = (prev_lcd_status & 0b11111100) | new_mode;
	memory[ADDR_IO_PPU_LCDS] = new_lcd_status;

	if (new_mode != ppu_mode)
	{
		ppu_check_stat_signal();
	}
}

void ppu_check_stat_signal()
{
	const bool lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
	if (!lcd_enabled)
	{
		interrupt_stat_signal = false;
		return;
	}
	// LCD Status mode interrupt triggers
	const uint8_t ppu_mode = ppu_get_lcd_mode();
	const uint8_t lcd_status = memory[ADDR_IO_PPU_LCDS]; // 0xFF41
	const uint8_t ly_compare = memory[ADDR_IO_PPU_LYC];
	const bool interrupt_enable_lyc = CHECK_BIT(lcd_status, 6);
	const bool interrupt_enable_oam = CHECK_BIT(lcd_status, 5);
	const bool interrupt_enable_vbl = CHECK_BIT(lcd_status, 4);
	const bool interrupt_enable_hbl = CHECK_BIT(lcd_status, 3);
	if (((ppu_lcd_registers->ly == ly_compare) && interrupt_enable_lyc) ||
		(ppu_mode == LCDS_MODE_2_OAM_SEARCH && interrupt_enable_oam) ||
		(ppu_mode == LCDS_MODE_0_H_BLANK && interrupt_enable_hbl) ||
		(ppu_mode == LCDS_MODE_1_V_BLANK && (interrupt_enable_vbl || interrupt_enable_oam)))
	{
		interrupt_stat_signal = true;
		interrupt_raise_flag(INTERRUPT_FLAG_STAT);
	}
}

void ppu_check_ly_compare()
{
	const bool lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
	const uint8_t ly_compare = memory[ADDR_IO_PPU_LYC];
	if (lcd_enabled && ppu_lcd_registers->ly == ly_compare)
	{
		ppu_lcd_registers->status |= LCDS_LY_EQUALS_LYC;
	}
	else
	{
		ppu_lcd_registers->status &= ~LCDS_LY_EQUALS_LYC;
	}
}

uint8_t ppu_get_lcd_mode()
{
	return (ppu_lcd_registers->status & 0b00000011);
}

void ppu_on_lyc_write(const uint8_t value)
{
	memory[0xFF45] = value;

	const bool lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
	if (lcd_enabled)
	{
		ppu_check_ly_compare();
		ppu_check_stat_signal();
		cpu_break_loop = true;
	}
}

void ppu_on_lcd_control_write(const uint8_t value)
{
	const bool prev_lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
	ppu_lcd_registers->control = value;
	const bool new_lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
	if (new_lcd_enabled != prev_lcd_enabled) // LCD got enabled/disabled
	{
		ppu_scanline_dot = 0;
		memory[ADDR_IO_PPU_LY] = 0;
		memory[ADDR_IO_PPU_LCDS] &= 0b11111100; // Mode is now 0

		if (new_lcd_enabled)
		{
			memory[ADDR_IO_PPU_LCDS] |= 1; // Mode is now 1
		}

		ppu_check_stat_signal();
	}
	cpu_break_loop = true;
}

uint8_t get_pixel_window(uint8_t pixel_x, uint8_t pixel_y)
{
	const bool enable_window_flag = CHECK_BIT(ppu_lcd_registers->control, 5);
	if (!enable_window_flag)
		return 0;
	const uint8_t wx = ppu_lcd_registers->wx;
	const uint8_t wy = ppu_lcd_registers->wy;
	//if (wx >= 166 || wy > 143)
	//	return 0;
	//if (pixel_x < (wx - 7) || pixel_y < wy)
	//	return 0;

	const bool tile_map_data_area_window_flag = CHECK_BIT(ppu_lcd_registers->control, 6);
	const uint8_t* tile_map_data_window = memory + (tile_map_data_area_window_flag ? 0x9C00 : 0x9800);
	const bool tile_data_area_flag = CHECK_BIT(ppu_lcd_registers->control, 4);
	const uint8_t* tile_data = memory + (tile_data_area_flag ? 0x8000 : 0x9000);

	// extract window pixel value
	//const uint8_t window_pixel_x = pixel_x - (wx-7);
	//const uint8_t window_pixel_y = pixel_y - wy;
	//const uint8_t window_tile_x = window_pixel_x / 8;
	//const uint8_t window_tile_y = window_pixel_y / 8;
	//const uint8_t row = window_pixel_y - (window_tile_y * 8);
	//const uint8_t column = window_pixel_x - (window_tile_x * 8);
	//const uint8_t tile_index_u = tile_map_data_window[(window_tile_y * 32) + window_tile_x];
	//const int32_t tile_index = tile_map_data_area_window_flag ? tile_index_u : (int8_t)tile_index_u;
	//const int32_t tile_data_offset = tile_index * 16;

	// Calculate which tile and which pixel in tile we want
	const uint8_t tile_y = pixel_y / 8;
	const uint8_t tile_x = pixel_x / 8;
	const uint8_t row = pixel_y - (tile_y * 8);
	const uint8_t column = pixel_x - (tile_x * 8);
	// Read tile pixel data
	const uint8_t tile_index_u = tile_map_data_window[(tile_y * 32) + tile_x];
	const int32_t tile_index = tile_data_area_flag ? tile_index_u : (int8_t)tile_index_u;
	const int32_t tile_data_offset = tile_index * 16;

	const int32_t window_pixel_address = tile_data_offset + (row * 2);
	const uint8_t* pixel_data = tile_data + window_pixel_address;

	// Extract both pixel bits, bits are interleaved in 2 bytes
	const uint8_t right_bit = (pixel_data[0] & (0b10000000 >> column)) >> (7 - column);
	const uint8_t left_bit = (pixel_data[1] & (0b10000000 >> column)) >> (7 - column);
	const uint8_t pixel_value_bg = ((left_bit << 1) | right_bit);
	return pixel_value_bg;
}

uint8_t get_pixel_bg(uint8_t pixel_x, uint8_t pixel_y)
{
	// Figure out data addresses
	const bool tile_data_area_flag = CHECK_BIT(ppu_lcd_registers->control, 4);
	const bool tile_map_data_area_flag = CHECK_BIT(ppu_lcd_registers->control, 3);
	const uint8_t* tile_data = memory + (tile_data_area_flag ? 0x8000 : 0x9000);
	const uint8_t* tile_map_data = memory + (tile_map_data_area_flag ? 0x9C00 : 0x9800);
	// Calculate which tile and which pixel in tile we want
	const uint8_t tile_y = pixel_y / 8;
	const uint8_t tile_x = pixel_x / 8;
	const uint8_t row = pixel_y - (tile_y * 8);
	const uint8_t column = pixel_x - (tile_x * 8);
	// Read tile pixel data
	const uint8_t tile_index_u = tile_map_data[(tile_y * 32)+ tile_x];
	const int32_t tile_index = tile_data_area_flag ? tile_index_u : (int8_t)tile_index_u;
	const int32_t tile_data_offset = tile_index * 16;
	const int32_t pixel_data_address = tile_data_offset + (row * 2);
	const uint8_t* pixel_data = tile_data + pixel_data_address;
	// Extract both pixel bits, bits are interleaved in 2 bytes
	const uint8_t right_bit = (pixel_data[0] & (0b10000000 >> column)) >> (7 - column);
	const uint8_t left_bit = (pixel_data[1] & (0b10000000 >> column)) >> (7 - column);
	const uint8_t pixel_value_bg = ((left_bit << 1) | right_bit);
	return pixel_value_bg;
}

uint8_t get_pixel_sprite(uint8_t pixel_x, uint8_t pixel_y, bool& last_sprite_under_bg, bool& last_sprite_used_palette_1)
{
	uint8_t output_pixel = 0;
	const uint8_t* tile_data = memory + 0x8000;
	const uint8_t* oem_sprite_data = (memory + OBJECT_ATTRIBUTE_ADDRESS);
	const bool double_height_sprites = CHECK_BIT(ppu_lcd_registers->control, 2);
	const uint8_t sprite_height = double_height_sprites ? 16 : 8;
	uint8_t left_most_sprite_x = 168;
	for (uint8_t index = 0; index < 40; index++) // Up to 40 sprites can be visible
	{
		const uint8_t attribute_data_index = index * 4;
		const object_attribute_data* sprite = (object_attribute_data*)(oem_sprite_data + attribute_data_index);
		//const bool sprite_off_screen = (sprite->pos_y < 8 || sprite->pos_y >= 160 || sprite->pos_x == 0 || sprite->pos_x >= 168);
		//if (sprite_off_screen)
		//	continue;
		const int16_t pos_x = sprite->pos_x - 8;
		if (pos_x > pixel_x || pos_x + 7 < pixel_x)
			continue;
		const int16_t pos_y = sprite->pos_y - 16;
		if (pos_y > pixel_y || pos_y + (sprite_height-1) < pixel_y)
			continue;

		//if (sprite->pos_x > left_most_sprite_x)
		//	continue; // Not left-most sprite covering current pixel
		//left_most_sprite_x = sprite->pos_x;

		const bool draw_sprite_under_bg = CHECK_BIT(sprite->flags, 7);
		last_sprite_under_bg = draw_sprite_under_bg;

		// sprite data position is at bottom-right of sprite
		const bool flip_y = CHECK_BIT(sprite->flags, 6);
		const bool flip_x = CHECK_BIT(sprite->flags, 5);
		
		const uint8_t row = flip_y ? (sprite_height - 1) - (pixel_y - pos_y) : pixel_y - pos_y;
		const uint8_t column = flip_x ? 7 - (pixel_x - pos_x) : pixel_x - pos_x;

		const uint16_t tile_data_offset = (uint16_t)sprite->tile_id * 16;
		const uint16_t pixel_data_address = tile_data_offset + (row * 2);
		const uint8_t* pixel_data = tile_data + pixel_data_address;
		// Extract both pixel bits, bits are interleaved in 2 bytes
		const uint8_t right_bit = (pixel_data[0] & (0b10000000 >> column)) >> (7 - column);
		const uint8_t left_bit = (pixel_data[1] & (0b10000000 >> column)) >> (7 - column);
		const uint8_t potential_pixel = ((left_bit << 1) | right_bit);
		if (potential_pixel)
		{
			output_pixel = potential_pixel;
			const bool sprite_uses_palette_1 = CHECK_BIT(sprite->flags, 4);
			last_sprite_used_palette_1 = sprite_uses_palette_1;
		}
	}
	return output_pixel;
}

void ppu_render_current_line()
{
	const bool lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);
	if (!lcd_enabled)
	{
		return;
	}
	extract_palette(0xFF47, background_palette);
	extract_palette(0xFF48, sprite_palette_0);
	extract_palette(0xFF49, sprite_palette_1);

	const bool enable_window_flag = CHECK_BIT(ppu_lcd_registers->control, 5);
	const bool enable_sprites_flag = CHECK_BIT(ppu_lcd_registers->control, 1);
	const bool enable_bg_or_window_flag = CHECK_BIT(ppu_lcd_registers->control, 0);

	// Output one pixel at a time
	for (uint8_t pixel_x = 0; pixel_x < LCD_PIXELS_WIDTH; pixel_x++)
	{
		uint8_t pixel_value_bg = 0;
		if (enable_bg_or_window_flag)
		{
			const uint8_t scx = ppu_lcd_registers->scx;
			const uint8_t scy = ppu_lcd_registers->scy;
			const uint8_t wx = ppu_lcd_registers->wx;
			const uint8_t wy = ppu_lcd_registers->wy;
			const uint8_t bg_pixel_x = scx + pixel_x;
			const uint8_t bg_pixel_y = scy + ppu_lcd_registers->ly;
			if (enable_window_flag && pixel_x >= wx - 7 && ppu_lcd_registers->ly >= wy)
			{
				pixel_value_bg = get_pixel_window(pixel_x, ppu_lcd_registers->ly + 120);
			}
			else
			{
				// extract bg pixel value
				pixel_value_bg = get_pixel_bg(bg_pixel_x, bg_pixel_y);
			}
		}

		uint8_t pixel_value_sprite = 0;
		uint8_t paletted_pixel_value_sprite = 0;
		bool last_sprite_under_bg = false;
		if (enable_sprites_flag)
		{
			// extract sprite pixel value
			bool last_sprite_used_palette_1 = false;
			pixel_value_sprite = get_pixel_sprite(pixel_x, ppu_lcd_registers->ly, last_sprite_under_bg, last_sprite_used_palette_1);
			paletted_pixel_value_sprite = last_sprite_used_palette_1 ? sprite_palette_1[pixel_value_sprite] : sprite_palette_0[pixel_value_sprite];
		}
		const uint8_t paletted_pixel_value_bg = background_palette[pixel_value_bg];

		// output combined pixel value
		const uint16_t screen_index = (ppu_lcd_registers->ly * 160) + pixel_x;
		if (pixel_value_sprite > 0 && !(last_sprite_under_bg && pixel_value_bg > 0))
		{
			frame_pixels[screen_index] = paletted_pixel_value_sprite;
		}
		else
		{
			frame_pixels[screen_index] = paletted_pixel_value_bg;
		}
	}
}

void render_frame()
{
	const bool lcd_enabled = CHECK_BIT(ppu_lcd_registers->control, 7);

	void* pixels = nullptr;
	uint8_t* base = nullptr;
	int pitch = 0;
	int result = SDL_LockTexture(render_ctx->texture, NULL, &pixels, &pitch);
	SDL_SetRenderDrawColor(render_ctx->renderer, gfx_gb_color_lcd_lit.r, gfx_gb_color_lcd_lit.g, gfx_gb_color_lcd_lit.b, gfx_gb_color_lcd_lit.a);
	result = SDL_RenderClear(render_ctx->renderer);
	if (!lcd_enabled)
	{
		SDL_RenderPresent(render_ctx->renderer);
		return;
	}

	for (uint16_t y = 0; y < LCD_PIXELS_HEIGHT; y++)
	{
		for (uint16_t x = 0; x < LCD_PIXELS_WIDTH; x++)
		{
			const uint32_t index = (y * LCD_PIXELS_WIDTH) + x;
			const uint8_t color_index = frame_pixels[index];
			const SDL_Color& color = gfx_gb_colors[color_index];
			base = ((uint8_t*)pixels) + (4 * ((y * LCD_PIXELS_WIDTH * PPU_RENDER_SCALE) + x));
			base[0] = color.a; base[1] = color.b; base[2] = color.g; base[3] = color.r;
		}
	}

	SDL_UnlockTexture(render_ctx->texture);
	SDL_Rect src_rect = { 0, 0, LCD_PIXELS_WIDTH, LCD_PIXELS_HEIGHT };
	result = SDL_RenderCopy(render_ctx->renderer, render_ctx->texture, &src_rect, NULL);
	SDL_RenderPresent(render_ctx->renderer);

	memset(frame_pixels, 0, LCD_PIXELS_WIDTH * LCD_PIXELS_HEIGHT);
	ppu_frames_rendered++;
}

void render_debug()
{
	void* pixels = nullptr;
	int pitch = 0;

	int result = SDL_LockTexture(vram_debug_ctx->texture, NULL, &pixels, &pitch);
	result = SDL_RenderClear(vram_debug_ctx->renderer);
	
	render_background_debug(pixels, pitch);
	render_window_debug(pixels, pitch);
	render_screen_extents_debug(pixels);
	render_sprites_debug(pixels, pitch);
	render_vram_debug(pixels, pitch);

	SDL_UnlockTexture(vram_debug_ctx->texture);
	SDL_Rect rect_bg = { 0, 0, 256, 512 };
	result = SDL_RenderCopy(vram_debug_ctx->renderer, vram_debug_ctx->texture, &rect_bg, &rect_bg);

	SDL_Rect rect_sprites = { 256, 0, LCD_PIXELS_WIDTH, LCD_PIXELS_HEIGHT + 60 };
	SDL_RenderCopy(vram_debug_ctx->renderer, vram_debug_ctx->texture, &rect_sprites, &rect_sprites);

	SDL_RenderPresent(vram_debug_ctx->renderer);
}

void render_vram_debug(void* pixels, int pitch)
{
	const uint8_t* tile_data = memory + 0x8000;
	for (uint16_t tile_id = 0; tile_id < 384; tile_id++)
	{
		const uint16_t tile_x = tile_id % 16;
		const uint16_t tile_y = tile_id / 16;
		const uint16_t tile_data_offset = tile_id * 16;
		for (uint8_t row = 0; row < 8; row++)
		{
			const uint16_t screen_y = (tile_y * 8) + row + 256;
			const uint16_t pixel_address = (row * 2) + tile_data_offset;
			const uint8_t* pixel_data = tile_data + pixel_address;
			pixel_buffer[0] = ((pixel_data[0] & 0b10000000) >> 7) | ((pixel_data[1] & 0b10000000) >> 6);
			pixel_buffer[1] = ((pixel_data[0] & 0b01000000) >> 6) | ((pixel_data[1] & 0b01000000) >> 5);
			pixel_buffer[2] = ((pixel_data[0] & 0b00100000) >> 5) | ((pixel_data[1] & 0b00100000) >> 4);
			pixel_buffer[3] = ((pixel_data[0] & 0b00010000) >> 4) | ((pixel_data[1] & 0b00010000) >> 3);
			pixel_buffer[4] = ((pixel_data[0] & 0b00001000) >> 3) | ((pixel_data[1] & 0b00001000) >> 2);
			pixel_buffer[5] = ((pixel_data[0] & 0b00000100) >> 2) | ((pixel_data[1] & 0b00000100) >> 1);
			pixel_buffer[6] = ((pixel_data[0] & 0b00000010) >> 1) | (pixel_data[1] & 0b00000010);
			pixel_buffer[7] = (pixel_data[0] & 0b00000001)		  | ((pixel_data[1] & 0b00000001) << 1);
			
			for (uint8_t column = 0; column < 8; column++)
			{
				const int32_t screen_x = (tile_x * 8) + column;
				const SDL_Color& color = gfx_gb_colors[pixel_buffer[column]];
				uint8_t* base = ((uint8_t*)pixels) + (4 * ((screen_y * VRAM_DEBUG_WIDTH) + screen_x));
				base[0] = color.a; base[1] = color.b; base[2] = color.g; base[3] = color.r;
			}
		}
	}
}

void render_background_debug(void* pixels, int pitch)
{
	// Debug background tiles
	const bool tile_data_area_flag = CHECK_BIT(ppu_lcd_registers->control, 4);
	const bool tile_map_data_area_flag = CHECK_BIT(ppu_lcd_registers->control, 3);
	const uint8_t* tile_data = memory + (tile_data_area_flag ? 0x8000 : 0x9000);
	uint8_t* tile_map_data = memory + (tile_map_data_area_flag ? 0x9C00 : 0x9800);

	for (uint8_t tile_y = 0; tile_y < 32; tile_y++)
	{
		for (uint8_t tile_x = 0; tile_x < 32; tile_x++)
		{
			const uint8_t tile_index_u = tile_map_data[(tile_y * 32)+ tile_x];
			const int8_t tile_index_s = (int8_t)tile_index_u;
			const int32_t tile_index = tile_data_area_flag ? tile_index_u : tile_index_s;
			const int32_t tile_data_offset = tile_index * 16;
			for (uint8_t row = 0; row < 8; row++)
			{
				const uint32_t screen_y = (tile_y * 8) + row;
				const int32_t pixel_address = tile_data_offset + (row * 2);
				const uint8_t* pixel_data = tile_data + pixel_address;
				pixel_buffer[0] = ((pixel_data[0] & 0b10000000) >> 7) | ((pixel_data[1] & 0b10000000) >> 6);
				pixel_buffer[1] = ((pixel_data[0] & 0b01000000) >> 6) | ((pixel_data[1] & 0b01000000) >> 5);
				pixel_buffer[2] = ((pixel_data[0] & 0b00100000) >> 5) | ((pixel_data[1] & 0b00100000) >> 4);
				pixel_buffer[3] = ((pixel_data[0] & 0b00010000) >> 4) | ((pixel_data[1] & 0b00010000) >> 3);
				pixel_buffer[4] = ((pixel_data[0] & 0b00001000) >> 3) | ((pixel_data[1] & 0b00001000) >> 2);
				pixel_buffer[5] = ((pixel_data[0] & 0b00000100) >> 2) | ((pixel_data[1] & 0b00000100) >> 1);
				pixel_buffer[6] = ((pixel_data[0] & 0b00000010) >> 1) | (pixel_data[1] & 0b00000010);
				pixel_buffer[7] = (pixel_data[0] & 0b00000001) | ((pixel_data[1] & 0b00000001) << 1);

				for (uint8_t column = 0; column < 8; column++)
				{
					const int32_t screen_x = (tile_x * 8) + column;
					const SDL_Color& color = gfx_gb_colors_grey[pixel_buffer[column]];
					uint8_t* base = ((uint8_t*)pixels) + (4 * ((screen_y * VRAM_DEBUG_WIDTH) + screen_x));
					base[0] = color.a; base[1] = color.b; base[2] = color.g; base[3] = color.r;
				}
			}
		}
	}
}

void render_window_debug(void* pixels, int pitch)
{
	const bool enable_window_flag = CHECK_BIT(ppu_lcd_registers->control, 5);
	if (!enable_window_flag)
		return;
	const uint8_t wx = ppu_lcd_registers->wx;
	const uint8_t wy = ppu_lcd_registers->wy;
	if (wx >= 166 || wy > 143)
		return;
	const bool tile_map_data_area_window_flag = CHECK_BIT(ppu_lcd_registers->control, 6);
	const uint8_t* tile_map_data_window = memory + (tile_map_data_area_window_flag ? 0x9C00 : 0x9800);
	const bool tile_data_area_flag = CHECK_BIT(ppu_lcd_registers->control, 4);
	const uint8_t* tile_data = memory + (tile_data_area_flag ? 0x8000 : 0x9000);
#if 1
	// Debug draw window location in blue
	const uint32_t scx = ppu_lcd_registers->scx;
	const uint32_t scy = ppu_lcd_registers->scy;
	for (uint32_t x = wx-7; x < LCD_PIXELS_WIDTH; x++)
	{
		for (uint32_t y = wy; y < LCD_PIXELS_HEIGHT; y++)
		{
			const uint8_t xpos = scx + x; // these will wrap to 256 px because uint8
			const uint8_t ypos = scy + y;
			uint8_t* base = ((uint8_t*)pixels) + (4 * ((ypos * VRAM_DEBUG_WIDTH) + xpos));
			base[1] = 255; base[2] = 0; base[3] = 0;
		}
	}

#else
	for (uint8_t tile_y = 0; tile_y < 32; tile_y++)
	{
		for (uint8_t tile_x = 0; tile_x < 32; tile_x++)
		{
			const uint8_t tile_index_u = tile_map_data_window[(tile_y * 32) + tile_x];
			const int8_t tile_index_s = (int8_t)tile_index_u;
			const int32_t tile_index = tile_data_area_flag ? tile_index_u : tile_index_s;
			const int32_t tile_data_offset = tile_index * 16;
			for (uint8_t row = 0; row < 8; row++)
			{
				const int32_t pixel_address = tile_data_offset + (row * 2);
				const uint8_t* pixel_data = tile_data + pixel_address;
				pixel_buffer[0] = ((pixel_data[0] & 0b10000000) >> 7) | ((pixel_data[1] & 0b10000000) >> 6);
				pixel_buffer[1] = ((pixel_data[0] & 0b01000000) >> 6) | ((pixel_data[1] & 0b01000000) >> 5);
				pixel_buffer[2] = ((pixel_data[0] & 0b00100000) >> 5) | ((pixel_data[1] & 0b00100000) >> 4);
				pixel_buffer[3] = ((pixel_data[0] & 0b00010000) >> 4) | ((pixel_data[1] & 0b00010000) >> 3);
				pixel_buffer[4] = ((pixel_data[0] & 0b00001000) >> 3) | ((pixel_data[1] & 0b00001000) >> 2);
				pixel_buffer[5] = ((pixel_data[0] & 0b00000100) >> 2) | ((pixel_data[1] & 0b00000100) >> 1);
				pixel_buffer[6] = ((pixel_data[0] & 0b00000010) >> 1) | (pixel_data[1] & 0b00000010);
				pixel_buffer[7] = (pixel_data[0] & 0b00000001) | ((pixel_data[1] & 0b00000001) << 1);

				const uint32_t screen_y = wy + (tile_y * 8) + row;
				for (uint8_t column = 0; column < 8; column++)
				{
					const int32_t screen_x = wx-7 + (tile_x * 8) + column;
					if (screen_x > LCD_PIXELS_WIDTH || screen_y > LCD_PIXELS_HEIGHT)
						continue;
					const SDL_Color& color = gfx_gb_colors_grey[pixel_buffer[column]];
					uint8_t* base = ((uint8_t*)pixels) + (4 * ((screen_y * VRAM_DEBUG_WIDTH) + screen_x));
					base[0] = color.a; base[1] = color.b; base[2] = color.g; base[3] = color.r;
				}
			}
		}
	}
#endif
}

void render_screen_extents_debug(void* pixels)
{
	// Debug scrx, scry
	const uint32_t scx = ppu_lcd_registers->scx;
	const uint32_t scy = ppu_lcd_registers->scy;
	for (uint32_t x = 0; x < LCD_PIXELS_WIDTH; x++)
	{
		const uint8_t wrap_y = (scy + 144);
		const uint8_t wrap_x = (scx + x);
		uint8_t* base = ((uint8_t*)pixels) + (4 * ((scy * VRAM_DEBUG_WIDTH) + wrap_x));
		/*base[1] = 0; base[2] = 0;*/ base[3] = 255;
		base = ((uint8_t*)pixels) + (4 * ((wrap_y * VRAM_DEBUG_WIDTH) + wrap_x));
		/*base[1] = 0; base[2] = 0;*/ base[3] = 255;
	}
	for (uint32_t y = 0; y < LCD_PIXELS_HEIGHT; y++)
	{
		const uint8_t wrap_y = (scy + y);
		const uint8_t wrap_x = (scx + 160);
		uint8_t* base = ((uint8_t*)pixels) + (4 * (((wrap_y)*VRAM_DEBUG_WIDTH) + scx));
		/*base[1] = 0; base[2] = 0;*/ base[3] = 255;
		base = ((uint8_t*)pixels) + (4 * ((wrap_y * VRAM_DEBUG_WIDTH) + wrap_x));
		/*base[1] = 0; base[2] = 0;*/ base[3] = 255;
	}
}

void render_sprites_debug(void* pixels, int pitch)
{
#if 1
	// Debug sprite positions
	const bool double_height_sprites = CHECK_BIT(ppu_lcd_registers->control, 2);
	const uint8_t sprite_height = double_height_sprites ? 16 : 8;
	const uint8_t* oem_sprite_data = (memory + OBJECT_ATTRIBUTE_ADDRESS);
	const uint32_t scx = ppu_lcd_registers->scx;
	const uint32_t scy = ppu_lcd_registers->scy;
	for (uint8_t index = 0; index < 40; index++)
	{
		const uint8_t byte_index = index * 4;
		const object_attribute_data* sprite = (object_attribute_data*)(oem_sprite_data + byte_index);
		const bool off_screen = (sprite->pos_y < 8 || sprite->pos_y >= 160 || sprite->pos_x == 0 || sprite->pos_x >= 168);
		if (off_screen) continue;
		const int16_t pos_y = (scy + sprite->pos_y - 16);
		const int16_t pos_x = (scx + sprite->pos_x - 8);

		for (uint8_t y = 0; y < sprite_height; y++)
		{
			for (uint8_t x = 0; x < 8; x++)
			{
				//const uint8_t pixel_y = (pos_y + y) % LCD_PIXELS_HEIGHT;
				//const uint8_t pixel_x = (pos_x + x) % LCD_PIXELS_WIDTH;
				const uint8_t pixel_y = (pos_y + y);
				const uint8_t pixel_x = (pos_x + x);

				uint8_t* base = ((uint8_t*)pixels) + (4 * ((pixel_y * VRAM_DEBUG_WIDTH) + pixel_x));
				base[1] = 0; base[2] = 0; base[3] = 255; // Paint debug sprite positions in red
			}
		}
	}
#endif
#if 0
	const uint8_t* tile_data = memory + 0x8000;
	const uint8_t* oem_sprite_data = (memory + OBJECT_ATTRIBUTE_ADDRESS);
	const bool double_height_sprites = CHECK_BIT(ppu_lcd_registers->control, 2);
	const uint8_t sprite_height = double_height_sprites ? 16 : 8;
	for (uint8_t index = 0; index < 40; index++)
	{
		const uint8_t byte_index = index * 4;
		const object_attribute_data* sprite = (object_attribute_data*)(oem_sprite_data + byte_index);
		const bool sprite_palette = CHECK_BIT(sprite->flags, 4);
		const uint16_t tile_data_offset = (uint16_t)sprite->tile_id * 16;
		const int16_t pos_y = sprite->pos_y - 16;
		const int16_t pos_x = sprite->pos_x - 8;

		for (uint8_t column = 0; column < sprite_height; column++)
		{
			const uint16_t pixel_data_address = (column * 2) + tile_data_offset;
			const uint8_t pixel_data[2] = { tile_data[pixel_data_address], tile_data[pixel_data_address + 1] };
			pixel_buffer[0] = ((pixel_data[0] & 0b10000000) >> 7) | ((pixel_data[1] & 0b10000000) >> 6);
			pixel_buffer[1] = ((pixel_data[0] & 0b01000000) >> 6) | ((pixel_data[1] & 0b01000000) >> 5);
			pixel_buffer[2] = ((pixel_data[0] & 0b00100000) >> 5) | ((pixel_data[1] & 0b00100000) >> 4);
			pixel_buffer[3] = ((pixel_data[0] & 0b00010000) >> 4) | ((pixel_data[1] & 0b00010000) >> 3);
			pixel_buffer[4] = ((pixel_data[0] & 0b00001000) >> 3) | ((pixel_data[1] & 0b00001000) >> 2);
			pixel_buffer[5] = ((pixel_data[0] & 0b00000100) >> 2) | ((pixel_data[1] & 0b00000100) >> 1);
			pixel_buffer[6] = ((pixel_data[0] & 0b00000010) >> 1) | (pixel_data[1] & 0b00000010);
			pixel_buffer[7] = (pixel_data[0] & 0b00000001) | ((pixel_data[1] & 0b00000001) << 1);
			const int32_t screen_y = pos_y + column;
			for (uint8_t row = 0; row < 8; row++)
			{
				const int32_t screen_x = pos_x + row;
				if (screen_x < 0 || screen_y < 0)
					continue;
				const SDL_Color& color = gfx_gb_colors_grey[pixel_buffer[row]];
				uint8_t* base = ((uint8_t*)pixels) + (4 * ((screen_y * VRAM_DEBUG_WIDTH) + screen_x));
				base[0] = color.a;
				base[1] = color.b;
				base[2] = color.g;
				base[3] = color.r;
			}
		}
	}
#endif
}

void extract_palette(uint16_t address, uint8_t* palette)
{
	const uint8_t pal = memory[address];
	palette[0] = (pal & 0b00000011);
	palette[1] = (pal & 0b00001100) >> 2;
	palette[2] = (pal & 0b00110000) >> 4;
	palette[3] = (pal & 0b11000000) >> 6;
}
