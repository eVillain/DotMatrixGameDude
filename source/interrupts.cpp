#include "interrupts.h"
#include "constants.h"
#include "memory.h"
#include "cpu.h"
#include <stdio.h>

constexpr uint16_t INTERRUPT_HANDLER_V_BLANK = 0x0040;
constexpr uint16_t INTERRUPT_HANDLER_LCD_STATUS = 0x0048;
constexpr uint16_t INTERRUPT_HANDLER_TIMER = 0x0050;
constexpr uint16_t INTERRUPT_HANDLER_SERIAL = 0x0058;
constexpr uint16_t INTERRUPT_HANDLER_JOYPAD = 0x0060;

constexpr uint16_t INTERRUPT_ENABLE_ADDRESS = 0xFFFF;
constexpr uint16_t INTERRUPT_FLAG_ADDRESS = 0xFF0F;

bool interrupt_master_enable = false;
bool interrupt_enable_ime_delay = false;
bool interrupt_stat_signal = false;


uint8_t* interrupt_enable = memory + INTERRUPT_ENABLE_ADDRESS;
uint8_t* interrupt_flag = memory + INTERRUPT_FLAG_ADDRESS;

void interrupt_enable_write(uint8_t value)
{
	*interrupt_enable = value;
	cpu_break_loop = true;
#if DEBUG_INTERRUPTS
	printf("Wrote Interrupt Enable value %.2X\n", value);
	const bool enable_v_blank = CHECK_BIT(*interrupt_enable, 0);
	const bool enable_lcd_stat = CHECK_BIT(*interrupt_enable, 1);
	const bool enable_timer = CHECK_BIT(*interrupt_enable, 2);
	const bool enable_serial = CHECK_BIT(*interrupt_enable, 3);
	const bool enable_joypad= CHECK_BIT(*interrupt_enable, 4);
	if (enable_v_blank)
	{
		printf("V-Blank interrupt enabled\n");
	}
	if (enable_lcd_stat)
	{
		printf("LCDS interrupt enabled\n");
	}
	if (enable_timer)
	{
		printf("Timer interrupt enabled\n");
	}
	if (enable_serial)
	{
		printf("Serial interrupt enabled\n");
	}
	if (enable_joypad)
	{
		printf("Joypad interrupt enabled\n");
	}
#endif
}

void interrupt_flag_write(uint8_t value)
{
	memory[ADDR_IO_IF] = value;
	cpu_break_loop = true;
#if DEBUG_INTERRUPTS
	printf("Wrote Interrupt Flags value %.2X\n", value);
	const bool flag_v_blank = CHECK_BIT(*interrupt_flag, 0);
	const bool flag_lcd_stat = CHECK_BIT(*interrupt_flag, 1);
	const bool flag_timer = CHECK_BIT(*interrupt_flag, 2);
	const bool flag_serial = CHECK_BIT(*interrupt_flag, 3);
	const bool flag_joypad = CHECK_BIT(*interrupt_flag, 4);
	if (flag_v_blank)
	{
		printf("V-Blank Interrupt requested - flags: %.2X\n", value);
	}
	if (flag_lcd_stat)
	{
		printf("LCD Status Interrupt requested - flags: %.2X\n", value);
	}
	if (flag_timer)
	{
		printf("Timer Interrupt requested - flags: %.2X\n", value);
	}
	if (flag_serial)
	{
		printf("Serial Interrupt requested but unimplemented - flags: %.2X\n", value);
	}
	if (flag_joypad)
	{
		printf("Joypad Interrupt requested - flags: %.2X\n", value);
	}
#endif
}

void interrupt_raise_flag(uint8_t flag)
{
	memory[ADDR_IO_IF] |= flag;
	cpu_break_loop = true;
}
//
//void interrupt_flag_update(bool new_flag, bool flag_bit)
//{
//	CHANGE_BIT(*interrupt_flag, new_flag, flag_bit);
//}
//
//void interrupt_v_blank(bool flag)
//{
//	interrupt_flag_update(flag, 0);
//#if DEBUG_INTERRUPTS
//	printf("On interrupt V-Blank: %s\n", flag ? "active" : "inactive");
//#endif
//}
//
//void interrupt_lcd_status(bool flag)
//{
//	interrupt_flag_update(flag, 1);
//#if DEBUG_INTERRUPTS
//	printf("On interrupt LCDS: %s\n", flag ? "active" : "inactive");
//#endif
//}
//
//void interrupt_timer(bool flag)
//{
//	interrupt_flag_update(flag, 2);
//#if DEBUG_INTERRUPTS
//	printf("On interrupt Timer: %s\n", flag ? "active" : "inactive");
//#endif
//}
//
//void interrupt_serial(bool flag)
//{
//	interrupt_flag_update(flag, 3);
//#if DEBUG_INTERRUPTS
//	printf("On interrupt Serial: %s\n", flag ? "active" : "inactive");
//#endif
//}
//
//void interrupt_joypad(bool flag)
//{
//	interrupt_flag_update(flag, 4);
//#if DEBUG_INTERRUPTS
//	printf("On interrupt Joypad: %s\n", flag ? "active" : "inactive");
//#endif
//}

#include "emulator_core.h"
void interrupt_jump_to(uint16_t addr)
{
	core_advance_cpu_clocks(8);
	const uint8_t pchi = (cpu_registers.pc & 0xff00) >> 8;
	const uint8_t pclo = (cpu_registers.pc & 0xff);
	cpu_registers.sp--;
	memory[cpu_registers.sp] = pchi;
	core_advance_cpu_clocks(4);
	cpu_registers.sp--;
	memory[cpu_registers.sp] = pclo;
	core_advance_cpu_clocks(4);
	cpu_registers.pc = addr;
	core_advance_cpu_clocks(4);
	interrupt_master_enable = false;
}

void interrupt_service_routine()
{
	if (!interrupt_master_enable)
	{
		// TODO: Handle halt mode here
		// If IME='0' and CPU is halted, when any interrupt is triggered by setting any IF flag to '1' with the
		// corresponding bit in IE set to '1', it takes 4 clocks to exit halt mode, even if the CPU doesn't jump to
		// the interrupt vector.
		return;
	}
	uint8_t& interrupt_enable = memory[ADDR_IO_IE];
	uint8_t& interrupt_flag = memory[ADDR_IO_IF];
	if (interrupt_enable && interrupt_flag)
	{
		const bool enable_v_blank = CHECK_BIT(interrupt_enable, 0);
		const bool enable_lcd_stat = CHECK_BIT(interrupt_enable, 1);
		const bool enable_timer = CHECK_BIT(interrupt_enable, 2);
		const bool enable_serial = CHECK_BIT(interrupt_enable, 3);
		const bool enable_joypad = CHECK_BIT(interrupt_enable, 4);
		const bool flag_v_blank = CHECK_BIT(interrupt_flag, 0);
		const bool flag_lcd_stat = CHECK_BIT(interrupt_flag, 1);
		const bool flag_timer = CHECK_BIT(interrupt_flag, 2);
		const bool flag_serial = CHECK_BIT(interrupt_flag, 3);
		const bool flag_joypad = CHECK_BIT(interrupt_flag, 4);

		if (enable_v_blank && flag_v_blank)
		{
			interrupt_jump_to(INTERRUPT_HANDLER_V_BLANK);
			CLEAR_BIT(interrupt_flag, 0);
		}
		else if (enable_lcd_stat && flag_lcd_stat)
		{
			interrupt_jump_to(INTERRUPT_HANDLER_LCD_STATUS);
			CLEAR_BIT(interrupt_flag, 1);
		}
		else if (enable_timer && flag_timer)
		{
			interrupt_jump_to(INTERRUPT_HANDLER_TIMER);
			CLEAR_BIT(interrupt_flag, 2);
		}
		else if (enable_serial && flag_serial)
		{
			interrupt_jump_to(INTERRUPT_HANDLER_SERIAL);
			CLEAR_BIT(interrupt_flag, 3);
		}
		else if (enable_joypad && flag_joypad)
		{
			interrupt_jump_to(INTERRUPT_HANDLER_JOYPAD);
			CLEAR_BIT(interrupt_flag, 4);
		}
	}
}
