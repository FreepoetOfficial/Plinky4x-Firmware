#include "oled.h"
#include "SSD130x.h"
#include "hardware/memory.h"

// plinky4x screen brightness: contrast alone only changes the brightness a little on the ssd130x, so the darker
// steps also lower the vcomh level and the pre-charge period. step 0 is the original init setting (0x8F / F1 / 40)
typedef struct OledLevel {
	u8 contrast;
	u8 precharge;
	u8 vcomh;
} OledLevel;
static const OledLevel oled_levels[OLED_DIM_STEPS] = {
    {0x8F, 0xF1, 0x40}, {0x70, 0xF1, 0x40}, {0x58, 0xF1, 0x40}, {0x44, 0xF1, 0x30}, {0x34, 0xF1, 0x30},
    {0x26, 0xF1, 0x20}, {0x1A, 0xC1, 0x20}, {0x10, 0x81, 0x10}, {0x08, 0x42, 0x00}, {0x02, 0x22, 0x00},
};
static u8 oled_applied_dim = 0; // ssd130x_init sets the level of step 0

// send the brightness setting to the display if it changed, called between frames
static void oled_apply_brightness(void) {
	u8 dim = mini(sys_params.oled_dim, OLED_DIM_STEPS - 1);
	if (dim == oled_applied_dim)
		return;
	const OledLevel* l = &oled_levels[dim];
	ssd130x_wait();
	ssd130x_command(SSD130X_SETCONTRAST);
	ssd130x_command(l->contrast);
	ssd130x_command(SSD130X_SETPRECHARGE);
	ssd130x_command(l->precharge);
	ssd130x_command(SSD130X_SETVCOMDETECT);
	ssd130x_command(l->vcomh);
	oled_applied_dim = dim;
}

// debug
#define DEBUG_DISPLAY_TIME 1500
static u32 debug_start_time = 0;
static bool debug_view_active = false;
static bool debug_buffer_active = false;

static u8 oled[OLED_BUFFER_SIZE];
static u8 oled_debug[OLED_BUFFER_SIZE];

u8* oled_buffer(void) {
	return (debug_buffer_active ? oled_debug : oled) + 1;
}

void oled_init(void) {
	// stablise power
	HAL_Delay(100);
	// ssd130x init settings
	ssd130x_init();
	// first element of the buffer is always 0x40
	oled[0] = 0x40;
	memset(&oled[1], 0, OLED_BUFFER_SIZE - 1);
	oled_debug[0] = 0x40;
	memset(&oled_debug[1], 0, OLED_BUFFER_SIZE - 1);
}

void oled_clear(void) {
	memset(&oled[1], 0, OLED_BUFFER_SIZE - 1);
}

void oled_flip() {
	// debug timeout
	if (debug_view_active && (millis() - debug_start_time >= DEBUG_DISPLAY_TIME))
		debug_view_active = false;
	oled_apply_brightness();
	ssd130x_flip(debug_view_active ? oled_debug : oled);
}

void oled_flip_with_buffer(u8* buffer) {
	ssd130x_flip(buffer);
}

// DEBUG

void oled_open_debug_buffer(u8 row) {
	static const u16 clear_size = (OLED_BUFFER_SIZE - 1) / 2;
	debug_view_active = true;
	debug_buffer_active = true;
	debug_start_time = millis();
	// clear row
	row %= 2;
	memset(oled_debug + 1 + row * clear_size, 0, clear_size);
}

void oled_close_debug_buffer() {
	debug_buffer_active = false;
}