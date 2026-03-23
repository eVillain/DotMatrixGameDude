#include "timer.h"
#include "memory.h"
#include "interrupts.h"

// The Gameboy timer is internally a 16-bit counter (SYSCLK)
// which is incremented at every M cycle (every 4 T cycles).
// The DIV IO register only exposes the upper 8 bits,
// so its exposed value increases every 256 cycles.
// 00 = bit 9, lowest speed, /1024  4096 hz   & 0x200
// 01 = bit 3,               /16  262144 hz   & 0x08
// 10 = bit 5,               /64   65536 hz   & 0x20
// 11 = bit 7,               /256  16384 hz   & 0x80

const uint16_t timer_clock_dividers[4] = { 1024, 16, 64, 256 };

gb_timer_registers* timer_registers = (gb_timer_registers*)(memory + 0xFF04);

uint16_t timer_internal_sysclk = 0;
uint16_t timer_tima_accumulator = 0;

void timer_init(bool skip_boot_rom)
{
	if (skip_boot_rom)
	{
		timer_internal_sysclk = 0xABCC;
		timer_registers->timer_div = timer_internal_sysclk >> 8;
	}
	else
	{
		timer_internal_sysclk = 0;
		timer_registers->timer_div = 0;
	}
}

void timer_increase_div(const uint8_t clocks)
{
	timer_internal_sysclk += clocks;
	// Expose upper 8 bits
	timer_registers->timer_div = timer_internal_sysclk >> 8;
}

void timer_advance_clocks(const uint8_t clocks)
{
	timer_increase_div(clocks);

	const bool tac_timer_enable = CHECK_BIT(timer_registers->timer_tac, 2);
	if (!tac_timer_enable)
	{
		return;
	}

	const uint8_t tac_clock_select = timer_registers->timer_tac & 0b00000011;
	const uint16_t tac_divider = timer_clock_dividers[tac_clock_select];

	timer_tima_accumulator += clocks;
	if (timer_tima_accumulator >= tac_divider)
	{
		timer_tima_accumulator -= tac_divider;
		timer_registers->timer_tima++;
		if (timer_registers->timer_tima == 0)
		{
			timer_registers->timer_tima = timer_registers->timer_tma;
			interrupt_raise_flag(INTERRUPT_FLAG_TIMER);
		}
	}
}

void timer_on_div_write(const uint8_t _value)
{
	timer_internal_sysclk = 0x0000;
	timer_registers->timer_div = 0x00;
}