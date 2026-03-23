#include "cpu.h"
#include "emulator_core.h"
#include "cpu_instructions.h"
#include "cpu_routines.h"
#include "interrupts.h"
#include "memory.h"
#include "debug_log.h"

gb_cpu_registers cpu_registers;
uint8_t cpu_current_op_code = 0;
uint32_t cpu_instruction_counter = 0;
void* cpu_current_instruction_execute = nullptr;
bool boot_rom_executed = false;
uint8_t cpu_halt_count = 0; // 0 == not halted, 1 == halt instruction, 2 == stop instruction
bool cpu_break_loop = false;
bool cpu_debug_instructions = true;

void cpu_reset(bool skip_boot_rom)
{
	if (!skip_boot_rom)
	{
		// When executing boot rom all registers are at 0
		cpu_registers.af = 0x0000;
		cpu_registers.bc = 0x0000;
		cpu_registers.de = 0x0000;
		cpu_registers.hl = 0x0000;
		cpu_registers.sp = 0x0000;
		cpu_registers.pc = 0x0000;
	}
	else
	{
		// After boot rom registers should have these values
		cpu_registers.af = 0x01B0;
		cpu_registers.bc = 0x0013;
		cpu_registers.de = 0x00D8;
		cpu_registers.hl = 0x014D;
		cpu_registers.sp = 0xFFFE;
		cpu_registers.pc = 0x0100;
		boot_rom_executed = true;
	}
}

void cpu_tick_clocks(uint32_t clocks_to_execute)
{
	const uint32_t target_clocks = core_clock_counter + clocks_to_execute;
	while (1)
	{
		//if (cpu_registers.pc == 0x02ED)
		//{
		//	cpu_debug_instructions = true;
		//}
		if (interrupt_enable_ime_delay)
		{
			// Don't handle interrupt right now, handle it after this instruction
			interrupt_enable_ime_delay = false;
			interrupt_master_enable = true;
		}
		cpu_fetch();
		cpu_execute();
		cpu_instruction_counter++;

#if CORE_LOAD_BOOT_ROM
		if (cpu_registers.pc == 0x0100)
		{
			boot_rom_executed = true;
			debug_log("Executed boot ROM. Cartridge entrypoint reached. Instruction count %i\n", cpu_instruction_counter);
		}
#else

		if (cpu_instruction_counter > 1000000 && cpu_debug_instructions)
		{
			cpu_debug_instructions = false;
			debug_log_close_file();
		}
#endif
		interrupt_service_routine();

		if (core_clock_counter >= target_clocks)
		{
			break;
		}

		if (cpu_break_loop)
		{
			cpu_break_loop = false;
			break;
		}
	}
}

void cpu_fetch()
{
	if (cpu_debug_instructions)
	{
		cpu_dump_registers(cpu_registers);
	}
	cpu_current_op_code = memory_bus_read(cpu_registers.pc++);
	const bool is_extended_cb_instruction = cpu_current_op_code == 0xCB;
	const gb_cpu_instruction& instruction = instructions[cpu_current_op_code];
	uint8_t cpu_current_instruction_cycles = cpu_instruction_cycles[cpu_current_op_code] * 2;
	cpu_current_instruction_execute = instruction.execute;

	if (is_extended_cb_instruction)
	{
		core_advance_cpu_clocks(4);
		const uint8_t cpu_current_op_code_cb = memory_bus_read(cpu_registers.pc++);
		const gb_cpu_pre_cb_instruction& cb_instruction = cb_instructions[cpu_current_op_code_cb];
		cpu_current_instruction_execute = cb_instruction.execute;
		cpu_current_instruction_cycles = cpu_cb_instruction_cycles[cpu_current_op_code_cb];
	}
}

void cpu_execute()
{
	if (!cpu_current_instruction_execute)
	{
		const gb_cpu_instruction& instruction = instructions[cpu_current_op_code];
		const uint8_t pchi = ((cpu_registers.pc - 1) & 0xff00) >> 8;
		const uint8_t pclo = ((cpu_registers.pc - 1) & 0xff);
		debug_log("Unknown instruction at: %.2X%.2X (%s), count %i\n", pchi, pclo, instruction.disassembly, cpu_instruction_counter);
		return;
	}
	// This actually executes the instruction
	((cpu_execute_op)cpu_current_instruction_execute)();
}

void cpu_dump_registers(const gb_cpu_registers& registers)
{
	const uint8_t op_code = memory_bus_read(registers.pc);
	const gb_cpu_instruction& instruction = instructions[op_code];
	const uint8_t pchi = (registers.pc & 0xff00) >> 8;
	const uint8_t pclo = (registers.pc & 0xff);
	const uint8_t sphi = (registers.sp & 0xff00) >> 8;
	const uint8_t splo = (registers.sp & 0xff);

	if (instruction.operand_length == 0)
	{
		// Bizhawk style output
		//debug_log("%.2X%.2X:  %.2X        A:%.2x F:%.2x B:%.2x C:%.2x D:%.2x E:%.2x H:%.2x L:%.2x LY:%.2x SP:%.2x%.2x  Cy:%i\n",
		//	pchi, pclo, op_code, cpu_registers.a, cpu_registers.f, cpu_registers.b, cpu_registers.c, cpu_registers.d, cpu_registers.e, cpu_registers.h, cpu_registers.l,
		//	memory[0xFF44], sphi, splo, core_clock_counter/2);
		debug_log("AF: %.2X%.2X  BC: %.2X%.2X  DE: %.2X%.2X  HL: %.2X%.2X  SP: %.2X%.2X  PC: %.2X%.2X LCDC: %.2X LCDS: %.2X LCDY: %.2X %s\n",
				cpu_registers.a, cpu_registers.f, cpu_registers.b, cpu_registers.c, cpu_registers.d, cpu_registers.e, cpu_registers.h, cpu_registers.l, sphi, splo,
				pchi, pclo, memory[0xFF40], memory[0xFF41], memory[0xFF44], instruction.disassembly);
	}
	else if (instruction.operand_length == 1)
	{
		const uint8_t operand = memory_bus_read(registers.pc + 1);
		// Bizhawk style output
		//debug_log("%.2X%.2X:  %.2X %.2X     A:%.2x F:%.2x B:%.2x C:%.2x D:%.2x E:%.2x H:%.2x L:%.2x LY:%.2x SP:%.2x%.2x  Cy:%i\n",
		//	pchi, pclo, op_code, operand, cpu_registers.a, cpu_registers.f, cpu_registers.b, cpu_registers.c, cpu_registers.d, cpu_registers.e, cpu_registers.h, cpu_registers.l,
		//	memory[0xFF44], sphi, splo, core_clock_counter/2);
		debug_log("AF: %.2X%.2X  BC: %.2X%.2X  DE: %.2X%.2X  HL: %.2X%.2X  SP: %.2X%.2X  PC: %.2X%.2X LCDC: %.2X LCDS: %.2X LCDY: %.2X %s (%.2X)\n",
				cpu_registers.a, cpu_registers.f, cpu_registers.b, cpu_registers.c, cpu_registers.d, cpu_registers.e, cpu_registers.h, cpu_registers.l, sphi, splo,
				pchi, pclo, memory[0xFF40], memory[0xFF41], memory[0xFF44], instruction.disassembly, operand);
	}
	else if (instruction.operand_length == 2)
	{
		const uint8_t op_lo = memory_bus_read(registers.pc + 1);
		const uint8_t op_hi = memory_bus_read(registers.pc + 2);
		// Bizhawk style output
		//debug_log("%.2X%.2X:  %.2X %.2X %.2X  A:%.2x F:%.2x B:%.2x C:%.2x D:%.2x E:%.2x H:%.2x L:%.2x LY:%.2x SP:%.2x%.2x  Cy:%i\n",
		//	pchi, pclo, op_code, op_lo, op_hi, cpu_registers.a, cpu_registers.f, cpu_registers.b, cpu_registers.c, cpu_registers.d, cpu_registers.e, cpu_registers.h, cpu_registers.l,
		//	memory[0xFF44], sphi, splo, core_clock_counter/2);
		debug_log("AF: %.2X%.2X  BC: %.2X%.2X  DE: %.2X%.2X  HL: %.2X%.2X  SP: %.2X%.2X  PC: %.2X%.2X LCDC: %.2X LCDS: %.2X LCDY: %.2X %s (%.2X%.2X)\n",
				cpu_registers.a, cpu_registers.f, cpu_registers.b, cpu_registers.c, cpu_registers.d, cpu_registers.e, cpu_registers.h, cpu_registers.l, sphi, splo,
				pchi, pclo, memory[0xFF40], memory[0xFF41], memory[0xFF44], instruction.disassembly, op_hi, op_lo);
	}
}

void cpu_noop() // 0x00
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_bc_nn() // 0x01
{
	cpu_routine_ld_16(cpu_registers.b, cpu_registers.c);
}

void cpu_ld_bc_a() // 0x02
{
	cpu_routine_ld_ptr_8(cpu_registers.bc, cpu_registers.a);
}

void cpu_inc_bc() // 0x03
{
	cpu_routine_inc_16(cpu_registers.bc);
}

void cpu_inc_b() // 0x04
{
	cpu_routine_inc_8(cpu_registers.b);
}

void cpu_dec_b() // 0x05
{
	cpu_routine_dec_8(cpu_registers.b);
}

void cpu_ld_b_n() // 0x06
{
	cpu_routine_ld_8(cpu_registers.b);
}

void cpu_rlca() // 0x07
{
	cpu_routine_rlca();
}

void cpu_ld_nn_sp() // 0x08
{
	cpu_routine_ld_16_sp();
}

void cpu_add_hl_bc() // 0x09
{
	cpu_routine_add_hl_16(cpu_registers.bc);
}

void cpu_ld_a_bc() // 0x0A
{
	cpu_routine_ld_ptr_16(cpu_registers.a, cpu_registers.bc);
}

void cpu_dec_bc() // 0x0B
{
	cpu_routine_dec_16(cpu_registers.bc);
}

void cpu_inc_c() // 0x0C
{
	cpu_routine_inc_8(cpu_registers.c);
}

void cpu_dec_c() // 0x0D
{
	cpu_routine_dec_8(cpu_registers.c);
}

void cpu_ld_c_n() // 0x0E
{
	cpu_routine_ld_8(cpu_registers.c);
}

void cpu_rrca() // 0x0F
{
	cpu_routine_rrca();
}

void cpu_stop() // 0x10 TODO: implement this shizzle
{
	core_advance_cpu_clocks(4);
	if (memory[cpu_registers.pc++] != 0)
	{
		debug_log("CPU - Corrupted stop at PC: %04X, should have operand 0x00\n", cpu_registers.pc);
	}
	core_advance_cpu_clocks(4);
	cpu_halt_count = 2;
	cpu_break_loop = true;
}

void cpu_ld_de_nn() //0x11
{
	cpu_routine_ld_16(cpu_registers.d, cpu_registers.e);
}

void cpu_ld_de_a() // 0x12
{
	cpu_routine_ld_ptr_8(cpu_registers.de, cpu_registers.a);
}

void cpu_inc_de() //0x13
{
	cpu_routine_inc_16(cpu_registers.de);
}

void cpu_inc_d() // 0x14
{
	cpu_routine_inc_8(cpu_registers.d);
}

void cpu_dec_d() // 0x15
{
	cpu_routine_dec_8(cpu_registers.d);
}

void cpu_ld_d_n() // 0x16
{
	cpu_routine_ld_8(cpu_registers.d);
}

void cpu_rla() // 0x17
{
	cpu_routine_rla();
}

void cpu_jr_n() // 0x18
{
	core_advance_cpu_clocks(4);
	uint8_t temp = memory_bus_read(cpu_registers.pc++);
	core_advance_cpu_clocks(4);
	cpu_registers.pc = (cpu_registers.pc + (int8_t)temp) & 0xFFFF;
	core_advance_cpu_clocks(4);
}

void cpu_add_hl_de() // 0x19
{
	cpu_routine_add_hl_16(cpu_registers.de);
}

void cpu_ld_a_de() // 0x1A
{
	cpu_routine_ld_ptr_16(cpu_registers.a, cpu_registers.de);
}

void cpu_dec_de() // 0x1B
{
	cpu_routine_dec_16(cpu_registers.de);
}

void cpu_inc_e() // 0x1C
{
	cpu_routine_inc_8(cpu_registers.e);
}

void cpu_dec_e() // 0x1D
{
	cpu_routine_dec_8(cpu_registers.e);
}

void cpu_ld_e_n() // 0x1E
{
	cpu_routine_ld_8(cpu_registers.e);
}

void cpu_rra() // 0x1F
{
	cpu_routine_rra();
}

void cpu_jr_nz_n() // 0x20
{
	cpu_routine_jr_conditional_nn(GET_FLAG_ZERO == 0);
}

void cpu_ld_hl_nn() // 0x21
{
	cpu_routine_ld_16(cpu_registers.h, cpu_registers.l);
}

void cpu_ldi_hl_a() // 0x22
{
	core_advance_cpu_clocks(4);
	memory_bus_write(cpu_registers.hl, cpu_registers.a);
	cpu_registers.hl = (cpu_registers.hl + 1) & 0xFFFF;
	core_advance_cpu_clocks(4);
}

void cpu_inc_hl() // 0x23
{
	cpu_routine_inc_16(cpu_registers.hl);
}

void cpu_inc_h() // 0x24
{
	cpu_routine_inc_8(cpu_registers.h);
}

void cpu_dec_h() // 0x25
{
	cpu_routine_dec_8(cpu_registers.h);
}

void cpu_ld_h_n() // 0x26
{
	cpu_routine_ld_8(cpu_registers.h);
}

void cpu_daa() // 0x27
{
	//uint32_t temp = (((uint32_t)cpu_registers.a) << (3 + 1))
	//	| ((((uint32_t)cpu_registers.f >> 4) & 7) << 1);
	//cpu_registers.a = gb_daa_table[temp];
	//cpu_registers.f = gb_daa_table[temp + 1];
	if (!GET_FLAG_SUBTRACT)
	{
		// after an addition, adjust if (half-)carry occurred or if result is out of bounds
		if (GET_FLAG_CARRY || cpu_registers.a > 0x99)
		{
			cpu_registers.a += 0x60; SET_FLAG_CARRY(1);
		}
		if (GET_FLAG_HALF_CARRY || (cpu_registers.a & 0x0F) > 0x09)
		{
			cpu_registers.a += 0x6;
		}
	}
	else 
	{ 
		// after a subtraction, only adjust if (half-)carry occurred
		if (GET_FLAG_CARRY)
		{
			cpu_registers.a -= 0x60;
		}
		if (GET_FLAG_HALF_CARRY) 
		{
			cpu_registers.a -= 0x6;
		}
	}
	// these flags are always updated
	SET_FLAG_ZERO((cpu_registers.a == 0)); // the usual z flag
	SET_FLAG_HALF_CARRY(0); // h flag is always cleared
	core_advance_cpu_clocks(4);
}

void cpu_jr_z_n() // 0x28
{
	cpu_routine_jr_conditional_nn(GET_FLAG_ZERO);
}

void cpu_add_hl_hl() // 0x29
{
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY((cpu_registers.hl & 0x8000) != 0);
	SET_FLAG_HALF_CARRY((cpu_registers.hl & 0x0800) != 0);
	cpu_registers.hl = (cpu_registers.hl << 1) & 0xFFFF;
	core_advance_cpu_clocks(8);
}

void cpu_ldi_a_hl() // 0x2A
{
	core_advance_cpu_clocks(4);
	cpu_registers.a = memory_bus_read(cpu_registers.hl);
	cpu_registers.hl = (cpu_registers.hl + 1) & 0xFFFF;
	core_advance_cpu_clocks(4);
}

void cpu_dec_hl() // 0x2B
{
	cpu_routine_dec_16(cpu_registers.hl);
}

void cpu_inc_l() // 0x2C
{
	cpu_routine_inc_8(cpu_registers.l);
}

void cpu_dec_l() // 0x2D
{
	cpu_routine_dec_8(cpu_registers.l);
}

void cpu_ld_l_n() // 0x2E
{
	cpu_routine_ld_8(cpu_registers.l);
}

void cpu_cpl() // 0x2F
{
	SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY(1);
	cpu_registers.a = ~cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_jr_nc_n() // 0x30
{
	cpu_routine_jr_conditional_nn(GET_FLAG_CARRY == 0);
}

void cpu_ld_sp_nn() // 0x31
{
	cpu_routine_ld_16(cpu_registers.s, cpu_registers.p);
}

void cpu_ldd_hl_a() // 0x32
{
	core_advance_cpu_clocks(4);
	memory_bus_write(cpu_registers.hl, cpu_registers.a);
	cpu_registers.hl = (cpu_registers.hl - 1) & 0xFFFF;
	core_advance_cpu_clocks(4);
}

void cpu_inc_sp() // 0x33
{
	cpu_routine_inc_16(cpu_registers.sp);
}

void cpu_inc__hl() // 0x34
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY((temp & 0xF) == 0xF);
	temp = (temp + 1) & 0xFF;
	SET_FLAG_ZERO(temp == 0);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_dec__hl() // 0x35
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY((temp & 0xF) == 0x0);
	temp = (temp - 1) & 0xFF;
	SET_FLAG_ZERO((temp == 0));
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_ld_hl_n() // 0x36
{
	core_advance_cpu_clocks(4);
	uint8_t temp = memory_bus_read(cpu_registers.pc++);
	core_advance_cpu_clocks(4);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_scf() // 0x37
{
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY(1);
	core_advance_cpu_clocks(4);
}

void cpu_jr_c_n() // 0x38
{
	cpu_routine_jr_conditional_nn(GET_FLAG_CARRY);
}

void cpu_add_hl_sp() // 0x39
{
	cpu_routine_add_hl_16(cpu_registers.sp);
}

void cpu_ldd_a_hl() // 0x3A
{
	core_advance_cpu_clocks(4);
	cpu_registers.a = memory_bus_read(cpu_registers.hl);
	cpu_registers.hl = (cpu_registers.hl - 1) & 0xFFFF;
	core_advance_cpu_clocks(4);
}

void cpu_dec_sp() // 0x3B
{
	cpu_routine_dec_16(cpu_registers.sp);
}

void cpu_inc_a() // 0x3C
{
	cpu_routine_inc_8(cpu_registers.a);
}

void cpu_dec_a() // 0x3D
{
	cpu_routine_dec_8(cpu_registers.a);
}

void cpu_ld_a_n() // 0x3E
{
	cpu_routine_ld_8(cpu_registers.a);
}

void cpu_ccf() // 0x3F
{
	SET_FLAG_CARRY(!GET_FLAG_CARRY);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_b() // 0x40
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_c() // 0x41
{
	cpu_registers.b = cpu_registers.c;
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_d() // 0x42
{
	cpu_registers.b = cpu_registers.d;
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_e() // 0x43
{
	cpu_registers.b = cpu_registers.e;
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_h() // 0x44
{
	cpu_registers.b = cpu_registers.h;
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_l() // 0x45
{
	cpu_registers.b = cpu_registers.l;
	core_advance_cpu_clocks(4);
}

void cpu_ld_b_hl() // 0x46
{
	cpu_routine_ld_ptr_16(cpu_registers.b, cpu_registers.hl);
}

void cpu_ld_b_a() // 0x47
{
	cpu_registers.b = cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_b() // 0x48
{
	cpu_registers.c = cpu_registers.b;
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_c() // 0x49
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_d() // 0x4A
{
	cpu_registers.c = cpu_registers.d;
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_e() // 0x4B
{
	cpu_registers.c = cpu_registers.e;
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_h() // 0x4B
{
	cpu_registers.c = cpu_registers.h;
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_l() // 0x4B
{
	cpu_registers.c = cpu_registers.l;
	core_advance_cpu_clocks(4);
}

void cpu_ld_c_hl() // 0x4E
{
	cpu_routine_ld_ptr_16(cpu_registers.c, cpu_registers.hl);
}

void cpu_ld_c_a() // 0x4F
{
	cpu_registers.c = cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_b() // 0x50
{
	cpu_registers.d = cpu_registers.b;
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_c() // 0x51
{
	cpu_registers.d = cpu_registers.c;
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_d() // 0x52
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_e() // 0x53
{
	cpu_registers.d = cpu_registers.e;
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_h() // 0x54
{
	cpu_registers.d = cpu_registers.h;
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_l() // 0x55
{
	cpu_registers.d = cpu_registers.l;
	core_advance_cpu_clocks(4);
}

void cpu_ld_d_hl() // 0x56
{
	cpu_routine_ld_ptr_16(cpu_registers.d, cpu_registers.hl);
}

void cpu_ld_d_a() // 0x57
{
	cpu_registers.d = cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_b() // 0x58
{
	cpu_registers.e = cpu_registers.b;
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_c() // 0x59
{
	cpu_registers.e = cpu_registers.c;
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_d() // 0x5A
{
	cpu_registers.e = cpu_registers.d;
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_e() // 0x5B
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_h() // 0x5C
{
	cpu_registers.e = cpu_registers.h;
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_l() // 0x5D
{
	cpu_registers.e = cpu_registers.l;
	core_advance_cpu_clocks(4);
}

void cpu_ld_e_hl() // 0x5E
{
	cpu_routine_ld_ptr_16(cpu_registers.e, cpu_registers.hl);
}

void cpu_ld_e_a() // 0x5F
{
	cpu_registers.e = cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_b() // 0x60
{
	cpu_registers.h = cpu_registers.b;
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_c() // 0x61
{
	cpu_registers.h = cpu_registers.c;
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_d() // 0x62
{
	cpu_registers.h = cpu_registers.d;
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_e() // 0x63
{
	cpu_registers.h = cpu_registers.e;
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_h() // 0x64
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_l() // 0x65
{
	cpu_registers.h = cpu_registers.l;
	core_advance_cpu_clocks(4);
}

void cpu_ld_h_hl() //0x66
{
	cpu_routine_ld_ptr_16(cpu_registers.h, cpu_registers.hl);
}

void cpu_ld_h_a() // 0x67
{
	cpu_registers.h = cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_b() // 0x68
{
	cpu_registers.l = cpu_registers.b;
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_c() // 0x69
{
	cpu_registers.l = cpu_registers.c;
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_d() // 0x6A
{
	cpu_registers.l = cpu_registers.d;
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_e() // 0x6B
{
	cpu_registers.l = cpu_registers.e;
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_h() // 0x6C
{
	cpu_registers.l = cpu_registers.h;
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_l() // 0x6D
{
	core_advance_cpu_clocks(4);
}

void cpu_ld_l_hl() // 0x6E
{
	cpu_routine_ld_ptr_16(cpu_registers.l, cpu_registers.hl);
}

void cpu_ld_l_a() // 0x6F
{
	cpu_registers.l = cpu_registers.a;
	core_advance_cpu_clocks(4);
}

void cpu_ld_hl_b() // 0x70
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.b);
}

void cpu_ld_hl_c() // 0x71
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.c);
}

void cpu_ld_hl_d() // 0x72
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.d);
}

void cpu_ld_hl_e() // 0x73
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.e);
}

void cpu_ld_hl_h() // 0x74
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.h);
}

void cpu_ld_hl_l() // 0x75
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.l);
}

void cpu_halt() // 0x76
{
	core_advance_cpu_clocks(4);
	if (interrupt_master_enable)
	{
		cpu_halt_count = 1;
	}
	else
	{
		// TODO: Handle cpu halt bug here
		//if (mem->IO_Ports[IF_REG - 0xFF00]
		//	& mem->HighRAM[IE_REG - 0xFF80] & 0x1F)
		//{
		//	// The halt bug happens even in GBC, not only DMG
		//	GameBoy.Emulator.halt_bug = 1;
		//}
		//else
		{
			cpu_halt_count = 1;
		}
	}
	cpu_break_loop = true;
}

void cpu_ld_hl_a() // 0x77
{
	cpu_routine_ld_ptr_8(cpu_registers.hl, cpu_registers.a);
}

void cpu_ld_a_b() // 0x78
{
	cpu_registers.a = cpu_registers.b;
	core_advance_cpu_clocks(4);
}

void cpu_ld_a_c() // 0x79
{
	cpu_registers.a = cpu_registers.c;
	core_advance_cpu_clocks(4);
}

void cpu_ld_a_d() // 0x7A
{
	cpu_registers.a = cpu_registers.d;
	core_advance_cpu_clocks(4);
}

void cpu_ld_a_e() // 0x7B
{
	cpu_registers.a = cpu_registers.e;
	core_advance_cpu_clocks(4);
}

void cpu_ld_a_h() // 0x7C
{
	cpu_registers.a = cpu_registers.h;
	core_advance_cpu_clocks(4);
}

void cpu_ld_a_l() // 0x7D
{
	cpu_registers.a = cpu_registers.l;
	core_advance_cpu_clocks(4);
}

void cpu_ld_a_hl() // 0x7E
{
	cpu_routine_ld_ptr_16(cpu_registers.a, cpu_registers.hl);
}

void cpu_ld_a_a() // 0x7F
{
	core_advance_cpu_clocks(4);
}

void cpu_add_a_b() // 0x80
{
	cpu_routine_add_a_8(cpu_registers.b);
}

void cpu_add_a_c() // 0x81
{
	cpu_routine_add_a_8(cpu_registers.c);
}

void cpu_add_a_d() // 0x82
{
	cpu_routine_add_a_8(cpu_registers.d);
}

void cpu_add_a_e() // 0x83
{
	cpu_routine_add_a_8(cpu_registers.e);
}

void cpu_add_a_h() // 0x84
{
	cpu_routine_add_a_8(cpu_registers.h);
}

void cpu_add_a_l() // 0x85
{
	cpu_routine_add_a_8(cpu_registers.l);
}

void cpu_add_a_hl() // 0x86
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	uint32_t temp = cpu_registers.a;
	uint32_t temp2 = memory_bus_read(cpu_registers.hl);
	SET_FLAG_HALF_CARRY(((temp & 0xF) + (temp2 & 0xF)) > 0xF);
	cpu_registers.a += temp2;
	SET_FLAG_ZERO(cpu_registers.a == 0);
	SET_FLAG_CARRY(temp > cpu_registers.a);
	core_advance_cpu_clocks(4);
}

void cpu_add_a_a() // 0x87
{
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY((cpu_registers.a & BIT(3)) != 0);
	SET_FLAG_CARRY((cpu_registers.a & BIT(7)) != 0);
	cpu_registers.a += cpu_registers.a;
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_adc_a_b() // 0x88
{
	cpu_routine_adc_a_8(cpu_registers.b);
}

void cpu_adc_a_c() // 0x89
{
	cpu_routine_adc_a_8(cpu_registers.c);
}

void cpu_adc_a_d() // 0x8A
{
	cpu_routine_adc_a_8(cpu_registers.d);
}

void cpu_adc_a_e() // 0x8B
{
	cpu_routine_adc_a_8(cpu_registers.e);
}

void cpu_adc_a_h() // 0x8C
{
	cpu_routine_adc_a_8(cpu_registers.h);
}

void cpu_adc_a_l() // 0x8D
{
	cpu_routine_adc_a_8(cpu_registers.l);
}

void cpu_adc_a_hl() // 0x8E
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	uint32_t temp2 = cpu_registers.a + temp + GET_FLAG_CARRY;
	SET_FLAG_HALF_CARRY((((cpu_registers.a & 0xF) + (temp & 0xF)) + GET_FLAG_CARRY) > 0xF);
	SET_FLAG_CARRY(temp2 > 0xFF);
	temp2 &= 0xFF;
	cpu_registers.a = temp2;
	SET_FLAG_ZERO(temp2 == 0);
	core_advance_cpu_clocks(4);
}

void cpu_adc_a_a() // 0x8F
{
	SET_FLAG_SUBTRACT(0);
	uint32_t temp = (((uint32_t)cpu_registers.a) << 1) + GET_FLAG_CARRY;
	// Carry flag not needed to test this
	SET_FLAG_HALF_CARRY((cpu_registers.a & 0x08) != 0);
	SET_FLAG_CARRY(temp > 0xFF);
	temp &= 0xFF;
	cpu_registers.a = temp;
	SET_FLAG_ZERO(temp == 0);
	core_advance_cpu_clocks(4);
}

void cpu_sub_a_b() // 0x90
{
	cpu_routine_sub_a_8(cpu_registers.b);
}

void cpu_sub_a_c() // 0x91
{
	cpu_routine_sub_a_8(cpu_registers.c);
}

void cpu_sub_a_d() // 0x92
{
	cpu_routine_sub_a_8(cpu_registers.d);
}

void cpu_sub_a_e() // 0x93
{
	cpu_routine_sub_a_8(cpu_registers.e);
}

void cpu_sub_a_h() // 0x94
{
	cpu_routine_sub_a_8(cpu_registers.h);
}

void cpu_sub_a_l() // 0x95
{
	cpu_routine_sub_a_8(cpu_registers.l);
}

void cpu_sub_a_hl() // 0x96
{
	core_advance_cpu_clocks(4);
	uint8_t temp = memory_bus_read(cpu_registers.hl);
	SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY((cpu_registers.a & 0xF) < (temp & 0xF));
	SET_FLAG_CARRY(cpu_registers.a < temp);
	cpu_registers.a -= temp;
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_sub_a_a() // 0x97
{
	SET_FLAG_ZERO(1);
	SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY(0);
	cpu_registers.a = 0;
	core_advance_cpu_clocks(4);
}

void cpu_sbc_a_b() // 0x98
{
	cpu_routine_sbc_a_8(cpu_registers.b);
}

void cpu_sbc_a_c() // 0x99
{
	cpu_routine_sbc_a_8(cpu_registers.c);
}

void cpu_sbc_a_d() // 0x9A
{
	cpu_routine_sbc_a_8(cpu_registers.d);
}

void cpu_sbc_a_e() // 0x9B
{
	cpu_routine_sbc_a_8(cpu_registers.e);
}

void cpu_sbc_a_h() // 0x9C
{
	cpu_routine_sbc_a_8(cpu_registers.h);
}

void cpu_sbc_a_l() // 0x9D
{
	cpu_routine_sbc_a_8(cpu_registers.l);
}

void cpu_sbc_a_hl() // 0x9E
{
	core_advance_cpu_clocks(4);
	uint32_t temp2 = memory_bus_read(cpu_registers.hl);
	uint32_t temp = cpu_registers.a - temp2 - ((GET_FLAG_CARRY) ? 1 : 0);
	cpu_registers.f = ((temp & ~0xFF) ? (1UL << 4) : 0)
		| ((temp & 0xFF) ? 0 : (1UL << 7))
		| (1UL << 6);
	//SET_FLAG_CARRY((temp & ~0xFF));
	//SET_FLAG_ZERO((temp & 0xFF));
	//SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY(((cpu_registers.a ^ temp2 ^ temp) & 0x10) != 0);
	cpu_registers.a = temp;
	core_advance_cpu_clocks(4);
}

void cpu_sbc_a_a() // 0x9F
{
	if (GET_FLAG_CARRY)
	{
		cpu_registers.a = 0xFF;
		SET_FLAG_CARRY(1);
		SET_FLAG_HALF_CARRY(1);
		SET_FLAG_ZERO(0);
	}
	else
	{
		cpu_registers.a = 0;
		SET_FLAG_CARRY(0);
		SET_FLAG_HALF_CARRY(0);
		SET_FLAG_ZERO(1);
	}
	SET_FLAG_SUBTRACT(1);
	core_advance_cpu_clocks(4);
}

void cpu_and_b() // 0xA0
{
	cpu_routine_and_a_8(cpu_registers.b);
}

void cpu_and_c() // 0xA1
{
	cpu_routine_and_a_8(cpu_registers.c);
}

void cpu_and_d() // 0xA2
{
	cpu_routine_and_a_8(cpu_registers.d);
}

void cpu_and_e() // 0xA3
{
	cpu_routine_and_a_8(cpu_registers.e);
}

void cpu_and_h() // 0xA4
{
	cpu_routine_and_a_8(cpu_registers.h);
}

void cpu_and_l() // 0xA5
{
	cpu_routine_and_a_8(cpu_registers.l);
}

void cpu_and_hl() // 0xA6
{
	core_advance_cpu_clocks(4);
	SET_FLAG_HALF_CARRY(1);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	cpu_registers.a &= memory_bus_read(cpu_registers.hl);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_and_a() // 0xA7
{
	SET_FLAG_HALF_CARRY(1);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_xor_b() // 0xA8
{
	cpu_routine_xor_a_8(cpu_registers.b);
}

void cpu_xor_c() // 0xA9
{
	cpu_routine_xor_a_8(cpu_registers.c);
}

void cpu_xor_d() // 0xAA
{
	cpu_routine_xor_a_8(cpu_registers.d);
}

void cpu_xor_e() // 0xAB
{
	cpu_routine_xor_a_8(cpu_registers.e);
}

void cpu_xor_h() // 0xAC
{
	cpu_routine_xor_a_8(cpu_registers.h);
}

void cpu_xor_l() // 0xAD
{
	cpu_routine_xor_a_8(cpu_registers.l);
}

void cpu_xor_hl() // 0xAE
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(0);
	cpu_registers.a ^= memory_bus_read(cpu_registers.hl);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_xor_a() // 0xAF
{
	cpu_registers.a = 0;
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_ZERO(1);
	core_advance_cpu_clocks(4);
}

void cpu_or_b() // 0xB0
{
	cpu_routine_or_a_8(cpu_registers.b);
}

void cpu_or_c() // 0xB1
{
	cpu_routine_or_a_8(cpu_registers.c);
}

void cpu_or_d() // 0xB2
{
	cpu_routine_or_a_8(cpu_registers.d);
}

void cpu_or_e() // 0xB3
{
	cpu_routine_or_a_8(cpu_registers.e);
}

void cpu_or_h() // 0xB4
{
	cpu_routine_or_a_8(cpu_registers.h);
}

void cpu_or_l() // 0xB5
{
	cpu_routine_or_a_8(cpu_registers.l);
}

void cpu_or_hl() // 0xB6
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(0);
	cpu_registers.a |= memory_bus_read(cpu_registers.hl);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_or_a() // 0xB7
{
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_cp_b() // 0xB8
{
	cpu_routine_cp_a_8(cpu_registers.b);
}

void cpu_cp_c() // 0xB9
{
	cpu_routine_cp_a_8(cpu_registers.c);
}

void cpu_cp_d() // 0xBA
{
	cpu_routine_cp_a_8(cpu_registers.d);
}

void cpu_cp_e() // 0xBB
{
	cpu_routine_cp_a_8(cpu_registers.e);
}

void cpu_cp_h() // 0xBC
{
	cpu_routine_cp_a_8(cpu_registers.h);
}

void cpu_cp_l() // 0xBD
{
	cpu_routine_cp_a_8(cpu_registers.l);
}

void cpu_cp_hl() // 0xBE
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(1);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	SET_FLAG_HALF_CARRY((cpu_registers.a & 0xF) < (temp & 0xF));
	SET_FLAG_CARRY((uint32_t)cpu_registers.a < temp);
	SET_FLAG_ZERO(cpu_registers.a == temp);
	core_advance_cpu_clocks(4);
}

void cpu_cp_a() // 0xBF
{
	SET_FLAG_SUBTRACT(1);
	SET_FLAG_ZERO(1);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY(0);
	core_advance_cpu_clocks(4);
}

void cpu_ret_nz() // 0xC0
{
	cpu_routine_ret_conditional(GET_FLAG_ZERO == 0);
}

void cpu_pop_bc() // 0xC1
{
	cpu_routine_pop_16(cpu_registers.b, cpu_registers.c);
}

void cpu_jp_nz_nn() // 0xC2
{
	cpu_routine_jp_conditional_nnnn(GET_FLAG_ZERO == 0);
}

void cpu_jp_nn() // 0xC3
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	temp |= ((uint32_t)memory_bus_read(cpu_registers.pc++)) << 8;
	cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	cpu_registers.pc = temp;
	core_advance_cpu_clocks(4);
}

void cpu_call_nz_nn() // 0xC4
{
	cpu_routine_call_conditional_nnnn(GET_FLAG_ZERO == 0);
}

void cpu_push_bc() // 0xC5
{
	cpu_routine_push_16(cpu_registers.b, cpu_registers.c);
}

void cpu_add_a_n() // 0xC6
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	uint32_t temp = cpu_registers.a;
	uint32_t temp2 = memory_bus_read(cpu_registers.pc++);
	SET_FLAG_HALF_CARRY(((temp & 0xF) + (temp2 & 0xF)) > 0xF);
	cpu_registers.a += temp2;
	SET_FLAG_ZERO(cpu_registers.a == 0);
	SET_FLAG_CARRY(temp > cpu_registers.a);
	core_advance_cpu_clocks(4);
}

void cpu_rst_00() // 0xC7
{
	cpu_routine_rst_nnnn(0x0000);
}

void cpu_ret_z() // 0xC8
{
	cpu_routine_ret_conditional(GET_FLAG_ZERO);
}

void cpu_ret() // 0xC9
{
	core_advance_cpu_clocks(4);
	uint16_t temp = memory_bus_read(cpu_registers.sp++);
	core_advance_cpu_clocks(4);
	temp |= ((uint16_t)memory_bus_read(cpu_registers.sp++)) << 8;
	core_advance_cpu_clocks(4);
	cpu_registers.pc = temp;
	core_advance_cpu_clocks(4);
}

void cpu_jp_z_nn() // 0xCA
{
	cpu_routine_jp_conditional_nnnn(GET_FLAG_ZERO);
}

void cpu_call_z_nn() // 0xCC
{
	cpu_routine_call_conditional_nnnn(GET_FLAG_ZERO);
}

void cpu_call_nn() // 0xCD
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	//cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	temp |= ((uint32_t)memory_bus_read(cpu_registers.pc++)) << 8;
	//cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(8);
	cpu_registers.sp--;
	//cpu_registers.sp &= 0xFFFF;
	const uint8_t pchi = (cpu_registers.pc & 0xff00) >> 8;
	memory_bus_write(cpu_registers.sp, pchi);
	core_advance_cpu_clocks(4);
	cpu_registers.sp--;
	//cpu_registers.sp &= 0xFFFF;
	const uint8_t pclo = (cpu_registers.pc & 0xff);
	memory_bus_write(cpu_registers.sp, pclo);
	cpu_registers.pc = temp;
	core_advance_cpu_clocks(4);
}

void cpu_adc_a_n() // 0xCE
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	uint32_t temp2 = cpu_registers.a + temp + GET_FLAG_CARRY;
	SET_FLAG_HALF_CARRY((((cpu_registers.a & 0xF) + (temp & 0xF)) + GET_FLAG_CARRY) > 0xF);
	SET_FLAG_CARRY(temp2 > 0xFF);
	cpu_registers.a = (temp2 & 0xFF);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_rst_08() // 0xCF
{
	cpu_routine_rst_nnnn(0x0008);
}

void cpu_ret_nc() // 0xD0
{
	cpu_routine_ret_conditional(GET_FLAG_CARRY == 0);
}

void cpu_pop_de() // 0xD1
{
	cpu_routine_pop_16(cpu_registers.d, cpu_registers.e);
}

void cpu_jp_nc_nn() // 0xD2
{
	cpu_routine_jp_conditional_nnnn(GET_FLAG_CARRY == 0);
}

void cpu_call_nc_nn() // 0xD4
{
	cpu_routine_call_conditional_nnnn(GET_FLAG_CARRY == 0);
}

void cpu_push_de() // 0xD5
{
	cpu_routine_push_16(cpu_registers.d, cpu_registers.e);
}

void cpu_sub_a_n() // 0xD6
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY((cpu_registers.a & 0xF) < (temp & 0xF));
	SET_FLAG_CARRY(cpu_registers.a < temp);
	cpu_registers.a -= temp;
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_rst_10() // 0xD7
{
	cpu_routine_rst_nnnn(0x0010);
}

void cpu_ret_c() // 0xD8
{
	cpu_routine_ret_conditional(GET_FLAG_CARRY);
}

void cpu_reti() // 0xD9
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.sp++);
	cpu_registers.sp &= 0xFFFF;
	core_advance_cpu_clocks(4);
	temp |= ((uint32_t)memory_bus_read(cpu_registers.sp++)) << 8;
	cpu_registers.sp &= 0xFFFF;
	core_advance_cpu_clocks(4);
	cpu_registers.pc = temp;
	interrupt_master_enable = true;
	core_advance_cpu_clocks(4);
	cpu_break_loop = true;
}

void cpu_jp_c_nn() //0xDA
{
	cpu_routine_jp_conditional_nnnn(GET_FLAG_CARRY);
}

void cpu_call_c_nn() // 0xDC
{
	cpu_routine_call_conditional_nnnn(GET_FLAG_CARRY)
}

void cpu_sbc_a_n() // 0xDE
{
	core_advance_cpu_clocks(4);
	uint16_t temp2 = memory_bus_read(cpu_registers.pc++);
	uint16_t temp = cpu_registers.a - (temp2 + GET_FLAG_CARRY);
	cpu_registers.f = ((temp & ~0xFF) ? (1UL << 4) : 0)
		| ((temp & 0xFF) ? 0 : (1UL << 7))
		| (1UL << 6);
	//SET_FLAG_CARRY(temp & ~0xFF);
	//SET_FLAG_ZERO(temp == 0);
	//SET_FLAG_SUBTRACT(1);
	SET_FLAG_HALF_CARRY(((cpu_registers.a ^ temp2 ^ temp) & 0x10) != 0);
	cpu_registers.a = temp;
	core_advance_cpu_clocks(4);
}

void cpu_rst_18() // 0xDF
{
	cpu_routine_rst_nnnn(0x0018);
}

void cpu_ldh_n_a() // 0xE0
{
	core_advance_cpu_clocks(4);
	uint32_t temp = 0xFF00 + (uint32_t)memory_bus_read(cpu_registers.pc++);
	core_advance_cpu_clocks(4);
	memory_bus_write(temp, cpu_registers.a);
	core_advance_cpu_clocks(4);
}

void cpu_pop_hl() // 0xE1
{
	cpu_routine_pop_16(cpu_registers.h, cpu_registers.l);
}

void cpu_ldh_c_a() // 0xE2
{
	core_advance_cpu_clocks(4);
	memory_bus_write(0xFF00 + (uint32_t)cpu_registers.c, cpu_registers.a);
	core_advance_cpu_clocks(4);
}

void cpu_push_hl() // 0xE5
{
	cpu_routine_push_16(cpu_registers.h, cpu_registers.l);
}

void cpu_and_n() // 0xE6
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(1);
	cpu_registers.a &= memory_bus_read(cpu_registers.pc++);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_rst_20() // 0xE7
{
	cpu_routine_rst_nnnn(0x0020);
}

void cpu_add_sp_d() // 0xE8
{
	core_advance_cpu_clocks(4);
	int8_t temp = (int8_t)memory_bus_read(cpu_registers.pc++);
	SET_FLAG_ZERO(0);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(((cpu_registers.sp & 0x00FF) + (temp & 0x00FF)) > 0x00FF);
	SET_FLAG_HALF_CARRY(((cpu_registers.sp & 0x000F) + (temp & 0x000F)) > 0x000F);
	cpu_registers.sp = (cpu_registers.sp + temp);
	core_advance_cpu_clocks(12);
}

void cpu_jp_hl() // 0xE9
{
	cpu_registers.pc = cpu_registers.hl;
	core_advance_cpu_clocks(4);
}

void cpu_ld_nn_a() // 0xEA
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	temp |= ((uint32_t)memory_bus_read(cpu_registers.pc++)) << 8;
	cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	memory_bus_write(temp, cpu_registers.a);
	core_advance_cpu_clocks(4);
}

void cpu_xor_n() // 0xEE
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(0);
	cpu_registers.a ^= memory_bus_read(cpu_registers.pc++);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_rst_28() // 0xEF
{
	cpu_routine_rst_nnnn(0x0028);
}

void cpu_ldh_a_n() // 0xF0
{
	core_advance_cpu_clocks(4);
	uint32_t temp = 0xFF00 + (uint32_t)memory_bus_read(cpu_registers.pc++);
	core_advance_cpu_clocks(4);
	cpu_registers.a = memory_bus_read(temp);
	core_advance_cpu_clocks(4);
}

void cpu_pop_af() // 0xF1
{
	cpu_routine_pop_16(cpu_registers.a, cpu_registers.f);
	cpu_registers.f &= 0xF0; // All flags are reset
}

void cpu_ldh_a_c() // 0xF2
{
	core_advance_cpu_clocks(4);
	cpu_registers.a = memory_bus_read(0xFF00 + cpu_registers.c);
	core_advance_cpu_clocks(4);
}

void cpu_di() // 0xF3
{
	interrupt_master_enable = false;
	interrupt_enable_ime_delay = 0;
	core_advance_cpu_clocks(4);
}

void cpu_push_af() // 0xF5
{
	cpu_routine_push_16(cpu_registers.a, cpu_registers.f);
}

void cpu_or_n() // 0xF6
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(0);
	SET_FLAG_HALF_CARRY(0);
	cpu_registers.a |= memory_bus_read(cpu_registers.pc++);
	SET_FLAG_ZERO(cpu_registers.a == 0);
	core_advance_cpu_clocks(4);
}

void cpu_rst_30() // 0xF7
{
	cpu_routine_rst_nnnn(0x0030);
}

void cpu_ld_hl_sp_d() // 0xF8
{
	core_advance_cpu_clocks(4);
	int8_t temp = (int8_t)memory_bus_read(cpu_registers.pc++);
	cpu_registers.pc &= 0xFFFF;
	int16_t res = (int16_t)cpu_registers.sp + temp;
	cpu_registers.hl = res & 0xFFFF;
	SET_FLAG_ZERO(0);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_CARRY(((cpu_registers.sp & 0x00FF) + (temp & 0x00FF)) > 0x00FF);
	SET_FLAG_HALF_CARRY(((cpu_registers.sp & 0x000F) + (temp & 0x000F)) > 0x000F);
	core_advance_cpu_clocks(8);
}

void cpu_ld_sp_hl() // 0xF9
{
	cpu_registers.sp = cpu_registers.hl;
	core_advance_cpu_clocks(8);
}

void cpu_ld_a_nn() // 0xFA
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	temp |= ((uint32_t)memory_bus_read(cpu_registers.pc++)) << 8;
	cpu_registers.pc &= 0xFFFF;
	core_advance_cpu_clocks(4);
	cpu_registers.a = memory_bus_read(temp);
	core_advance_cpu_clocks(4);
}

void cpu_ei() // 0xFB
{
	interrupt_enable_ime_delay = true;
	core_advance_cpu_clocks(4);
}

void cpu_cp_n() // 0xFE
{
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(1);
	uint32_t temp = memory_bus_read(cpu_registers.pc++);
	uint32_t temp2 = cpu_registers.a;
	SET_FLAG_HALF_CARRY((temp2 & 0xF) < (temp & 0xF));
	SET_FLAG_CARRY(temp2 < temp);
	SET_FLAG_ZERO(temp2 == temp);
	core_advance_cpu_clocks(4);
}

void cpu_rst_38() // 0xFF
{
	cpu_routine_rst_nnnn(0x0038);
}

/* CB PREFIXED INSTRUCTIONS */

void cpu_cb_rlc_b() // 0x00
{
	cpu_routine_rlc_8(cpu_registers.b);
}

void cpu_cb_rlc_c() // 0x01
{
	cpu_routine_rlc_8(cpu_registers.c);
}

void cpu_cb_rlc_d() // 0x02
{
	cpu_routine_rlc_8(cpu_registers.d);
}

void cpu_cb_rlc_e() // 0x03
{
	cpu_routine_rlc_8(cpu_registers.e);
}

void cpu_cb_rlc_h() // 0x04
{
	cpu_routine_rlc_8(cpu_registers.h);
}

void cpu_cb_rlc_l() // 0x05
{
	cpu_routine_rlc_8(cpu_registers.l);
}

void cpu_cb_rlc_hl() // 0x06
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY((temp & 0x80) != 0);
	temp = (temp << 1) | GET_FLAG_CARRY;
	SET_FLAG_ZERO(temp == 0);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_cb_rlc_a() // 0x07
{
	cpu_routine_rlc_8(cpu_registers.a);
}

void cpu_cb_rrc_b() // 0x08
{
	cpu_routine_rrc_8(cpu_registers.b);
}

void cpu_cb_rrc_c() // 0x09
{
	cpu_routine_rrc_8(cpu_registers.c);
}

void cpu_cb_rrc_d() // 0x0A
{
	cpu_routine_rrc_8(cpu_registers.d);
}

void cpu_cb_rrc_e() // 0x0B
{
	cpu_routine_rrc_8(cpu_registers.e);
}

void cpu_cb_rrc_h() // 0x0C
{
	cpu_routine_rrc_8(cpu_registers.h);
}

void cpu_cb_rrc_l() // 0x0D
{
	cpu_routine_rrc_8(cpu_registers.l);
}

void cpu_cb_rrc_hl() // 0x0E
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0)
	SET_FLAG_HALF_CARRY(0)
	SET_FLAG_CARRY((temp & 0x01) != 0);
	temp = (temp >> 1) | (GET_FLAG_CARRY << 7);
	SET_FLAG_ZERO(temp == 0);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_cb_rrc_a() // 0x0F
{
	cpu_routine_rrc_8(cpu_registers.a);
}

void cpu_cb_rl_b() // 0x10
{
	cpu_routine_rl_8(cpu_registers.b);
}

void cpu_cb_rl_c() // 0x11
{
	cpu_routine_rl_8(cpu_registers.c);
}

void cpu_cb_rl_d() // 0x12
{
	cpu_routine_rl_8(cpu_registers.d);
}

void cpu_cb_rl_e() // 0x13
{
	cpu_routine_rl_8(cpu_registers.e);
}

void cpu_cb_rl_h() // 0x14
{
	cpu_routine_rl_8(cpu_registers.h);
}

void cpu_cb_rl_l() // 0x15
{
	cpu_routine_rl_8(cpu_registers.l);
}

void cpu_cb_rl_hl() // 0x16
{
	core_advance_cpu_clocks(4);
	uint32_t temp2 = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	uint32_t temp = GET_FLAG_CARRY; // Old carry flag
	SET_FLAG_CARRY((temp2 & 0x80) != 0);
	temp2 = ((temp2 << 1) | temp) & 0xFF;
	SET_FLAG_ZERO(temp2 == 0);
	memory_bus_write(cpu_registers.hl, temp2);
	core_advance_cpu_clocks(4);
}

void cpu_cb_rl_a() // 0x17
{
	cpu_routine_rl_8(cpu_registers.a);
}

void cpu_cb_rr_b() // 0x18
{
	cpu_routine_rr_8(cpu_registers.b);
}

void cpu_cb_rr_c() // 0x19
{
	cpu_routine_rr_8(cpu_registers.c);
}

void cpu_cb_rr_d() // 0x1A
{
	cpu_routine_rr_8(cpu_registers.d);
}

void cpu_cb_rr_e() // 0x1B
{
	cpu_routine_rr_8(cpu_registers.e);
}

void cpu_cb_rr_h() // 0x1C
{
	cpu_routine_rr_8(cpu_registers.h);
}

void cpu_cb_rr_l() // 0x1D
{
	cpu_routine_rr_8(cpu_registers.l);
}

void cpu_cb_rr_hl() // 0x1E
{
	core_advance_cpu_clocks(4);
	uint32_t temp2 = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0)
	uint32_t temp = GET_FLAG_CARRY; // Old carry flag
	SET_FLAG_CARRY((temp2 & 0x01) != 0);
	temp2 = (temp2 >> 1) | (temp << 7);
	SET_FLAG_ZERO(temp2 == 0);
	memory_bus_write(cpu_registers.hl, temp2);
	core_advance_cpu_clocks(4);
}

void cpu_cb_rr_a() // 0x1F
{
	cpu_routine_rr_8(cpu_registers.a);
}

void cpu_cb_sla_b() // 0x20
{
	cpu_routine_sla_8(cpu_registers.b);
}

void cpu_cb_sla_c() // 0x21
{
	cpu_routine_sla_8(cpu_registers.c);
}

void cpu_cb_sla_d() // 0x22
{
	cpu_routine_sla_8(cpu_registers.d);
}

void cpu_cb_sla_e() // 0x23
{
	cpu_routine_sla_8(cpu_registers.e);
}

void cpu_cb_sla_h() // 0x24
{
	cpu_routine_sla_8(cpu_registers.h);
}

void cpu_cb_sla_l() // 0x25
{
	cpu_routine_sla_8(cpu_registers.l);
}

void cpu_cb_sla_hl() // 0x26
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY((temp & 0x80) != 0);
	temp = (temp << 1) & 0xFF;
	SET_FLAG_ZERO(temp == 0);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_cb_sla_a() // 0x27
{
	cpu_routine_sla_8(cpu_registers.a);
}

void cpu_cb_sra_b() // 0x28
{
	cpu_routine_sra_8(cpu_registers.b);
}

void cpu_cb_sra_c() // 0x29
{
	cpu_routine_sra_8(cpu_registers.c);
}

void cpu_cb_sra_d() // 0x2A
{
	cpu_routine_sra_8(cpu_registers.d);
}

void cpu_cb_sra_e() // 0x2B
{
	cpu_routine_sra_8(cpu_registers.e);
}

void cpu_cb_sra_h() // 0x2C
{
	cpu_routine_sra_8(cpu_registers.h);
}

void cpu_cb_sra_l() // 0x2D
{
	cpu_routine_sra_8(cpu_registers.l);
}

void cpu_cb_sra_hl() // 0x2E
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY((temp & 0x01) != 0);
	temp = (temp & 0x80) | (temp >> 1);
	SET_FLAG_ZERO(temp == 0);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_cb_sra_a() // 0x2F
{
	cpu_routine_sra_8(cpu_registers.a);
}

void cpu_cb_swap_b() // 0x30
{
	cpu_routine_swap_8(cpu_registers.b);
}

void cpu_cb_swap_c() // 0x31
{
	cpu_routine_swap_8(cpu_registers.c);
}

void cpu_cb_swap_d() // 0x32
{
	cpu_routine_swap_8(cpu_registers.d);
}

void cpu_cb_swap_e() // 0x33
{
	cpu_routine_swap_8(cpu_registers.e);
}

void cpu_cb_swap_h() // 0x34
{
	cpu_routine_swap_8(cpu_registers.h);
}

void cpu_cb_swap_l() // 0x35
{
	cpu_routine_swap_8(cpu_registers.l);
}

void cpu_cb_swap_hl() // 0x36
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY(0);
	temp = ((temp >> 4) | (temp << 4)) & 0xFF;
	memory_bus_write(cpu_registers.hl, temp);
	SET_FLAG_ZERO(temp == 0);
	core_advance_cpu_clocks(4);
}

void cpu_cp_swap_a() // 0x37
{
	cpu_routine_swap_8(cpu_registers.a);
}

void cpu_cb_srl_b() // 0x38
{
	cpu_routine_srl_8(cpu_registers.b);
}

void cpu_cb_srl_c() // 0x39
{
	cpu_routine_srl_8(cpu_registers.c);
}

void cpu_cb_srl_d() // 0x3A
{
	cpu_routine_srl_8(cpu_registers.d);
}

void cpu_cb_srl_e() // 0x3B
{
	cpu_routine_srl_8(cpu_registers.e);
}

void cpu_cb_srl_h() // 0x3C
{
	cpu_routine_srl_8(cpu_registers.h);
}

void cpu_cb_srl_l() // 0x3D
{
	cpu_routine_srl_8(cpu_registers.l);
}

void cpu_cb_srl_hl() // 0x3E
{
	core_advance_cpu_clocks(4);
	uint32_t temp = memory_bus_read(cpu_registers.hl);
	core_advance_cpu_clocks(4);
	SET_FLAG_SUBTRACT(0);
	SET_FLAG_HALF_CARRY(0);
	SET_FLAG_CARRY((temp & 0x01) != 0);
	temp = temp >> 1;
	SET_FLAG_ZERO(temp == 0);
	memory_bus_write(cpu_registers.hl, temp);
	core_advance_cpu_clocks(4);
}

void cpu_cb_srl_a() // 0x3F
{
	cpu_routine_srl_8(cpu_registers.a);
}

void cpu_cb_bit_0_b() // 0x40
{
	cpu_routine_bit_n_8(0, cpu_registers.b);
}

void cpu_cb_bit_0_c() // 0x41
{
	cpu_routine_bit_n_8(0, cpu_registers.c);
}

void cpu_cb_bit_0_d() // 0x42
{
	cpu_routine_bit_n_8(0, cpu_registers.d);
}

void cpu_cb_bit_0_e() // 0x43
{
	cpu_routine_bit_n_8(0, cpu_registers.e);
}

void cpu_cb_bit_0_h() // 0x44
{
	cpu_routine_bit_n_8(0, cpu_registers.h);
}

void cpu_cb_bit_0_l() // 0x45
{
	cpu_routine_bit_n_8(0, cpu_registers.l);
}

void cpu_cb_bit_0_hl() // 0x46
{
	cpu_routine_bit_n_ptr_hl(0);
}

void cpu_cb_bit_0_a() // 0x47
{
	cpu_routine_bit_n_8(0, cpu_registers.a);
}

void cpu_cb_bit_1_b() // 0x48
{
	cpu_routine_bit_n_8(1, cpu_registers.b);
}

void cpu_cb_bit_1_c() // 0x49
{
	cpu_routine_bit_n_8(1, cpu_registers.c);
}

void cpu_cb_bit_1_d() // 0x4A
{
	cpu_routine_bit_n_8(1, cpu_registers.d);
}

void cpu_cb_bit_1_e() // 0x4B
{
	cpu_routine_bit_n_8(1, cpu_registers.e);
}

void cpu_cb_bit_1_h() // 0x4C
{
	cpu_routine_bit_n_8(1, cpu_registers.h);
}

void cpu_cb_bit_1_l() // 0x4D
{
	cpu_routine_bit_n_8(1, cpu_registers.l);
}

void cpu_cb_bit_1_hl() // 0x4E
{
	cpu_routine_bit_n_ptr_hl(1);
}

void cpu_cb_bit_1_a() // 0x4F
{
	cpu_routine_bit_n_8(1, cpu_registers.a);
}

void cpu_cb_bit_2_b() // 0x50
{
	cpu_routine_bit_n_8(2, cpu_registers.b);
}

void cpu_cb_bit_2_c() // 0x51
{
	cpu_routine_bit_n_8(2, cpu_registers.c);
}

void cpu_cb_bit_2_d() // 0x52
{
	cpu_routine_bit_n_8(2, cpu_registers.d);
}

void cpu_cb_bit_2_e() // 0x53
{
	cpu_routine_bit_n_8(2, cpu_registers.e);
}

void cpu_cb_bit_2_h() // 0x54
{
	cpu_routine_bit_n_8(2, cpu_registers.h);
}

void cpu_cb_bit_2_l() // 0x55
{
	cpu_routine_bit_n_8(2, cpu_registers.l);
}

void cpu_cb_bit_2_hl() // 0x56
{
	cpu_routine_bit_n_ptr_hl(2);
}

void cpu_cb_bit_2_a() // 0x57
{
	cpu_routine_bit_n_8(2, cpu_registers.a);
}

void cpu_cb_bit_3_b() // 0x58
{
	cpu_routine_bit_n_8(3, cpu_registers.b);
}

void cpu_cb_bit_3_c() // 0x59
{
	cpu_routine_bit_n_8(3, cpu_registers.c);
}

void cpu_cb_bit_3_d() // 0x5A
{
	cpu_routine_bit_n_8(3, cpu_registers.d);
}

void cpu_cb_bit_3_e() // 0x5B
{
	cpu_routine_bit_n_8(3, cpu_registers.e);
}

void cpu_cb_bit_3_h() // 0x5C
{
	cpu_routine_bit_n_8(3, cpu_registers.h);
}

void cpu_cb_bit_3_l() // 0x5D
{
	cpu_routine_bit_n_8(3, cpu_registers.l);
}

void cpu_cb_bit_3_hl() // 0x5E
{
	cpu_routine_bit_n_ptr_hl(3);
}

void cpu_cb_bit_3_a() // 0x5F
{
	cpu_routine_bit_n_8(3, cpu_registers.a);
}

void cpu_cb_bit_4_b() // 0x60
{
	cpu_routine_bit_n_8(4, cpu_registers.b);
}

void cpu_cb_bit_4_c() // 0x61
{
	cpu_routine_bit_n_8(4, cpu_registers.c);
}

void cpu_cb_bit_4_d() // 0x62
{
	cpu_routine_bit_n_8(4, cpu_registers.d);
}

void cpu_cb_bit_4_e() // 0x63
{
	cpu_routine_bit_n_8(4, cpu_registers.e);
}

void cpu_cb_bit_4_h() // 0x64
{
	cpu_routine_bit_n_8(4, cpu_registers.h);
}

void cpu_cb_bit_4_l() // 0x65
{
	cpu_routine_bit_n_8(4, cpu_registers.l);
}

void cpu_cb_bit_4_hl() // 0x66
{
	cpu_routine_bit_n_ptr_hl(4);
}

void cpu_cb_bit_4_a() // 0x67
{
	cpu_routine_bit_n_8(4, cpu_registers.a);
}

void cpu_cb_bit_5_b() // 0x68
{
	cpu_routine_bit_n_8(5, cpu_registers.b);
}

void cpu_cb_bit_5_c() // 0x69
{
	cpu_routine_bit_n_8(5, cpu_registers.c);
}

void cpu_cb_bit_5_d() // 0x6A
{
	cpu_routine_bit_n_8(5, cpu_registers.d);
}

void cpu_cb_bit_5_e() // 0x6B
{
	cpu_routine_bit_n_8(5, cpu_registers.e);
}

void cpu_cb_bit_5_h() // 0x6C
{
	cpu_routine_bit_n_8(5, cpu_registers.h);
}

void cpu_cb_bit_5_l() // 0x6D
{
	cpu_routine_bit_n_8(5, cpu_registers.l);
}

void cpu_cb_bit_5_hl() // 0x6E
{
	cpu_routine_bit_n_ptr_hl(5);
}

void cpu_cb_bit_5_a() // 0x6F
{
	cpu_routine_bit_n_8(5, cpu_registers.a);
}

void cpu_cb_bit_6_b() // 0x70
{
	cpu_routine_bit_n_8(6, cpu_registers.b);
}

void cpu_cb_bit_6_c() // 0x71
{
	cpu_routine_bit_n_8(6, cpu_registers.c);
}

void cpu_cb_bit_6_d() // 0x72
{
	cpu_routine_bit_n_8(6, cpu_registers.d);
}

void cpu_cb_bit_6_e() // 0x73
{
	cpu_routine_bit_n_8(6, cpu_registers.e);
}

void cpu_cb_bit_6_h() // 0x74
{
	cpu_routine_bit_n_8(6, cpu_registers.h);
}

void cpu_cb_bit_6_l() // 0x75
{
	cpu_routine_bit_n_8(6, cpu_registers.l);
}

void cpu_cb_bit_6_hl() // 0x76
{
	cpu_routine_bit_n_ptr_hl(6);
}

void cpu_cb_bit_6_a() // 0x77
{
	cpu_routine_bit_n_8(6, cpu_registers.a);
}

void cpu_cb_bit_7_b() // 0x78
{
	cpu_routine_bit_n_8(7, cpu_registers.b);
}

void cpu_cb_bit_7_c() // 0x79
{
	cpu_routine_bit_n_8(7, cpu_registers.c);
}

void cpu_cb_bit_7_d() // 0x7A
{
	cpu_routine_bit_n_8(7, cpu_registers.d);
}

void cpu_cb_bit_7_e() // 0x7B
{
	cpu_routine_bit_n_8(7, cpu_registers.e);
}

void cpu_cb_bit_7_h() // 0x7C
{
	cpu_routine_bit_n_8(7, cpu_registers.h);
}

void cpu_cb_bit_7_l() // 0x7D
{
	cpu_routine_bit_n_8(7, cpu_registers.l);
}

void cpu_cb_bit_7_hl() // 0x7E
{
	cpu_routine_bit_n_ptr_hl(7);
}

void cpu_cb_bit_7_a() // 0x7F
{
	cpu_routine_bit_n_8(7, cpu_registers.a);
}

void cpu_cb_res_0_b() // 0x80
{
	cpu_routine_res_n_8(0, cpu_registers.b);
}

void cpu_cb_res_0_c() // 0x81
{
	cpu_routine_res_n_8(0, cpu_registers.c);
}

void cpu_cb_res_0_d() // 0x82
{
	cpu_routine_res_n_8(0, cpu_registers.d);
}

void cpu_cb_res_0_e() // 0x83
{
	cpu_routine_res_n_8(0, cpu_registers.e);
}

void cpu_cb_res_0_h() // 0x84
{
	cpu_routine_res_n_8(0, cpu_registers.h);
}

void cpu_cb_res_0_l() // 0x85
{
	cpu_routine_res_n_8(0, cpu_registers.l);
}

void cpu_cb_res_0_hl() // 0x86
{
	cpu_routine_res_n_ptr_hl(0);
}

void cpu_cb_res_0_a() // 0x87
{
	cpu_routine_res_n_8(0, cpu_registers.a);
}

void cpu_cb_res_1_b() // 0x88
{
	cpu_routine_res_n_8(1, cpu_registers.b);
}

void cpu_cb_res_1_c() // 0x89
{
	cpu_routine_res_n_8(1, cpu_registers.c);
}

void cpu_cb_res_1_d() // 0x8A
{
	cpu_routine_res_n_8(1, cpu_registers.d);
}

void cpu_cb_res_1_e() // 0x8B
{
	cpu_routine_res_n_8(1, cpu_registers.e);
}

void cpu_cb_res_1_h() // 0x8C
{
	cpu_routine_res_n_8(1, cpu_registers.h);
}

void cpu_cb_res_1_l() // 0x8D
{
	cpu_routine_res_n_8(1, cpu_registers.l);
}

void cpu_cb_res_1_hl() // 0x8E
{
	cpu_routine_res_n_ptr_hl(1);
}

void cpu_cb_res_1_a() // 0x8F
{
	cpu_routine_res_n_8(1, cpu_registers.a);
}

void cpu_cb_res_2_b() // 0x90
{
	cpu_routine_res_n_8(2, cpu_registers.b);
}

void cpu_cb_res_2_c() // 0x91
{
	cpu_routine_res_n_8(2, cpu_registers.c);
}

void cpu_cb_res_2_d() // 0x92
{
	cpu_routine_res_n_8(2, cpu_registers.d);
}

void cpu_cb_res_2_e() // 0x93
{
	cpu_routine_res_n_8(2, cpu_registers.e);
}

void cpu_cb_res_2_h() // 0x94
{
	cpu_routine_res_n_8(2, cpu_registers.h);
}

void cpu_cb_res_2_l() // 0x95
{
	cpu_routine_res_n_8(2, cpu_registers.l);
}

void cpu_cb_res_2_hl() // 0x96
{
	cpu_routine_res_n_ptr_hl(2);
}

void cpu_cb_res_2_a() // 0x97
{
	cpu_routine_res_n_8(2, cpu_registers.a);
}

void cpu_cb_res_3_b() // 0x98
{
	cpu_routine_res_n_8(3, cpu_registers.b);
}

void cpu_cb_res_3_c() // 0x99
{
	cpu_routine_res_n_8(3, cpu_registers.c);
}

void cpu_cb_res_3_d() // 0x9A
{
	cpu_routine_res_n_8(3, cpu_registers.d);
}

void cpu_cb_res_3_e() // 0x9B
{
	cpu_routine_res_n_8(3, cpu_registers.e);
}

void cpu_cb_res_3_h() // 0x9C
{
	cpu_routine_res_n_8(3, cpu_registers.h);
}

void cpu_cb_res_3_l() // 0x9D
{
	cpu_routine_res_n_8(3, cpu_registers.l);
}

void cpu_cb_res_3_hl() // 0x9E
{
	cpu_routine_res_n_ptr_hl(3);
}

void cpu_cb_res_3_a() // 0x9F
{
	cpu_routine_res_n_8(3, cpu_registers.a);
}

void cpu_cb_res_4_b() // 0xA0
{
	cpu_routine_res_n_8(4, cpu_registers.b);
}

void cpu_cb_res_4_c() // 0xA1
{
	cpu_routine_res_n_8(4, cpu_registers.c);
}

void cpu_cb_res_4_d() // 0xA2
{
	cpu_routine_res_n_8(4, cpu_registers.d);
}

void cpu_cb_res_4_e() // 0xA3
{
	cpu_routine_res_n_8(4, cpu_registers.e);
}

void cpu_cb_res_4_h() // 0xA4
{
	cpu_routine_res_n_8(4, cpu_registers.h);
}

void cpu_cb_res_4_l() // 0xA5
{
	cpu_routine_res_n_8(4, cpu_registers.l);
}

void cpu_cb_res_4_hl() // 0xA6
{
	cpu_routine_res_n_ptr_hl(4);
}

void cpu_cb_res_4_a() // 0xA7
{
	cpu_routine_res_n_8(4, cpu_registers.a);
}

void cpu_cb_res_5_b() // 0xA8
{
	cpu_routine_res_n_8(5, cpu_registers.b);
}

void cpu_cb_res_5_c() // 0xA9
{
	cpu_routine_res_n_8(5, cpu_registers.c);
}

void cpu_cb_res_5_d() // 0xAA
{
	cpu_routine_res_n_8(5, cpu_registers.d);
}

void cpu_cb_res_5_e() // 0xAB
{
	cpu_routine_res_n_8(5, cpu_registers.e);
}

void cpu_cb_res_5_h() // 0xAC
{
	cpu_routine_res_n_8(5, cpu_registers.h);
}

void cpu_cb_res_5_l() // 0xAD
{
	cpu_routine_res_n_8(5, cpu_registers.l);
}

void cpu_cb_res_5_hl() // 0xAE
{
	cpu_routine_res_n_ptr_hl(5);
}

void cpu_cb_res_5_a() // 0xAF
{
	cpu_routine_res_n_8(5, cpu_registers.a);
}

void cpu_cb_res_6_b() // 0xB0
{
	cpu_routine_res_n_8(6, cpu_registers.b);
}

void cpu_cb_res_6_c() // 0xB1
{
	cpu_routine_res_n_8(6, cpu_registers.c);
}

void cpu_cb_res_6_d() // 0xB2
{
	cpu_routine_res_n_8(6, cpu_registers.d);
}

void cpu_cb_res_6_e() // 0xB3
{
	cpu_routine_res_n_8(6, cpu_registers.e);
}

void cpu_cb_res_6_h() // 0xB4
{
	cpu_routine_res_n_8(6, cpu_registers.h);
}

void cpu_cb_res_6_l() // 0xB5
{
	cpu_routine_res_n_8(6, cpu_registers.l);
}

void cpu_cb_res_6_hl() // 0xB6
{
	cpu_routine_res_n_ptr_hl(6);
}

void cpu_cb_res_6_a() // 0xB7
{
	cpu_routine_res_n_8(6, cpu_registers.a);
}

void cpu_cb_res_7_b() // 0xB8
{
	cpu_routine_res_n_8(7, cpu_registers.b);
}

void cpu_cb_res_7_c() // 0xB9
{
	cpu_routine_res_n_8(7, cpu_registers.c);
}

void cpu_cb_res_7_d() // 0xBA
{
	cpu_routine_res_n_8(7, cpu_registers.d);
}

void cpu_cb_res_7_e() // 0xBB
{
	cpu_routine_res_n_8(7, cpu_registers.e);
}

void cpu_cb_res_7_h() // 0xBC
{
	cpu_routine_res_n_8(7, cpu_registers.h);
}

void cpu_cb_res_7_l() // 0xBD
{
	cpu_routine_res_n_8(7, cpu_registers.l);
}

void cpu_cb_res_7_hl() // 0xBE
{
	cpu_routine_res_n_ptr_hl(7);
}

void cpu_cb_res_7_a() // 0xBF
{
	cpu_routine_res_n_8(7, cpu_registers.a);
}

void cpu_cb_set_0_b() // 0xC0
{
	cpu_routine_set_n_8(0, cpu_registers.b);
}

void cpu_cb_set_0_c() // 0xC1
{
	cpu_routine_set_n_8(0, cpu_registers.c);
}

void cpu_cb_set_0_d() // 0xC2
{
	cpu_routine_set_n_8(0, cpu_registers.d);
}

void cpu_cb_set_0_e() // 0xC3
{
	cpu_routine_set_n_8(0, cpu_registers.e);
}

void cpu_cb_set_0_h() // 0xC4
{
	cpu_routine_set_n_8(0, cpu_registers.h);
}

void cpu_cb_set_0_l() // 0xC5
{
	cpu_routine_set_n_8(0, cpu_registers.l);
}

void cpu_cb_set_0_hl() // 0xC6
{
	cpu_routine_set_n_ptr_hl(0);
}

void cpu_cb_set_0_a() // 0xC7
{
	cpu_routine_set_n_8(0, cpu_registers.a);
}

void cpu_cb_set_1_b() // 0xC8
{
	cpu_routine_set_n_8(1, cpu_registers.b);
}

void cpu_cb_set_1_c() // 0xC9
{
	cpu_routine_set_n_8(1, cpu_registers.c);
}

void cpu_cb_set_1_d() // 0xCA
{
	cpu_routine_set_n_8(1, cpu_registers.d);
}

void cpu_cb_set_1_e() // 0xCB
{
	cpu_routine_set_n_8(1, cpu_registers.e);
}

void cpu_cb_set_1_h() // 0xCC
{
	cpu_routine_set_n_8(1, cpu_registers.h);
}

void cpu_cb_set_1_l() // 0xCD
{
	cpu_routine_set_n_8(1, cpu_registers.l);
}

void cpu_cb_set_1_hl() // 0xCE
{
	cpu_routine_set_n_ptr_hl(1);
}

void cpu_cb_set_1_a() // 0xCF
{
	cpu_routine_set_n_8(1, cpu_registers.a);
}

void cpu_cb_set_2_b() // 0xD0
{
	cpu_routine_set_n_8(2, cpu_registers.b);
}

void cpu_cb_set_2_c() // 0xD1
{
	cpu_routine_set_n_8(2, cpu_registers.c);
}

void cpu_cb_set_2_d() // 0xD2
{
	cpu_routine_set_n_8(2, cpu_registers.d);
}

void cpu_cb_set_2_e() // 0xD3
{
	cpu_routine_set_n_8(2, cpu_registers.e);
}

void cpu_cb_set_2_h() // 0xD4
{
	cpu_routine_set_n_8(2, cpu_registers.h);
}

void cpu_cb_set_2_l() // 0xD5
{
	cpu_routine_set_n_8(2, cpu_registers.l);
}

void cpu_cb_set_2_hl() // 0xD6
{
	cpu_routine_set_n_ptr_hl(2);
}

void cpu_cb_set_2_a() // 0xD7
{
	cpu_routine_set_n_8(2, cpu_registers.a);
}

void cpu_cb_set_3_b() // 0xD8
{
	cpu_routine_set_n_8(3, cpu_registers.b);
}

void cpu_cb_set_3_c() // 0xD9
{
	cpu_routine_set_n_8(3, cpu_registers.c);
}

void cpu_cb_set_3_d() // 0xDA
{
	cpu_routine_set_n_8(3, cpu_registers.d);
}

void cpu_cb_set_3_e() // 0xDB
{
	cpu_routine_set_n_8(3, cpu_registers.e);
}

void cpu_cb_set_3_h() // 0xDC
{
	cpu_routine_set_n_8(3, cpu_registers.h);
}

void cpu_cb_set_3_l() // 0xDD
{
	cpu_routine_set_n_8(3, cpu_registers.l);
}

void cpu_cb_set_3_hl() // 0xDE
{
	cpu_routine_set_n_ptr_hl(3);
}

void cpu_cb_set_3_a() // 0xDF
{
	cpu_routine_set_n_8(3, cpu_registers.a);
}

void cpu_cb_set_4_b() // 0xE0
{
	cpu_routine_set_n_8(4, cpu_registers.b);
}

void cpu_cb_set_4_c() // 0xE1
{
	cpu_routine_set_n_8(4, cpu_registers.c);
}

void cpu_cb_set_4_d() // 0xE2
{
	cpu_routine_set_n_8(4, cpu_registers.d);
}

void cpu_cb_set_4_e() // 0xE3
{
	cpu_routine_set_n_8(4, cpu_registers.e);
}

void cpu_cb_set_4_h() // 0xE4
{
	cpu_routine_set_n_8(4, cpu_registers.h);
}

void cpu_cb_set_4_l() // 0xE5
{
	cpu_routine_set_n_8(4, cpu_registers.l);
}

void cpu_cb_set_4_hl() // 0xE6
{
	cpu_routine_set_n_ptr_hl(4);
}

void cpu_cb_set_4_a() // 0xE7
{
	cpu_routine_set_n_8(4, cpu_registers.a);
}

void cpu_cb_set_5_b() // 0xE8
{
	cpu_routine_set_n_8(5, cpu_registers.b);
}

void cpu_cb_set_5_c() // 0xE9
{
	cpu_routine_set_n_8(5, cpu_registers.c);
}

void cpu_cb_set_5_d() // 0xEA
{
	cpu_routine_set_n_8(5, cpu_registers.d);
}

void cpu_cb_set_5_e() // 0xEB
{
	cpu_routine_set_n_8(5, cpu_registers.e);
}

void cpu_cb_set_5_h() // 0xEC
{
	cpu_routine_set_n_8(5, cpu_registers.h);
}

void cpu_cb_set_5_l() // 0xED
{
	cpu_routine_set_n_8(5, cpu_registers.l);
}

void cpu_cb_set_5_hl() // 0xEE
{
	cpu_routine_set_n_ptr_hl(5);
}

void cpu_cb_set_5_a() // 0xEF
{
	cpu_routine_set_n_8(5, cpu_registers.a);
}

void cpu_cb_set_6_b() // 0xF0
{
	cpu_routine_set_n_8(6, cpu_registers.b);
}

void cpu_cb_set_6_c() // 0xF1
{
	cpu_routine_set_n_8(6, cpu_registers.c);
}

void cpu_cb_set_6_d() // 0xF2
{
	cpu_routine_set_n_8(6, cpu_registers.d);
}

void cpu_cb_set_6_e() // 0xF3
{
	cpu_routine_set_n_8(6, cpu_registers.e);
}

void cpu_cb_set_6_h() // 0xF4
{
	cpu_routine_set_n_8(6, cpu_registers.h);
}

void cpu_cb_set_6_l() // 0xF5
{
	cpu_routine_set_n_8(6, cpu_registers.l);
}

void cpu_cb_set_6_hl() // 0xF6
{
	cpu_routine_set_n_ptr_hl(6);
}

void cpu_cb_set_6_a() // 0xF7
{
	cpu_routine_set_n_8(6, cpu_registers.a);
}

void cpu_cb_set_7_b() // 0xF8
{
	cpu_routine_set_n_8(7, cpu_registers.b);
}

void cpu_cb_set_7_c() // 0xF9
{
	cpu_routine_set_n_8(7, cpu_registers.c);
}

void cpu_cb_set_7_d() // 0xFA
{
	cpu_routine_set_n_8(7, cpu_registers.d);
}

void cpu_cb_set_7_e() // 0xFB
{
	cpu_routine_set_n_8(7, cpu_registers.e);
}

void cpu_cb_set_7_h() // 0xFC
{
	cpu_routine_set_n_8(7, cpu_registers.h);
}

void cpu_cb_set_7_l() // 0xFD
{
	cpu_routine_set_n_8(7, cpu_registers.l);
}

void cpu_cb_set_7_hl() // 0xFE
{
	cpu_routine_set_n_ptr_hl(7);
}

void cpu_cb_set_7_a() // 0xFF
{
	cpu_routine_set_n_8(7, cpu_registers.a);
}
