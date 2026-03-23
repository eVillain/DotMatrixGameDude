#include "memory.h"
#include "constants.h"
#include "cart.h"
#include "ppu.h"
#include "interrupts.h"
#include "joypad.h"
#include "timer.h"
#include <cstring>
#include <iostream>

uint8_t memory[MEMORY_SIZE];
uint8_t eram[RAM_SIZE];
uint8_t* vram = memory + ADDR_VRAM;
uint8_t* wram1 = memory + ADDR_WRAM1;
uint8_t* wram2 = memory + ADDR_WRAM2;

bool memory_boot_rom_mapped = false;

bool ram_enabled = false;
bool rom_ram_mode_select = false;
uint8_t rom_bank_number = 0;
uint8_t ram_bank_number = 0;

uint8_t memory_bus_read(const uint16_t addr)
{
	if (addr < 0x0100 && memory_boot_rom_mapped)
	{
		return boot_rom[addr];
	}
	const uint8_t addr_hi = (addr & 0xff00) >> 8;
	const uint8_t addr_lo = (addr & 0xff);
	if (addr >= 0x0000 && addr <= 0x3FFF) // Read from ROM bank 00
	{
		return cartridge_data[addr];
	}
	
	if (addr >= 0x4000 && addr <= 0x7FFF) // Read from ROM bank 01~NN
	{
		if (cart_header->cartridge_type == 0x00) // No MBC type cart
		{
			return cartridge_data[addr];
		}
		else if (cart_header->cartridge_type == 0x01 ||
				cart_header->cartridge_type == 0x03)
		{
			// MBC1 or MBC3 type carts
			const uint16_t ROM_BANK_SIZE = 0x4000; // 16k per ROM bank
			const uint8_t rom_bank = rom_bank_number > 0 ? rom_bank_number : 1;
			const uint32_t offset = ROM_BANK_SIZE * (rom_bank - 1);
			return cartridge_data[offset + addr];
		}
		printf("UNSUPPORTED MBC TYPE! MEMORY READ FAIL!!!\n");
		return cartridge_data[addr];
	}
	
	if (addr >= ADDR_VRAM && addr <= 0x9FFF) // VRAM
	{
		if (ppu_get_lcd_mode() == 3)
		{
			return 0xFF; // During mode 3, the CPU cannot access VRAM or CGB palette data registers ($FF69,$FF6B)
		}
		return memory[addr];
	}
	
	if (addr >= 0xA000 && addr <= 0xBFFF) // External RAM
	{
		if (cart_header->cartridge_type == 0x00) // No MBC type cart
		{
			return cartridge_data[addr];
		}
		else if (cart_header->cartridge_type == 0x01 || cart_header->cartridge_type == 0x03)
		{
			// MBC1 or MBC3 type carts
			const uint16_t ROM_BANK_SIZE = 0x4000; // 16k per ROM bank
			const uint8_t rom_bank = rom_bank_number > 0 ? rom_bank_number : 1;
			const uint32_t offset = ROM_BANK_SIZE * (rom_bank - 1);
			return cartridge_data[offset + addr];
		}
		printf("UNSUPPORTED MBC TYPE! MEMORY READ FAIL!!!\n");
		return memory[addr];
	}
	
	if (addr >= 0xC000 && addr <= 0xCFFF) // Work RAM 1
	{
		return memory[addr];
	}
	
	if (addr >= 0xD000 && addr <= 0xDFFF) // Work RAM 2
	{
		return memory[addr];
	}
	
	if (addr >= 0xE000 && addr <= 0xFDFF) // Mirror of C000~DDFF (ECHO RAM)
	{
		return memory[addr - 0x2000];
	}

	if (addr >= 0xFE00 && addr <= 0xFE9F) // Sprite attribute table (OAM)
	{
		if (ppu_get_lcd_mode() >= 2)
		{
			return 0xFF; // During modes 2 and 3, the CPU cannot access OAM ($FE00-FE9F).
		}
		return memory[addr];
	}
	
	if (addr >= 0xFEA0 && addr <= 0xFEFF) // Unused Memory Area
	{
		return 0x00;
	}

	if (addr >= ADDR_IO_START && addr <= ADDR_IO_END) // I/O Registers
	{
		if (addr == ADDR_IO_JOYPAD)
		{
			return joypad_read_input();
		}
		if (addr == ADDR_IO_SERIAL_TRANSFER_DATA ||
			addr == ADDR_IO_SERIAL_TRANSFER_CONTROL)
		{
			return memory[addr];
		}
		if (addr == ADDR_IO_TIMER_DIV ||
			addr == ADDR_IO_TIMER_TIMA ||
			addr == ADDR_IO_TIMER_TMA ||
			addr == ADDR_IO_TIMER_TAC)
		{
			return memory[addr];
		}
		if (addr == ADDR_IO_IF)
		{
			return memory[addr] | 0b11100000; // Only the lowest 5 bits are R/W, the others always return 1 
		}
		if (addr >= 0xFF10 && addr <= 0xFF26) // Audio shizzle
		{
			return 0xFF; // TODO: Implement audio
		}
		if (addr >= 0xFF30 && addr <= 0xFF3F) // Wave pattern shizzle
		{
			return 0xFF; // TODO: Implement Wave pattern RAM
		}
		if (addr >= 0xFF40 && addr <= 0xFF46) // PPU LCD Registers
		{
			return memory[addr];
		}
		if (addr >= 0xFF47 && addr <= 0xFF49) // Palette data (BG, OBJ0, OBJ1)
		{
			return memory[addr];
		}
		if (addr == 0xFF4F) // GBC VRAM Bank
		{
			// For GBC Only the lower bit is (R/W), the rest return '1'.
			// In DMG it returns FFh. In GBC in DMG mode it
			// returns FEh(always bank 0 selected).
			return 0xFF;
		}
		return memory[addr];
	}

	if (addr >= ADDR_HRAM_START && addr <= ADDR_HRAM_END) // High RAM
	{
		return memory[addr];
	}
	if (addr >= ADDR_IO_IE) // Interrupt Enable register
	{
		return memory[addr];
	}
	printf("Memory read error, trying to read from %.2X%.2X\n", addr_hi, addr_lo);
	return 0xFF;
}

void memory_bus_write(const uint16_t addr, const uint8_t value)
{
	const uint8_t addr_hi = (addr & 0xff00) >> 8;
	const uint8_t addr_lo = (addr & 0xff);

	if (addr >= 0x0000 && addr <= 0x1FFF) // RAM Enable
	{
		ram_enabled = (value & 0xF0) == 0x0A;
		//if (value != 0 && (value & 0xF0) != 0x0A)
		//{
		//	printf("Invalid RAM Enable write %.2X at: %.2X%.2X\n", value, addr_hi, addr_lo);
		//}
		return;
	}
	if (addr >= 0x2000 && addr <= 0x3FFF) // ROM Bank Number
	{
		if (cart_header->cartridge_type == 1) // MBC1
		{
			rom_bank_number = value & 0b00011111; // This is a 5-bit register
		}
		else if (cart_header->cartridge_type == 3) // MBC3
		{
			rom_bank_number = value & 0b01111111; // This is a 7-bit register
		}
		const uint32_t rom_size = 32 * (1 << cart_header->rom_size);
		const uint8_t number_of_rom_banks = rom_size / 16;
		rom_bank_number = rom_bank_number % number_of_rom_banks;
		//printf("ROM Bank switched to %.2X/%.2X at: %.2X%.2X\n", rom_bank_number, number_of_rom_banks - 1, addr_hi, addr_lo);
	}
	if (addr >= 0x4000 && addr <= 0x5FFF) // RAM Bank Number - or - Upper Bits of ROM Bank Number
	{
		if (cart_header->cartridge_type == 1) // MBC1
		{
			if (rom_ram_mode_select)
				ram_bank_number = value & 0b00000011; // This is a 2-bit register
			else
				rom_bank_number = (rom_bank_number & 0b00011111) | ((value & 0b00000011) << 5);
		}
	}
	if (addr >= 0x6000 && addr <= 0x7FFF) // ROM/RAM Mode Select
	{
		rom_ram_mode_select = value & 1; // This is a 1-bit register
	}
	if (addr >= 0x8000 && addr <= 0x9FFF)
	{
		if (ppu_get_lcd_mode() == 3)
		{
			return; // During mode 3, the CPU cannot access VRAM or CGB palette data registers ($FF69,$FF6B)
		}
		//printf("Memory write %.2X to VRAM at: %.2X%.2X\n", value, addr_hi, addr_lo);
		memory[addr] = value;
		if ((addr >= 0x8000 && addr <= 0x97FF)) // tile data
		{
			//printf("Memory write %.2X to VRAM tile data at: %.2X%.2X\n", value, addr_hi, addr_lo);
		}
		if ((addr >= 0x9800 && addr <= 0x9BFF) ||
			(addr >= 0x9C00 && addr <= 0x9FFF)) // tile map data
		{
			//printf("Memory write %.2X to VRAM tile map data at: %.2X%.2X\n", value, addr_hi, addr_lo);
		}
	}
	else if (addr >= 0xA000 && addr <= 0xBFFF) // ERAM
	{
		const uint16_t RAM_BANK_SIZE = 0x2000; // 8k per ROM bank
		const uint32_t offset = RAM_BANK_SIZE * ram_bank_number;
		const uint16_t eram_address = offset + (addr - 0xA000);
		eram[eram_address] = value;
	}
	else if (addr >= 0xC000 && addr <= 0xCFFF) // WRAM 1
	{
		memory[addr] = value;
	}
	else if (addr >= 0xD000 && addr <= 0xDFFF) // WRAM 2
	{
		memory[addr] = value;
	}
	else if (addr >= 0xFE00 && addr <= 0xFE9F) // OAM Data
	{
		if (ppu_get_lcd_mode() >= 2)
		{
			return; // During modes 2 and 3, the CPU cannot access OAM ($FE00-FE9F).
		}
		memory[addr] = value;
	}
	if (addr >= 0xFEA0 && addr <= 0xFEFF) // Unused Memory Area
	{
		return; // Writes are ignored
	}
	else if (addr == 0xFF00)
	{
		joypad_write_input(value);
	}
	else if (addr > 0xFF00 && addr <= 0xFF70) // I/O registers
	{
		//    blarggs test - serial output
		if (addr == 0xFF02 && value == 0x81)
		{
			char c = memory[0xFF01];
			printf("%c", c);
			memory[0xFF02] = 0x0;
		}
		else if (addr >= 0xFF04 && addr <= 0xFF07) // Timer registers
		{
			if (addr == ADDR_IO_TIMER_DIV) // Timer DIV
			{
				timer_on_div_write(value);
			}
			else if (addr == 0xFF07) // Timer control
			{
				memory[addr] = value & 0b00000111;
			}
			else
			{
				memory[addr] = value;
			}
		}
		else if (addr == ADDR_IO_PPU_LCDC) // LCD Control
		{
			ppu_on_lcd_control_write(value);
		}
		else if (addr == ADDR_IO_PPU_LYC) // LY compare
		{
			ppu_on_lyc_write(value);
		}
		else if (addr == 0xFF46) // OEM DMA
		{
			//printf("OEM DMA from: %.2X00->%.2X9F to FE00->FE9F\n", value, value);
			uint16_t source_addr = (value * 0x0100);
			if (source_addr >= 0xE000 && source_addr <= 0xFDFF) // Mirror of C000~DDFF (ECHO RAM)
			{
				source_addr = source_addr - 0x2000;
			}
			uint8_t* source = memory + source_addr;
			if (source_addr >= 0x0000 && source_addr <= 0x3FFF) // Read from ROM bank 00
			{
				source = cartridge_data + source_addr;
			}
			if (source_addr >= 0x4000 && source_addr <= 0x7FFF) // Read from ROM bank 01~NN TODO: write mapper
			{
				source = cartridge_data + source_addr;
			}
			const uint16_t dest = 0xFE00;
			memcpy(memory + dest, source, 160);
		}
		else if (addr == 0xFF50 && value == 1) // end of boot rom, unmap it
		{
			memory_boot_rom_mapped = false;
			printf("Boot ROM unmapped from memory.\n");
		}
		else
		{
			// Unhandled for now, just write data
			memory[addr] = value;
		}
	}
	else if (addr >= 0xFF80 && addr <= 0xFFFE) // HRAM
	{
		memory[addr] = value;
	}
	else if (addr == 0xFF0F) // Interrupt Flag
	{
		interrupt_flag_write(value);
	}
	else if (addr == 0xFFFF) // Interrupt Enable
	{
		interrupt_enable_write(value);
	}
	else if (addr == 0x2000)
	{
		// Memory Bank Switching shizzles happening?
	}
	else if (addr >= 0xFEFA || addr <= 0xFEFF)
	{
		// Tetris doing illegal things :D
	}
	else
	{
		printf("Memory write error, trying to write to %.2X%.2X\n", addr_hi, addr_lo);
	}
}
