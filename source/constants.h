#pragma once

#include <stdint.h>

// Memory addresses
const uint16_t ADDR_VRAM = 0x8000;
const uint16_t ADDR_WRAM1 = 0xC000;
const uint16_t ADDR_WRAM2 = 0xD000;
const uint16_t ADDR_HRAM_START = 0xFF80;
const uint16_t ADDR_HRAM_END = 0xFFFE;
// I/O Registers
const uint16_t ADDR_IO_START = 0xFF00;
const uint16_t ADDR_IO_JOYPAD = 0xFF00;
const uint16_t ADDR_IO_SERIAL_TRANSFER_DATA = 0xFF01;
const uint16_t ADDR_IO_SERIAL_TRANSFER_CONTROL = 0xFF02;
const uint16_t ADDR_IO_TIMER_DIV = 0xFF04;					// Divider register
const uint16_t ADDR_IO_TIMER_TIMA = 0xFF05;					// Timer counter
const uint16_t ADDR_IO_TIMER_TMA = 0xFF06;					// Timer modulo
const uint16_t ADDR_IO_TIMER_TAC = 0xFF07;					// Timer control
const uint16_t ADDR_IO_IF = 0xFF0F;							// Interrupt flag
const uint16_t ADDR_IO_PPU_LCDC = 0xFF40;					// LCD control
const uint16_t ADDR_IO_PPU_LCDS = 0xFF41;					// LCD status
const uint16_t ADDR_IO_PPU_SCY = 0xFF42;					// Viewport Y position
const uint16_t ADDR_IO_PPU_SCX = 0xFF43;					// Viewport X position
const uint16_t ADDR_IO_PPU_LY = 0xFF44;						// LCD Y-coordinate
const uint16_t ADDR_IO_PPU_LYC = 0xFF45;					// LY compare
const uint16_t ADDR_IO_DMA = 0xFF46;						// OAM DMA source address
const uint16_t ADDR_IO_GBP = 0xFF47;						// BG palette data
const uint16_t ADDR_IO_OBP0 = 0xFF48;						// OBJ palette 0 data
const uint16_t ADDR_IO_OBP1 = 0xFF49;						// OBJ palette 1 data
const uint16_t ADDR_IO_PPU_WY = 0xFF4A;						// Window X position
const uint16_t ADDR_IO_PPU_WX = 0xFF4B;						// Window Y position
const uint16_t ADDR_IO_END = 0xFF7F;
const uint16_t ADDR_IO_IE = 0xFFFF;							// Interrupt enable
