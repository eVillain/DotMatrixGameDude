#pragma once

#include <stdint.h>

#define DEBUG_INTERRUPTS 0

constexpr uint8_t INTERRUPT_FLAG_VBLANK = (1 << 0);
constexpr uint8_t INTERRUPT_FLAG_STAT   = (1 << 1);
constexpr uint8_t INTERRUPT_FLAG_TIMER  = (1 << 2);
constexpr uint8_t INTERRUPT_FLAG_SERIAL = (1 << 3);
constexpr uint8_t INTERRUPT_FLAG_JOYPAD = (1 << 4);

extern bool interrupt_master_enable;
extern bool interrupt_enable_ime_delay;
extern bool interrupt_stat_signal;

void interrupt_enable_write(uint8_t value);
void interrupt_flag_write(uint8_t value);

void interrupt_raise_flag(uint8_t flag);

//void interrupt_v_blank(bool flag);
//void interrupt_lcd_status(bool flag);
//void interrupt_timer(bool flag);
//void interrupt_serial(bool flag);
//void interrupt_joypad(bool flag);

// called by CPU
void interrupt_service_routine();