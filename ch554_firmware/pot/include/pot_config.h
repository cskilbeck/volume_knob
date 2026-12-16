#pragma once

//////////////////////////////////////////////////////////////////////
// Tiny MIDI Pot config. See POT-FIRMWARE-PLAN.md section 2.
//
// KEEP IN STEP WITH pot_config_map IN web_unified_config/src/midi/Midi.js.
// This struct IS the wire format (SDCC packs it, uint16s are little-endian).
// Fields are APPEND-ONLY, into pad: that is what lets a newer configurator
// read an older device and hide the controls it doesn't have.

// devtype 0x2 (0x0 = encoder knob, 0x1 = TRS adapter, 0x8 = HID), format 1
#define CONFIG_VERSION MAKE_CONFIG_VERSION(CONFIG_DEVTYPE_POT, 0x1)

//////////////////////////////////////////////////////////////////////
// flags. pf_invert, pf_14bit and pf_log_curve have the TRS adapter's bit
// values so the configurator can share the controls.

enum pot_config_flags
{
    pf_invert = 0x0002,             // reverse direction of travel
    pf_14bit = 0x0004,              // send MSB (cc_msb) + LSB (cc_lsb) rather than MSB alone
    pf_log_curve = 0x0080,          // cube the response: audio-taper feel
    pf_send_on_connect = 0x0100,    // send the current position once after USB enumeration
    pf_led_invert = 0x0200          // LED normally on
};

//////////////////////////////////////////////////////////////////////

enum pot_led_mode
{
    led_mode_off = 0,
    led_mode_flash_on_change = 1,
    led_mode_flash_at_limit = 2,
    led_mode_track_value = 3,

    num_led_modes = 4
};

//////////////////////////////////////////////////////////////////////

#define POT_OVERSAMPLE 16                       // ADC conversions summed per tick
#define POT_RAW_MAX (255 * POT_OVERSAMPLE)      // 4080
#define POT_OUT_MAX 16383                       // output values are always held 14-bit
#define POT_MIN_LIVE_PERCENT 10                 // the travel window can't be squeezed below this
#define POT_MIN_CAL_SPAN 256                    // narrower calibration than this is rejected
#define POT_MAX_SMOOTHING 6                     // IIR shift
// The hysteresis leaves the value up to jitter_filter counts short of the knob,
// so it must stay below the built-in end margin (2% of 4080 = 81, END_MARGIN_DIV
// in pot.c) or 0 and 127 become unreachable. Matches the configurator's slider.
#define POT_MAX_JITTER 64

//////////////////////////////////////////////////////////////////////

typedef struct pot_config
{
    uint8 config_version;    // 00 CONFIG_VERSION - must be 1st byte!
    uint8 channel;           // 01 0..15
    uint8 cc_msb;            // 02 CC number (MSB when pf_14bit)
    uint8 cc_lsb;            // 03 CC number for the LSB
    uint16 flags;            // 04 see enum above
    uint16 in_min;           // 06 calibrated raw reading at the low end (0..POT_RAW_MAX)
    uint16 in_max;           // 08 ...and at the high end
    uint16 out_min;          // 10 CC range, ALWAYS 14-bit (7-bit = >> 7), may be reversed
    uint16 out_max;          // 12
    uint8 travel_lo;         // 14 extra dead zone: live travel starts at this %...
    uint8 travel_hi;         // 15 ...and ends at this % (of what END_MARGIN leaves)
    uint8 jitter_filter;     // 16 hysteresis, raw counts
    uint8 smoothing;         // 17 IIR shift, 0 = none
    uint8 led_mode;          // 18 enum pot_led_mode
    uint8 led_brightness;    // 19 0..100 %, scales every LED mode
    uint8 pad[6];            // 20 append-only from here
} pot_config_t;

STATIC_ASSERT(sizeof(pot_config_t) == CONFIG_MAX_LEN);

#define POT_FLAG(mask) ((pot_config.flags & (mask)) != 0)

//////////////////////////////////////////////////////////////////////

extern __code const pot_config_t default_pot_config;

void load_config();
bool save_config();

// clamp every field to something the pipeline can use - a config is never trusted
void sanitise_config(pot_config_t __xdata *c);
