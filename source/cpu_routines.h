#pragma once

#define cpu_routine_ld_8(reg8)                                             \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    reg8 = memory_bus_read(cpu_registers.pc++);                            \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_ld_16(reg_hi, reg_low)                                 \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    reg_low = memory_bus_read(cpu_registers.pc++);                         \
    core_advance_cpu_clocks(4);                                            \
    reg_hi = memory_bus_read(cpu_registers.pc++);                          \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_ld_ptr_8(reg16, r8)                                    \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    memory_bus_write(reg16, r8);                                           \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_ld_ptr_16(r8, reg16)                                   \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    r8 = memory_bus_read(reg16);                                           \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_inc_16(reg16)                                          \
{                                                                          \
    reg16 = (reg16 + 1);                                                   \
    core_advance_cpu_clocks(8);                                            \
}

#define cpu_routine_dec_16(reg16)                                          \
{                                                                          \
    reg16 = (reg16 - 1);                                                   \
    core_advance_cpu_clocks(8);                                            \
}

#define cpu_routine_inc_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY((reg8 & 0xF) == 0xF);                              \
    reg8++;                                                                \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_dec_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(1);                                                  \
    SET_FLAG_HALF_CARRY((reg8 & 0xF) == 0x0);                              \
    reg8--;                                                                \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_add_hl_16(reg16)                                       \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    uint32_t temp = cpu_registers.hl + reg16;                              \
    SET_FLAG_CARRY(temp > 0xFFFF);                                         \
    bool hc = ((cpu_registers.hl & 0x0FFF) + (reg16 & 0x0FFF)) > 0x0FFF;   \
    SET_FLAG_HALF_CARRY(hc);                                               \
    cpu_registers.hl = temp & 0xFFFF;                                      \
    core_advance_cpu_clocks(8);                                            \
}

#define cpu_routine_add_a_8(reg8)                                          \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    uint32_t temp = cpu_registers.a;                                       \
    SET_FLAG_HALF_CARRY(((temp & 0xF) + ((uint32_t)reg8 & 0xF)) > 0xF);    \
    cpu_registers.a += reg8;                                               \
    SET_FLAG_ZERO(cpu_registers.a == 0);                                   \
    SET_FLAG_CARRY(temp > cpu_registers.a);                                \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_adc_a_8(reg8)                                          \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    uint8_t carry = GET_FLAG_CARRY;                                        \
    uint32_t temp = cpu_registers.a + reg8 + carry;                        \
    bool hc = (((cpu_registers.a & 0xF) + (reg8 & 0xF)) + carry) > 0xF;    \
    SET_FLAG_HALF_CARRY(hc);                                               \
    SET_FLAG_CARRY(temp > 0xFF);                                           \
    temp &= 0xFF;                                                          \
    cpu_registers.a = temp;                                                \
    SET_FLAG_ZERO(temp == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_sub_a_8(reg8)                                          \
{                                                                          \
    SET_FLAG_SUBTRACT(1);                                                  \
    SET_FLAG_HALF_CARRY((cpu_registers.a & 0xF) < (reg8 & 0xF));           \
    SET_FLAG_CARRY((uint32_t)cpu_registers.a < (uint32_t)reg8);            \
    cpu_registers.a -= reg8;                                               \
    SET_FLAG_ZERO(cpu_registers.a == 0);                                   \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_sbc_a_8(reg8)                                          \
{                                                                          \
    uint16_t temp = cpu_registers.a - (reg8 + GET_FLAG_CARRY);             \
    cpu_registers.f = ((temp & ~0xFF) ? (1UL << 4) : 0)                    \
                    | ((temp & 0xFF) ? 0 : (1UL << 7)) | (1UL << 6);       \
    SET_FLAG_HALF_CARRY(((cpu_registers.a ^ reg8 ^ temp) & 0x10) != 0);    \
    cpu_registers.a = temp;                                                \
    core_advance_cpu_clocks(4);                                            \
}
//    SET_FLAG_SUBTRACT(1);                                                  \
//    SET_FLAG_CARRY(temp & ~0xFF);                                          \
//    SET_FLAG_ZERO(temp & 0xFF);                                            \

#define cpu_routine_and_a_8(reg8)                                          \
{                                                                          \
    SET_FLAG_HALF_CARRY(1);                                                \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_CARRY(0);                                                     \
    cpu_registers.a &= reg8;                                               \
    SET_FLAG_ZERO(cpu_registers.a == 0);                                   \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_xor_a_8(reg8)                                          \
{                                                                          \
	SET_FLAG_SUBTRACT(0);                                                  \
	SET_FLAG_CARRY(0);                                                     \
	SET_FLAG_HALF_CARRY(0);                                                \
	cpu_registers.a ^= reg8;                                               \
    SET_FLAG_ZERO(cpu_registers.a == 0);                                   \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_or_a_8(reg8)                                           \
{                                                                          \
	SET_FLAG_SUBTRACT(0);                                                  \
	SET_FLAG_CARRY(0);                                                     \
	SET_FLAG_HALF_CARRY(0);                                                \
	cpu_registers.a |= reg8;                                               \
    SET_FLAG_ZERO(cpu_registers.a == 0);                                   \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_cp_a_8(reg8)                                           \
{                                                                          \
	SET_FLAG_SUBTRACT(1);                                                  \
    SET_FLAG_HALF_CARRY((cpu_registers.a & 0xF) < (reg8 & 0xF));           \
    SET_FLAG_CARRY((uint32_t)cpu_registers.a < (uint32_t)reg8);            \
    SET_FLAG_ZERO(cpu_registers.a == reg8);                                \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rlca()                                                 \
{                                                                          \
	SET_FLAG_ZERO(0);                                                      \
	SET_FLAG_SUBTRACT(0);                                                  \
	SET_FLAG_HALF_CARRY(0);                                                \
	SET_FLAG_CARRY((cpu_registers.a & 0x80) != 0);                         \
	cpu_registers.a = (cpu_registers.a << 1) | GET_FLAG_CARRY;             \
	core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rrca()                                                 \
{                                                                          \
	SET_FLAG_ZERO(0);                                                      \
	SET_FLAG_SUBTRACT(0);                                                  \
	SET_FLAG_HALF_CARRY(0);                                                \
	SET_FLAG_CARRY((cpu_registers.a & 0x01) != 0);                         \
	cpu_registers.a = (cpu_registers.a >> 1) | (GET_FLAG_CARRY << 7);      \
	core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_ld_16_sp()                                             \
{                                                                          \
	core_advance_cpu_clocks(4);                                            \
	uint16_t temp = memory_bus_read(cpu_registers.pc++);                   \
	core_advance_cpu_clocks(4);                                            \
	temp |= ((uint16_t)memory_bus_read(cpu_registers.pc++)) << 8;          \
	core_advance_cpu_clocks(4);                                            \
	memory_bus_write(temp++, (cpu_registers.sp & 0xFF));                   \
	core_advance_cpu_clocks(4);                                            \
	memory_bus_write(temp, ((cpu_registers.sp & 0xff00) >> 8));            \
	core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rla()                                                  \
{                                                                          \
	SET_FLAG_ZERO(0);                                                      \
	SET_FLAG_SUBTRACT(0);                                                  \
	SET_FLAG_HALF_CARRY(0);                                                \
	uint8_t temp = GET_FLAG_CARRY;                                         \
	SET_FLAG_CARRY((cpu_registers.a & 0x80) != 0);                         \
	cpu_registers.a = (cpu_registers.a << 1) | temp;                       \
	core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rra()                                                  \
{                                                                          \
	SET_FLAG_ZERO(0);                                                      \
	SET_FLAG_SUBTRACT(0);                                                  \
	SET_FLAG_HALF_CARRY(0);                                                \
	uint8_t temp = GET_FLAG_CARRY;                                         \
	SET_FLAG_CARRY((cpu_registers.a & 0x01));                              \
	cpu_registers.a = (cpu_registers.a >> 1) | (temp << 7);                \
	core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rst_nnnn(addr)                                         \
{                                                                          \
    core_advance_cpu_clocks(8);                                            \
    cpu_registers.sp--;                                                    \
    cpu_registers.sp &= 0xFFFF;                                            \
	const uint8_t pchi = ((cpu_registers.pc) & 0xff00) >> 8;               \
    memory_bus_write(cpu_registers.sp, pchi);                              \
    core_advance_cpu_clocks(4);                                            \
    cpu_registers.sp--;                                                    \
    cpu_registers.sp &= 0xFFFF;                                            \
    const uint8_t pclo = (cpu_registers.pc & 0xff);                        \
    memory_bus_write(cpu_registers.sp, pclo);                              \
    cpu_registers.pc = addr;                                               \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_push_16(reg_hi, reg_low)                               \
{                                                                          \
    core_advance_cpu_clocks(8);                                            \
    cpu_registers.sp--;                                                    \
    cpu_registers.sp &= 0xFFFF;                                            \
    memory_bus_write(cpu_registers.sp, reg_hi);                            \
    core_advance_cpu_clocks(4);                                            \
    cpu_registers.sp--;                                                    \
    cpu_registers.sp &= 0xFFFF;                                            \
    memory_bus_write(cpu_registers.sp, reg_low);                           \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_pop_16(reg_hi, reg_low)                                \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    reg_low = memory_bus_read(cpu_registers.sp++);                         \
    cpu_registers.sp &= 0xFFFF;                                            \
    core_advance_cpu_clocks(4);                                            \
    reg_hi = memory_bus_read(cpu_registers.sp++);                          \
    cpu_registers.sp &= 0xFFFF;                                            \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_call_conditional_nnnn(cond)                            \
{                                                                          \
    if (cond)                                                              \
    {                                                                      \
        core_advance_cpu_clocks(4);                                        \
        uint32_t temp = memory_bus_read(cpu_registers.pc++);               \
        core_advance_cpu_clocks(4);                                        \
        temp |= ((uint32_t)memory_bus_read(cpu_registers.pc++)) << 8;      \
        core_advance_cpu_clocks(8);                                        \
        cpu_registers.sp--;                                                \
        cpu_registers.sp &= 0xFFFF;                                        \
		const uint8_t pchi = ((cpu_registers.pc) & 0xff00) >> 8;           \
        memory_bus_write(cpu_registers.sp, pchi);                          \
        core_advance_cpu_clocks(4);                                        \
        cpu_registers.sp--;                                                \
        cpu_registers.sp &= 0xFFFF;                                        \
        const uint8_t pclo = (cpu_registers.pc & 0xff);                    \
        memory_bus_write(cpu_registers.sp, pclo);                          \
        cpu_registers.pc = temp;                                           \
        core_advance_cpu_clocks(4);                                        \
    }                                                                      \
    else                                                                   \
    {                                                                      \
        cpu_registers.pc += 2;                                             \
        cpu_registers.pc &= 0xFFFF;                                        \
        core_advance_cpu_clocks(12);                                       \
    }                                                                      \
}

#define cpu_routine_ret_conditional(cond)                                  \
{                                                                          \
    if (cond)                                                              \
    {                                                                      \
        core_advance_cpu_clocks(4);                                        \
        uint32_t temp = memory_bus_read(cpu_registers.sp++);               \
        cpu_registers.sp &= 0xFFFF;                                        \
        core_advance_cpu_clocks(4);                                        \
        temp |= ((uint32_t)memory_bus_read(cpu_registers.sp++)) << 8;      \
        cpu_registers.sp &= 0xFFFF;                                        \
        core_advance_cpu_clocks(4);                                        \
        cpu_registers.pc = temp;                                           \
        core_advance_cpu_clocks(8);                                        \
    }                                                                      \
    else                                                                   \
    {                                                                      \
        core_advance_cpu_clocks(8);                                        \
    }                                                                      \
}

#define cpu_routine_jp_conditional_nnnn(cond)                              \
{                                                                          \
    if (cond)                                                              \
    {                                                                      \
        core_advance_cpu_clocks(4);                                        \
        uint32_t temp = memory_bus_read(cpu_registers.pc++);               \
        core_advance_cpu_clocks(4);                                        \
        temp |= ((uint32_t)memory_bus_read(cpu_registers.pc++)) << 8;      \
        core_advance_cpu_clocks(4);                                        \
        cpu_registers.pc = temp;                                           \
        core_advance_cpu_clocks(4);                                        \
    }                                                                      \
    else                                                                   \
    {                                                                      \
        cpu_registers.pc += 2;                                             \
        cpu_registers.pc &= 0xFFFF;                                        \
        core_advance_cpu_clocks(12);                                       \
    }                                                                      \
}

#define cpu_routine_jr_conditional_nn(cond)                                \
{                                                                          \
    if (cond)                                                              \
    {                                                                      \
        core_advance_cpu_clocks(4);                                        \
        uint8_t temp = memory_bus_read(cpu_registers.pc++);                \
        cpu_registers.pc = (cpu_registers.pc + (int8_t)temp) & 0xFFFF;     \
        core_advance_cpu_clocks(8);                                        \
    }                                                                      \
    else                                                                   \
    {                                                                      \
        cpu_registers.pc++;                                                \
        core_advance_cpu_clocks(8);                                        \
    }                                                                      \
}

#define cpu_routine_rlc_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    SET_FLAG_CARRY(((reg8 & 0x80) != 0));                                  \
    reg8 = (reg8 << 1) | GET_FLAG_CARRY;                                   \
    SET_FLAG_ZERO((reg8 == 0));                                            \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rrc_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    SET_FLAG_CARRY((reg8 & 0x01) != 0);                                    \
    reg8 = (reg8 >> 1) | (GET_FLAG_CARRY << 7);                            \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rl_8(reg8)                                             \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    uint32_t temp = GET_FLAG_CARRY;                                        \
    SET_FLAG_CARRY(((reg8 & 0x80) != 0));                                    \
    reg8 = (reg8 << 1) | temp;                                             \
    SET_FLAG_ZERO((reg8 == 0));                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_rr_8(reg8)                                             \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    uint32_t temp = GET_FLAG_CARRY;                                        \
    SET_FLAG_CARRY((reg8 & 0x01) != 0);                                    \
    reg8 = (reg8 >> 1) | (temp << 7);                                      \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_sla_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    SET_FLAG_CARRY((reg8 & 0x80) != 0);                                    \
    reg8 = reg8 << 1;                                                      \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_sra_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    SET_FLAG_CARRY((reg8 & 0x01) != 0);                                    \
    reg8 = (reg8 & 0x80) | (reg8 >> 1);                                    \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_swap_8(reg8)                                           \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    SET_FLAG_CARRY(0)                                                      \
    reg8 = ((reg8 >> 4) | (reg8 << 4));                                    \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_srl_8(reg8)                                            \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(0);                                                \
    SET_FLAG_CARRY((reg8 & 0x01) != 0);                                    \
    reg8 = reg8 >> 1;                                                      \
    SET_FLAG_ZERO(reg8 == 0);                                              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_bit_n_8(bitn, reg8)                                    \
{                                                                          \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(1);                                                \
    SET_FLAG_ZERO(((reg8 & (1 << bitn)) == 0));                            \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_bit_n_ptr_hl(bitn)                                     \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    SET_FLAG_SUBTRACT(0);                                                  \
    SET_FLAG_HALF_CARRY(1);                                                \
    SET_FLAG_ZERO((memory_bus_read(cpu_registers.hl) & (1 << bitn)) == 0); \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_res_n_8(bitn, reg8)                                    \
{                                                                          \
    reg8 &= ~(1 << bitn);                                                  \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_res_n_ptr_hl(bitn)                                     \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    uint8_t temp = memory_bus_read(cpu_registers.hl);                     \
    core_advance_cpu_clocks(4);                                            \
    memory_bus_write(cpu_registers.hl, temp &(~(1 << bitn)));              \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_set_n_8(bitn, reg8)                                    \
{                                                                          \
    reg8 |= (1 << bitn);                                                   \
    core_advance_cpu_clocks(4);                                            \
}

#define cpu_routine_set_n_ptr_hl(bitn)                                     \
{                                                                          \
    core_advance_cpu_clocks(4);                                            \
    uint32_t temp = memory_bus_read(cpu_registers.hl);                     \
    core_advance_cpu_clocks(4);                                            \
    memory_bus_write(cpu_registers.hl, temp | (1 << bitn));                \
    core_advance_cpu_clocks(4);                                            \
}

//
//void cpu_routine_adc_a(const uint8_t other_register)
//{
//	const uint8_t value = other_register + GET_FLAG_CARRY;
//	const uint16_t result = cpu_registers.a + value;
//	const uint8_t carry = (result & 0xFF00) != 0;
//	SET_FLAG_CARRY(carry);
//	SET_FLAG_ZERO((cpu_registers.a == value));
//
//	//SET_FLAG_HALF_CARRY((half_carry_on_add8(cpu_registers.a, other_register) + (GET_FLAG_CARRY)));
//
//	const uint8_t half_carry = ((value & 0x0f) + (cpu_registers.a & 0x0f)) > 0x0F;
//	SET_FLAG_HALF_CARRY(half_carry);
//	
//	SET_FLAG_SUBTRACT(1);
//	cpu_registers.a = result & 0x00FF;
//}
//
//void cpu_routine_sbc_a(const uint8_t other_register)
//{
//	const uint8_t old_a = cpu_registers.a; 
//	const uint8_t new_a = old_a - (other_register + GET_FLAG_CARRY);
//	SET_FLAG_SUBTRACT(1);
//	SET_FLAG_HALF_CARRY((half_carry_on_sub8(cpu_registers.a, other_register) - (GET_FLAG_CARRY))); 
//	cpu_registers.a = new_a & 0x00FF; 
//	SET_FLAG_ZERO((cpu_registers.a == 0));
//	SET_FLAG_CARRY((old_a < new_a));
//}
//
//void cpu_routine_add_16(uint16_t& to, const uint16_t from)
//{
//	const uint32_t tmp = to + from;
//	SET_FLAG_HALF_CARRY(half_carry_on_add16(to, from));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_CARRY((tmp > 0xFFFF));
//	to = tmp;
//}
//
//void cpu_routine_add8(uint8_t& to, const uint8_t from)
//{
//	const uint16_t new_to = to + from;
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(half_carry_on_add8(to, from));
//	to = new_to & 0x00FF;
//	SET_FLAG_ZERO((to == 0));
//	SET_FLAG_CARRY((new_to >> 8));
//}
//
//void cpu_routine_sub8(uint8_t& to, const uint8_t from)
//{
//	const uint8_t old_to = to;
//	SET_FLAG_SUBTRACT(1);
//	SET_FLAG_HALF_CARRY(half_carry_on_sub8(to, from));
//	to = to - from;
//	SET_FLAG_ZERO((to == 0));
//	SET_FLAG_CARRY((old_to < to));
//}

//void cpu_routine_inc8(uint8_t& value)
//{
//	value = value + 1;
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_HALF_CARRY(((value & 0x0F) == 0));
//	SET_FLAG_SUBTRACT(0);
//}
//
//void cpu_routine_dec8(uint8_t& value)
//{
//	value--;
//	SET_FLAG_HALF_CARRY(((value & 0x0F) == 0x0F));
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(1);
//}

//void cpu_routine_rlca(uint8_t& value)
//{
//	const uint8_t carry = (value & 0x80) >> 7;
//	SET_FLAG_CARRY(carry);
//	value = (value << 1) + carry;
//	SET_FLAG_ZERO(0);
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}

//void cpu_routine_rrca(uint8_t& value)
//{
//	const uint8_t carry = (value & 0x01);
//	SET_FLAG_CARRY(carry);
//	value = (value >> 1);
//	if (carry)
//		value |= 0x80;
//	SET_FLAG_ZERO(0);
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}

//void cpu_routine_rla(uint8_t& value)
//{
//	const uint8_t carry = GET_FLAG_CARRY;
//	SET_FLAG_CARRY(((value & 0x80) != 0));
//	value = (value << 1) + carry;
//	SET_FLAG_ZERO(0);
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_rra(uint8_t& value)
//{
//	const uint8_t carry = GET_FLAG_CARRY;
//	SET_FLAG_CARRY(((value & 0x01) != 0));
//	value = (value >> 1) + carry;
//	SET_FLAG_ZERO(0);
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_rl(uint8_t& value)
//{
//	const uint8_t carry = GET_FLAG_CARRY;
//	SET_FLAG_CARRY(((value & 0x80) != 0));
//	value = (value << 1) + carry;
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_rr(uint8_t& value)
//{
//	value = (value >> 1);
//	if (GET_FLAG_CARRY)
//	{
//		value |= 0x80;
//	}
//	SET_FLAG_CARRY(((value & 0x01) != 0));
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_rlc(uint8_t& value)
//{
//	uint8_t carry = (value & 0x80) >> 7;
//	SET_FLAG_CARRY(((value & 0x80) != 0));
//	value = (value << 1) | (value >> 7);
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_rrc(uint8_t& value)
//{
//	SET_FLAG_CARRY(((value & 0x1) != 0));
//	value = ((value  & 1)<< 7) | (value >> 1);
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_jr(const uint8_t value)
//{
//	cpu_registers.pc += (int8_t)value;
//}
//
//void cpu_routine_call(const uint16_t addr)
//{
//	const uint8_t pc_hi = (cpu_registers.pc & 0xff00) >> 8;
//	const uint8_t pc_lo = (cpu_registers.pc & 0xff);
//	uint16_t new_sp = cpu_registers.sp - 1;
//	memory_bus_write(new_sp, pc_hi);
//	new_sp = new_sp - 1;
//	memory_bus_write(new_sp, pc_lo);
//	cpu_registers.sp = new_sp;
//	cpu_registers.pc = addr;
//}
//
//// Implemented as a fast CALL to addr
//void cpu_routine_rst(const uint16_t addr)
//{
//	const uint8_t pc_hi = (cpu_registers.pc & 0xff00) >> 8;
//	const uint8_t pc_lo = (cpu_registers.pc & 0xff);
//	uint16_t new_sp = cpu_registers.sp - 1;
//	memory_bus_write(new_sp, pc_hi);
//	new_sp = new_sp - 1;
//	memory_bus_write(new_sp, pc_lo);
//	cpu_registers.sp = new_sp;
//	cpu_registers.pc = addr;
//}
//
//void cpu_routine_xor_a(const uint8_t other_register)
//{
//	cpu_registers.a ^= other_register;
//	SET_FLAG_ZERO((cpu_registers.a == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//	SET_FLAG_CARRY(0);
//}
//
//void cpu_routine_or_a(const uint8_t other_register)
//{
//	cpu_registers.a |= other_register;
//	SET_FLAG_ZERO((cpu_registers.a == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//	SET_FLAG_CARRY(0);
//}
//
//void cpu_routine_cp_a(const uint8_t other_register)
//{
//	SET_FLAG_ZERO((cpu_registers.a == other_register));
//	SET_FLAG_SUBTRACT(1);
//	SET_FLAG_HALF_CARRY(half_carry_on_sub8(cpu_registers.a, other_register));
//	SET_FLAG_CARRY((cpu_registers.a < other_register));
//}
//
//void cpu_routine_bit(const uint8_t bit, const uint8_t value)
//{
//	const bool bit_value = CHECK_BIT(value, bit);
//	SET_FLAG_ZERO(!bit_value);
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(1);
//}
//
//void cpu_routine_sla(uint8_t& value)
//{
//	SET_FLAG_CARRY((value >> 7));
//	value = value << 0x1;
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_sra(uint8_t& value)
//{
//	SET_FLAG_CARRY((value & 0x1));
//	const bool msb = value & 0x1;
//	value = (value & (1 << 7)) | (value >> 1);
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_srl(uint8_t& value)
//{
//	SET_FLAG_CARRY((value & 0x1));
//	value = (value >> 1);
//	SET_FLAG_ZERO((value == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//}
//
//void cpu_routine_swap(uint8_t& value)
//{
//	value = ((value >> 4) & 0x0F) | ((value << 4) & 0xF0);
//	SET_FLAG_ZERO((value == 0) ? GET_FLAG_ZERO : 0);
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(0);
//	SET_FLAG_CARRY(0);
//}
//
//void cpu_routine_and(const uint8_t value)
//{
//	cpu_registers.a = cpu_registers.a & value;
//	SET_FLAG_ZERO((cpu_registers.a == 0));
//	SET_FLAG_SUBTRACT(0);
//	SET_FLAG_HALF_CARRY(1);
//	SET_FLAG_CARRY(0);
//}
//
//void cpu_routine_push(const uint16_t value)
//{
//	const uint8_t value_hi = (value & 0xff00) >> 8;
//	const uint8_t value_lo = (value & 0x00ff);
//	cpu_registers.sp--;
//	memory_bus_write(cpu_registers.sp, value_hi);
//	cpu_registers.sp--;
//	memory_bus_write(cpu_registers.sp, value_lo);
//}
//
//void cpu_routine_pop(uint16_t& value)
//{
//	const uint8_t value_lo = memory_bus_read(cpu_registers.sp);
//	cpu_registers.sp++;
//	const uint8_t value_hi = memory_bus_read(cpu_registers.sp);
//	cpu_registers.sp++;
//	value = (value_hi << 8) | value_lo;
//}