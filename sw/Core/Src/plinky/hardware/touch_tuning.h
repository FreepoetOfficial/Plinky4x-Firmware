#pragma once

// plinky4x touch tuning
//
// plinky4x has touchstrips that are much longer than the original plinky but just as wide. the larger electrodes have
// more parasitic capacitance, so a finger causes a smaller relative change and the readings are noisier. the settings
// below collect everything that was changed to deal with that, so it can be tuned on hardware in one place.
//
// all sensor values are in the units of sensor_val in touchstrips.c: (1 << 23) / tsc_count, range 0 - 65027
// all calibrated pressures are in Touch.pres units: TOUCH_MIN_PRES (-2048) .. TOUCH_FULL_PRES (2047), where 0 means
// "half of the pressure seen during calibration"

// == TSC HARDWARE == //

// charge transfer pulse lengths - larger electrodes need more time to (dis)charge, raise these if readings stay noisy
// with the leds off (costs scan speed)
#define TOUCH_TSC_CT_PULSE_HIGH TSC_CTPH_7CYCLES
#define TOUCH_TSC_CT_PULSE_LOW TSC_CTPL_7CYCLES
// spread spectrum makes the measurement much less sensitive to periodic noise (led pwm, cheap usb chargers)
#define TOUCH_TSC_SPREAD_SPECTRUM ENABLE
#define TOUCH_TSC_SPREAD_DEVIATION 32

// == RAW SENSOR FILTERING == //

// median of the last three readings per sensor, removes single-sample spikes
#define TOUCH_MEDIAN_FILTER 1
// adaptive low-pass per sensor: changes smaller than FAST_BAND are smoothed with 1 / (1 << SLOW_SHIFT), larger
// changes (a finger landing or lifting) with 1 / (1 << FAST_SHIFT) so attacks stay quick
#define TOUCH_SMOOTH_SLOW_SHIFT 2
#define TOUCH_SMOOTH_FAST_SHIFT 1
#define TOUCH_SMOOTH_FAST_BAND 600

// == BASELINE (NO-TOUCH LEVEL) == //

// the original firmware used the lowest value ever seen as baseline, one negative noise spike lowered it for good.
// now the baseline is learned during the first frames after boot and then slowly tracks drift while untouched
#define TOUCH_BASELINE_INIT_FRAMES 32
// averaging during the learning phase, 1 / (1 << INIT_SHIFT)
#define TOUCH_BASELINE_INIT_SHIFT 3
// baseline moves up by 1 / (1 << UP_SHIFT) of the difference per reading, only while the strip is untouched
#define TOUCH_BASELINE_UP_SHIFT 9
// baseline moves down by 1 / (1 << DOWN_SHIFT) of the difference per reading, always (faster than up, so a
// strip that was touched during boot recovers, slow enough that noise doesn't drag it down)
#define TOUCH_BASELINE_DOWN_SHIFT 6
// a sensor more than this above its baseline counts as "finger nearby", the baseline will not move up
#define TOUCH_BASELINE_FREEZE_BAND 300

// == TOUCH DETECTION == //

// raw threshold (sum of both sensor diffs) used to decide which strips get a second, more precise read
#define TOUCH_THRESHOLD 1000
// hysteresis on the calibrated pressure: a touch starts above PRES_ON and ends below PRES_OFF
#define TOUCH_PRES_ON 160
#define TOUCH_PRES_OFF -160
// number of consecutive readings above PRES_ON before a touch is accepted
#define TOUCH_ON_DEBOUNCE 2

// == POSITION == //

// compute position from the baseline-subtracted values instead of the raw values. with the large parasitic
// capacitance of the long strips the raw ratio is compressed into a small range, which amplifies noise.
// changing this invalidates stored touch calibration (see TOUCH_CALIB_MAGIC)
#define TOUCH_POS_FROM_DIFF 1
// adaptive position smoothing while touching: jumps larger than POS_JUMP are taken directly, moves larger than
// POS_FAST_BAND use 1 / (1 << POS_FAST_SHIFT), small jitter uses 1 / (1 << POS_SLOW_SHIFT). one pad is 256 wide
#define TOUCH_POS_JUMP 384
#define TOUCH_POS_FAST_BAND 64
#define TOUCH_POS_FAST_SHIFT 1
#define TOUCH_POS_SLOW_SHIFT 2
// pad hysteresis: a held finger only switches to the neighbouring pad (= note) after moving this far past the pad
// boundary. 256 is one pad, on plinky4x one pad is ~25.6 mm, so 64 is ~6 mm. 0 disables it
#define TOUCH_PAD_HYST 64

// == CALIBRATION == //

// thresholds (raw pressure, sum of both sensor diffs) used by the calibration routine. the original values
// (1200 / 1000 / 900) assume the signal of the small plinky, a weaker finger signal on a plinky4x (thicker panel,
// air gap) never got a pad accepted and calibration hung. a pad is accepted once a stable press reaches about
// TOUCH_CALIB_MIN_PRES + 0.63 * TOUCH_CALIB_WEIGHT_RANGE, the pressed value is shown on screen during calibration
#define TOUCH_CALIB_MIN_PRES 700    // readings below this are not used for calibration
#define TOUCH_CALIB_WEIGHT_RANGE 700.f
#define TOUCH_CALIB_RELEASE_PRES 500 // below this the finger counts as lifted and the pad is saved

// stored touch calibration is only used if it was made with this firmware's touch processing. calibration from the
// original firmware or with a different TOUCH_POS_FROM_DIFF setting is ignored and recalibration starts on boot
#define TOUCH_CALIB_MAGIC ((u64)0x34785443a1b20000 | TOUCH_POS_FROM_DIFF)
