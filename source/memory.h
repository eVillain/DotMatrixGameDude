#pragma once
#include <stdint.h>

#define CLEAR_BIT(number, bit)			number &= ~(1UL << bit);
#define CHECK_BIT(number, bit)			((number >> bit) & 1U)
#define TOGGLE_BIT(number, bit)			number ^= 1UL << bit;
#define CHANGE_BIT(number, value, bit)	number ^= (-value ^ number) & (1UL << bit);
#define BIT(n) (1 << (n))

constexpr uint32_t MEMORY_SIZE = 64 * 1024;
constexpr uint32_t RAM_SIZE = 4 * 8 * 1024;
constexpr uint32_t VRAM_SIZE = 8 * 1024;
constexpr uint32_t WRAM_SIZE = 4 * 1024;
constexpr uint32_t HRAM_SIZE = 128;

extern uint8_t memory[MEMORY_SIZE];
extern uint8_t* vram;				// Points to memory + 0x8000
extern uint8_t eram[RAM_SIZE];		// bus at 0xA000, up to 4 banks
extern uint8_t* wram1;				// Points to memory + 0xC000
extern uint8_t* wram2;				// Points to memory + 0xD000
extern uint8_t* hram;				// Points to memory + 0xFF80

extern bool memory_boot_rom_mapped;

uint8_t memory_bus_read(const uint16_t addr);
void memory_bus_write(const uint16_t addr, const uint8_t value);
