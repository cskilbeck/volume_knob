#pragma once

//////////////////////////////////////////////////////////////////////
// Pot reading -> CC. See POT-FIRMWARE-PLAN.md section 3.2.

// Set P1.4 to a high-impedance input and power up the ADC. Call FIRST: until
// this runs, nothing should touch P1.4 (there's no series resistor on the wiper).
void pot_init();

// Recompute the input window after the config changes. Doesn't send anything.
void pot_config_changed();

// Call once USB is up: arms sending, and sends the position if pf_send_on_connect.
void pot_connected();

// 1kHz: sample, filter, map, send if the value changed, drive the LED level.
void pot_tick();

// PWM the LED from the current level. Call as often as possible.
void pot_led_update();

// Hand the LED pin to the hardware PWM (POT board) after the boot flashes, and
// back to LED_BIT before anything else flashes it (e.g. goto_bootloader). The
// devkit's LED isn't on a PWM pin, so these do nothing there.
void pot_led_start();
void pot_led_stop();

// For the probe SysEx: latest 16x raw sum, IIR-filtered, after hysteresis, mapped output.
uint16 pot_probe_raw();
uint16 pot_probe_filtered();
uint16 pot_probe_held();
uint16 pot_probe_output();
