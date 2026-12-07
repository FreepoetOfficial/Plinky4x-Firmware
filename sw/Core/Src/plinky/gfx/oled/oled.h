#pragma once
#include "utils.h"

// plinky4x: number of screen brightness settings, sys_params.oled_dim runs from 0 (original brightness) to
// OLED_DIM_STEPS - 1 (darkest)
#define OLED_DIM_STEPS 10

u8* oled_buffer(void);
void oled_init(void);
void oled_clear(void);
void oled_flip(void);
void oled_flip_with_buffer(u8* buffer);

void oled_open_debug_buffer(u8 row);
void oled_close_debug_buffer();