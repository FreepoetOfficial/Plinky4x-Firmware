# Plinky4x Firmware

Firmware for **Plinky4x**, FREEPOET's large-format Plinky: the same 8 touch strips plus a function row (72 pads, 72 LEDs), with strips about 205 mm long instead of 91 mm. It is based on the [Plinky Lucky Phoenix Edition (Plinky_LPE)](https://github.com/ember-labs-io/Plinky_LPE) firmware **v0.4.0** (commit `9944fbe`), which is itself based on the [official Plinky firmware](https://github.com/plinkysynth/plinky_public).

Everything that is not listed below behaves exactly like Plinky_LPE v0.4.0. Its original README is kept in [README-LPE.md](README-LPE.md) and its release notes in [RELEASE_NOTES.md](RELEASE_NOTES.md).

> **Status:** beta. The firmware builds cleanly and the touch filtering was checked against simulated sensor data, but it is still being validated on Plinky4x hardware. Please report problems as a GitHub issue.

![boot animation preview](imgs/plinky4x-boot-animation.gif)

## Where to buy

Available from the FREEPOET store:

- [Plinky 4X](https://freepoet.co.uk/products/plinky-4x)

## Binary

- [builds/Plinky4x-LPE-0.4.0-touch8.uf2](builds/Plinky4x-LPE-0.4.0-touch8.uf2): drag-and-drop update
- [builds/Plinky4x-LPE-0.4.0-touch8.bin](builds/Plinky4x-LPE-0.4.0-touch8.bin): application only, load at `0x08010000` (e.g. with STM32CubeProgrammer)

### How to update

1. Enter bootloader mode, the same way as for an official firmware update. A drive named `PLINKY` appears on your computer.
2. Drag the `.uf2` file onto it and wait for the unit to restart.

### Touch calibration is required after updating

The new touch processing cannot use calibration data made by other firmware, so the firmware detects it and starts touch calibration on the first boot. CV calibration is kept.

1. When the screen shows `don't touch the pads...`, keep your hands off the pads for about one second.
2. Press each lit pad slowly and evenly, release it, and continue until all pads are done.
3. Progress (`x/72`) is shown in the top-right corner of the screen. The `p` value below it is the peak pressure of the last press.

If calibration gets stuck, note the progress count, which pad is stuck, and the `p` value while pressing it and while not touching anything, and include them in your issue.

## Changes from Plinky_LPE v0.4.0

### 1. Touch processing for long touch strips

Longer electrodes have more parasitic capacitance and pick up more noise, which on the original firmware showed up as notes jumping while a finger is held still, and false triggers when nothing is touched. Changes in `sw/Core/Src/plinky/hardware/touchstrips.c`:

- **Spike removal and adaptive smoothing:** every sensor reading goes through a 3-sample median filter (removes single spikes from LED dimming or noisy chargers), then a low-pass filter that is light during fast changes (finger down / up) and heavier while the signal is steady.
- **Tracked baseline:** the original used the minimum reading since power-on as the untouched baseline. It can only go down, so one negative noise spike lowered it permanently. The baseline is now averaged at startup and then slowly follows temperature and humidity drift while the strip is not touched.
- **Hysteresis and debounce:** a touch needs two consecutive readings above the on-threshold and is released below a separate off-threshold, so readings near the threshold no longer toggle the touch on and off.
- **Position from baseline-subtracted signals:** the finger position is computed only from the part of the signal the finger adds, instead of raw readings. With long electrodes the raw ratio compressed the position range and amplified noise.
- **Position smoothing:** small wobbles of a held finger are smoothed, large slides and jumps are followed immediately.
- **Pad hysteresis:** while a finger is held near the border between two pads, the note stays on the original pad until the finger moves about 6 mm past the border (`TOUCH_PAD_HYST`).
- **Spread spectrum** is enabled on the touch sensing controller (`sw/Core/Src/main.c`) to reduce sensitivity to periodic interference such as LED PWM.

All parameters are collected and documented in [`sw/Core/Src/plinky/hardware/touch_tuning.h`](sw/Core/Src/plinky/hardware/touch_tuning.h). Some useful starting points when tuning on hardware:

| Symptom | Try |
| --- | --- |
| Still jumpy, also when untouched | `TOUCH_SMOOTH_SLOW_SHIFT` 3, `TOUCH_PRES_ON` / `TOUCH_PRES_OFF` to ±250 |
| Feels slow to respond | `TOUCH_ON_DEBOUNCE` 1, `TOUCH_POS_SLOW_SHIFT` 1 |
| Noisy even with LEDs off | longer charge-transfer pulses, e.g. `TSC_CTPH_12CYCLES` |
| Note changes too late when sliding | lower `TOUCH_PAD_HYST` (0 disables it) |

### 2. Touch calibration

- Calibration data is tagged with a marker (`TOUCH_CALIB_MAGIC`), so calibration made by other firmware or with different position maths is detected and calibration starts automatically (`sw/Core/Src/plinky/hardware/memory.c`).
- At the start of calibration the untouched baseline is learned again, so a hand near the pads at power-on does not leave the baseline off.
- The acceptance threshold was lowered from about 1830 to about 1150 (`TOUCH_CALIB_*`), because a finger on a long strip under a thicker panel gives a weaker signal than on the original Plinky.
- The screen shows progress (`x/72`) and the peak pressure of the last press, to make problems diagnosable.

### 3. LED brightness setting

New item **LED bright** in the System section of the settings menu: 10% to 100% in steps of 10%, default 100%, saved with the system settings. It scales the PWM duty cycle of all 72 panel LEDs, including the boot animation (`sw/Core/Src/plinky/hardware/leds.c`, `sw/Core/Src/plinky/ui/settings_menu.c`). The value is stored in a previously unused byte of the system settings, so existing settings stay valid.

### 4. Displayed note and pitch CV fix

The screen showed the same note name whichever pad was pressed (the sound was correct). When finding the highest and lowest active string, Plinky_LPE did not check whether a string is actually touched, so it always used the last string. The check from the original Plinky firmware is restored (`sw/Core/Src/plinky/synth/synth.c`). As a result, the **pitch hi / pitch lo** CV outputs now follow the highest and lowest strings that are actually pressed, instead of always strings 8 and 1.

### 5. Boot animation

A new boot animation of about 2.3 seconds plays on the OLED and the 72 LEDs together (`sw/Core/Src/plinky/gfx/boot_anim.c`):

1. **Strum:** nine strings are plucked from left to right and wobble on the screen while the matching LED column flashes.
2. **Reveal:** a light beam sweeps across the screen and uncovers the Plinky logo, the LEDs follow the beam.
3. **Brand:** "FREE / POET" is typed out next to the logo, each letter twinkles a few pads.
4. **Ripple:** a ring of light expands from the centre of the panel and fades out.

The animation runs on elapsed time, so a slow display only drops frames and never makes booting longer. It uses integer maths only and adds about 0.5 KB of flash.

### 6. Stack overflow fix

The STM32L476 build links only 32 KB of RAM for variables and the stack, and the audio interrupt shares that stack. Loading presets at startup put a 1.5 KB preset on the stack, which together with the new touch state overflowed it and froze the unit on the boot logo. Startup preset loading now uses the not-yet-used current preset buffer as scratch space (largest stack frame down from 1608 to 56 bytes), and the minimum stack size in the linker script was raised from `0x400` to `0x600`, so the link fails if RAM use grows into the space the stack really needs.

### 7. Sequencer recording fix

Customers reported that recorded notes were very short, or that nothing was recorded at all although the notes sounded while recording (`sw/Core/Src/plinky/synth/sequencer.c`):

- Plinky_LPE only records a touch while its pressure is still rising. With the smoothed Plinky4x touch pressure that is only the first moment of a note, so held notes were cut short. A touch that started with rising pressure now keeps recording for as long as it is held, in live and in step recording.
- Light touches whose pressure compressed to zero were played but not recorded. Every touch that sounds is now recorded with at least the minimum pressure.

## Building

Requires the [Arm GNU toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (`arm-none-eabi-gcc`, tested with 13.3.rel1).

```sh
cd sw/nocube_makefile
make TOOLCHAIN_LOCATION=      # uses arm-none-eabi-gcc from PATH
python3 ../../builds/uf2conv.py -c -f STM32L4 -o plinky4x.uf2 RELEASE/plinkyblack.hex
```

Flash is almost full (about 3 KB left), so keep additions small.

## Hardware notes

Some touch problems cannot be fixed in firmware:

- If the electrode tooth pitch is wider than a fingertip, sliding moves in steps. This needs an electrode change.
- Choose the sampling capacitors for the capacitance of the longer electrodes, keep touch traces away from LED traces (with a hatched ground between them), and make sure the panel sits flat on the electrodes without an air gap.

The 8 LEDs on the CV expander (DAC7554, outputs A/B/X/Y) are driven by the CV outputs themselves, so their brightness is the CV voltage and the **LED bright** setting does not affect them. Making them dimmable needs a hardware change, for example a MOSFET in their common return driven by a PWM pin, or a separate LED driver.

## License

Same as Plinky_LPE and the official Plinky firmware, see [LICENSE.md](LICENSE.md): software under the MIT License, the Plinky logo and graphic elements under CC BY-SA 4.0, hardware under CERN-OHL-P v2. Third-party code keeps its original license.

Original firmware by mmalex ([plinkysynth](https://github.com/plinkysynth/plinky_public)) and the Plinky_LPE maintainers ([ember-labs-io](https://github.com/ember-labs-io/Plinky_LPE)). Plinky4x changes by FREEPOET.
