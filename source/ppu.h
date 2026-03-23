#pragma once
#include <stdint.h>

/*
	Each scanline is 456 dots (114 CPU cycles) long and consists of mode 2 (OAM search),
	mode 3 (active picture), and mode 0 (horizontal blanking).
	Mode 2 is 80 dots long (2 for each OAM entry), mode 3 is about 168 plus about 10 more
	for each sprite on a given line, and mode 0 is the rest.
	After 144 scanlines are drawn are 10 lines of mode 1 (vertical blanking),
	for a total of 154 lines or 70224 dots per screen.
	The CPU can't see VRAM (writes are ignored and reads are $FF) during mode 3,
	but it can during other modes.
	The CPU can't see OAM during modes 2 and 3, but it can during blanking modes (0 and 1).
	Source: https://forums.nesdev.org/viewtopic.php?f=20&t=17754&p=225009#p225009

	1 pixel = 1 clock = 1/4 cycle
	Mode 0: H-blank - 87 to 204 clocks / 22 to 51 cycles
	Mode 1: V-blank - 4560 clocks / 1140 cycles
	Mode 2: searching objects - 80 clocks / 20 cycles
	Mode 3: drawing - 172 to 289 clocks / 43 to 72 cycles
	Frame total: 70224 clocks / 17556 cycles

	Example frame diagram:
			         |-------------------------| VRAM inaccessible ($8000 - $9FFF)
			 |---------------------------------| OAM inaccessible (except by DMA, during which sprites don't draw)
	LY = 0   [Mode 2][    Mode 3 (shortest)    ][    Mode 0 (longest)        ] 456 clocks / 114 cycles
	LY = 1   [Mode 2][    Mode 3 (longest)                ][Mode 0 (shortest)] 456 clocks / 114 cycles
	...
	LY = 143 [Mode 2][    Mode 3 (shortest)    ][    Mode 0 (longest)        ] 456 clocks / 114 cycles
	LY = 144 [            Mode 1                                             ] 456 clocks / 114 cycles
	...
	LY = 153 [            Mode 1                                             ] 456 clocks / 114 cycles

*/

struct lcd_registers {
	uint8_t control;	// 0xFF40 LCD Control Register
	uint8_t status;		// 0xFF41 LCD Status Register
	uint8_t scy;		// 0xFF42 Viewport Y position
	uint8_t scx;		// 0xFF43 Viewport X position
	uint8_t ly;			// 0xFF44 LCD Y-Coordinate
	uint8_t lyc;		// 0xFF45 LY-Compare
	uint8_t oam_dma;	// 0xFF46 OAM DMA Transfer
	uint8_t bgp;		// 0xFF47 BG Palette Data
	uint8_t obp0;		// 0xFF48 OBJ Palette 1 Data
	uint8_t obp1;		// 0xFF49 OBJ Palette 2 Data
	uint8_t wy;			// 0xFF4A Window Y position
	uint8_t wx;			// 0xFF4B Window X position
};

struct object_attribute_data
{
	uint8_t pos_y;
	uint8_t pos_x;
	uint8_t tile_id;
	uint8_t flags;
};

constexpr uint32_t LCD_PIXELS_WIDTH = 160;
constexpr uint32_t LCD_PIXELS_HEIGHT = 144;
constexpr uint32_t PPU_RENDER_SCALE = 3;
constexpr uint32_t VRAM_DEBUG_WIDTH = 512;
constexpr uint32_t VRAM_DEBUG_HEIGHT = 512;

// LCD Status flags - bits 0 and 1 are the LCD mode value
const uint8_t LCDS_ENABLE_LCD = (1 << 7);
const uint8_t LCDS_ENABLE_LY_COMPARE = (1 << 6);
const uint8_t LCDS_ENABLE_OAM = (1 << 5);
const uint8_t LCDS_ENABLE_VBL = (1 << 4);
const uint8_t LCDS_ENABLE_HBL = (1 << 3);
const uint8_t LCDS_LY_EQUALS_LYC = (1 << 2);
const uint8_t LCDS_MODE_0_H_BLANK = 0;
const uint8_t LCDS_MODE_1_V_BLANK = 1;
const uint8_t LCDS_MODE_2_OAM_SEARCH = 2;
const uint8_t LCDS_MODE_3_DRAWING = 3;

extern lcd_registers* ppu_lcd_registers;

void ppu_init();
void ppu_reset(bool skip_boot_rom);
void ppu_advance_clocks(const uint8_t clocks);

uint8_t ppu_get_lcd_mode();

void ppu_on_lyc_write(const uint8_t value);
void ppu_on_lcd_control_write(const uint8_t value);

void render_frame();
void render_debug();
