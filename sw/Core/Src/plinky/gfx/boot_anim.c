// cold code that runs once, keep it small: flash is nearly full
#pragma GCC optimize("Os")

#include "boot_anim.h"
#include "gfx.h"
#include "hardware/leds.h"

// plinky4x boot animation: the oled and the 72 leds play one timeline together
//
// 1. strum:  nine strings get plucked left to right, each one wobbles on the oled while its led column flashes
// 2. reveal: a light beam sweeps across the oled and uncovers the plinky logo, the leds follow the beam
// 3. brand:  "FREEPOET" gets typed out next to the logo, every letter twinkles a pad
// 4. ripple: a ring of light expands from the centre of the pads and fades out, the logo stays
//
// everything is derived from the elapsed time, so a slow oled transfer only drops frames and never stretches the
// animation. this runs before the main loop while the audio interrupt is already live: keep the stack usage small.
// integer maths only (apart from one sqrtf), pulling sinf/expf from libm costs ~5k of flash we don't have

#define FRAME_MS 20
#define NUM_COLS NUM_TOUCHSTRIPS // the function pads count as the ninth column

#define STRUM_GAP 3 // frames between two plucks
#define REVEAL_START 30
#define REVEAL_LEN 28
#define TYPE_START (REVEAL_START + REVEAL_LEN)
#define TYPE_GAP 3 // frames per letter
#define BRAND_LEN 8
#define RIPPLE_START (TYPE_START + BRAND_LEN * TYPE_GAP)
#define RIPPLE_LEN 32
#define NUM_FRAMES (RIPPLE_START + RIPPLE_LEN)

// final layout: the plinky letters (columns 17-110 of the original logo) on the left, the brand stacked on the right
#define LOGO_SRC_X 17
#define LOGO_W 94
#define LOGO_X 4
#define BRAND_X (LOGO_X + LOGO_W + 5)
#define BRAND_Y1 15
#define BRAND_Y2 23
static const char brand[BRAND_LEN + 1] = "FREEPOET";

#define STRING_X(i) (8 + (i) * 14)

static u32 rng = 0x1234567;
static u32 rand_u32(void) {
	rng = rng * 1664525 + 1013904223;
	return rng >> 8;
}

// sine with a full turn = 256 steps, returns -256..256 (parabola approximation, good enough for pixels)
static int isin(int phase) {
	int t = phase & 127;
	int v = (t * (128 - t)) >> 4;
	return (phase & 128) ? -v : v;
}
static int icos(int phase) {
	return isin(phase + 64);
}

// 256 * (mul / 256) ^ age, an exponential decay
static int decay(int age, int mul) {
	int env = 256;
	while (age-- > 0)
		env = (env * mul) >> 8;
	return env;
}

static void draw_lockup(int max_x, int num_letters) {
	const u8* src = get_plinky_logo();
	u8* dst = oled_buffer();
	int x_end = mini(LOGO_W, max_x - LOGO_X);
	for (int x = 0; x < x_end; ++x)
		for (int page = 0; page < OLED_HEIGHT / 8; ++page)
			dst[LOGO_X + x + page * OLED_WIDTH] |= src[LOGO_SRC_X + x + page * OLED_WIDTH];
	if (num_letters <= 0)
		return;
	char line[5];
	int n = mini(num_letters, 4);
	memcpy(line, brand, n);
	line[n] = 0;
	draw_str(BRAND_X, BRAND_Y1, F_8, line);
	if (num_letters > 4) {
		n = mini(num_letters - 4, 4);
		memcpy(line, brand + 4, n);
		line[n] = 0;
		draw_str(BRAND_X, BRAND_Y2, F_8, line);
	}
}

// a plucked string: a standing wave whose amplitude dies out, only drawn right of min_x
static void draw_string(int i, int age, int min_x) {
	// 3.5 pixels, 10% decay per frame, 1.9 radians of vibration per frame
	int amp = (((896 * decay(age, 232)) >> 8) * icos(age * 77)) >> 8; // pixels * 256
	for (int y = 0; y < OLED_HEIGHT; ++y) {
		int x = STRING_X(i) + ((amp * isin(y * 128 / (OLED_HEIGHT - 1)) + (1 << 15)) >> 16);
		if (x > min_x)
			put_pixel(x, y, 1);
	}
}

static void leds_fade(int steps) {
	while (steps-- > 0)
		for (int x = 0; x < NUM_COLS; ++x)
			for (int y = 0; y < PADS_PER_STRIP; ++y)
				leds[x][y] = (leds[x][y] * 200) >> 8;
}

static void leds_max(int x, int y, int k) {
	u8 v = led_add_gamma(k);
	if (v > leds[x][y])
		leds[x][y] = v;
}

static void render_frame(int f) {
	oled_clear();
	gfx_text_color = 1;

	// oled: strings until the beam has passed them, logo behind the beam
	int beam = -1000;
	if (f >= REVEAL_START)
		beam = (f - REVEAL_START) * (OLED_WIDTH + 8) / REVEAL_LEN - 4;
	if (f < TYPE_START)
		for (int i = 0; i < NUM_COLS; ++i) {
			int age = f - i * STRUM_GAP;
			if (age >= 0)
				draw_string(i, age, beam + 2);
		}
	if (f >= REVEAL_START) {
		int letters = f >= TYPE_START ? (f - TYPE_START) / TYPE_GAP + 1 : 0;
		draw_lockup(beam, mini(letters, BRAND_LEN));
	}
	if (f >= REVEAL_START && f < TYPE_START) {
		vline(beam, 0, OLED_HEIGHT, 1);
		vline(beam + 1, 0, OLED_HEIGHT, 1);
		// sparks flying ahead of the beam
		for (int s = 0; s < 10; ++s)
			put_pixel(beam + 2 + rand_u32() % 6, rand_u32() % OLED_HEIGHT, 1);
	}
	// blinking cursor while typing
	if (f >= TYPE_START && f < RIPPLE_START + 12 && (f / 4) % 2 == 0) {
		int letters = mini((f - TYPE_START) / TYPE_GAP + 1, BRAND_LEN);
		int line = letters > 4 ? 1 : 0;
		char tmp[5];
		int n = letters - line * 4;
		memcpy(tmp, brand + line * 4, n);
		tmp[n] = 0;
		int x = BRAND_X + str_width(F_8, tmp) + 1;
		int y = line ? BRAND_Y2 : BRAND_Y1;
		if (x < OLED_WIDTH)
			vline(x, y, y + 6, 1);
	}

	// leds
	if (f < REVEAL_START) {
		// each plucked column flashes, a wave runs down its pads
		for (int i = 0; i < NUM_COLS; ++i) {
			int age = f - i * STRUM_GAP;
			if (age < 0)
				continue;
			int env = decay(age, 226);
			for (int y = 0; y < PADS_PER_STRIP; ++y)
				leds_max(i, y, (env * (154 + ((102 * icos(y * 37 - age * 33)) >> 8))) >> 8);
		}
	}
	else if (f < TYPE_START) {
		// the column under the beam is lit, the fade leaves a trail
		int c16 = (beam - STRING_X(0)) * 16 / 14; // beam position in 1/16 columns
		for (int i = 0; i < NUM_COLS; ++i) {
			int k = 255 - abs(i * 16 - c16) * 12;
			if (k > 0)
				for (int y = 0; y < PADS_PER_STRIP; ++y)
					leds_max(i, y, k);
		}
	}
	else if (f < RIPPLE_START) {
		// every new letter twinkles a few random pads
		if ((f - TYPE_START) % TYPE_GAP == 0)
			for (int s = 0; s < 3; ++s)
				leds_max(rand_u32() % NUM_COLS, rand_u32() % PADS_PER_STRIP, 255);
	}
	else {
		// expanding ring from the centre (same shape as the original boot swish)
		int t = f - RIPPLE_START;
		float fade = mini(256, (RIPPLE_LEN - t) * 256 / 12) * (255.f / 256.f);
		for (int x = 0; x < NUM_COLS; ++x)
			for (int y = 0; y < PADS_PER_STRIP; ++y) {
				float dx = x - (NUM_COLS - 1) * 0.5f, dy = y - (PADS_PER_STRIP - 1) * 0.5f;
				float d = sqrtf(dx * dx + dy * dy) - t * (6.5f / RIPPLE_LEN);
				float k = 1.f - fabsf(d) * (1.f / 1.5f);
				if (k > 0.f)
					leds_max(x, y, (int)(k * fade));
			}
	}
}

void boot_animation(void) {
	memset(leds, 0, sizeof(leds));
	u32 start = millis();
	int last = -1;
	while (1) {
		int f = (millis() - start) / FRAME_MS;
		if (f >= NUM_FRAMES)
			break;
		if (f == last) {
			HAL_Delay(1);
			continue;
		}
		leds_fade(last < 0 ? 0 : f - last);
		last = f;
		render_frame(f);
		oled_flip();
	}
	// hold the final picture with the leds dark
	render_frame(NUM_FRAMES - 1);
	oled_flip();
	memset(leds, 0, sizeof(leds));
}
