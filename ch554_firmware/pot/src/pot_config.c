//////////////////////////////////////////////////////////////////////

#include "main.h"

//////////////////////////////////////////////////////////////////////

__code const pot_config_t default_pot_config = {
    CONFIG_VERSION,             // uint8 config_version
    0,                          // uint8 channel
    7,                          // uint8 cc_msb          (volume, like the encoder knob)
    39,                         // uint8 cc_lsb          (cc_msb + 32)
    0,                          // uint16 flags          (7-bit, linear, no send on connect)
    0,                          // uint16 in_min         (uncalibrated: the whole ADC range)
    POT_RAW_MAX,                // uint16 in_max
    0,                          // uint16 out_min        (CC range 0..127)
    POT_OUT_MAX,                // uint16 out_max
    0,                          // uint8 travel_lo       (no extra dead zone)
    100,                        // uint8 travel_hi
    24,                         // uint8 jitter_filter   (~1.5 LSB of the 8-bit ADC; tune at bring-up)
    2,                          // uint8 smoothing
    led_mode_flash_at_limit,    // uint8 led_mode
    100,                        // uint8 led_brightness
    { 0, 0, 0, 0, 0, 0 }        // uint8 pad[6]
};

//////////////////////////////////////////////////////////////////////
// Everything is clamped rather than trusted: the host writes this struct, and a
// bad value must not be able to wedge the pipeline (e.g. a zero-width window).

void sanitise_config(pot_config_t __xdata *c)
{
    c->channel &= 0x0f;
    c->cc_msb &= 0x7f;
    c->cc_lsb &= 0x7f;

    if(c->in_max > POT_RAW_MAX) {
        c->in_max = POT_RAW_MAX;
    }
    if(c->in_min >= c->in_max || (c->in_max - c->in_min) < POT_MIN_CAL_SPAN) {
        c->in_min = 0;
        c->in_max = POT_RAW_MAX;
    }

    if(c->out_min > POT_OUT_MAX) {
        c->out_min = POT_OUT_MAX;
    }
    if(c->out_max > POT_OUT_MAX) {
        c->out_max = POT_OUT_MAX;
    }

    if(c->travel_lo > 100 - POT_MIN_LIVE_PERCENT) {
        c->travel_lo = 100 - POT_MIN_LIVE_PERCENT;
    }
    if(c->travel_hi > 100) {
        c->travel_hi = 100;
    }
    if(c->travel_hi < c->travel_lo + POT_MIN_LIVE_PERCENT) {
        c->travel_hi = c->travel_lo + POT_MIN_LIVE_PERCENT;
    }

    if(c->jitter_filter > POT_MAX_JITTER) {
        c->jitter_filter = POT_MAX_JITTER;
    }
    if(c->smoothing > POT_MAX_SMOOTHING) {
        c->smoothing = POT_MAX_SMOOTHING;
    }
    if(c->led_mode >= num_led_modes) {
        c->led_mode = led_mode_flash_at_limit;
    }
    if(c->led_brightness > 100) {
        c->led_brightness = 100;
    }
}

//////////////////////////////////////////////////////////////////////

void load_config()
{
    if(!flash_load(&pot_config, sizeof(pot_config_t))) {

        // no valid config in the flash, use the default
        memcpy(&pot_config, &default_pot_config, sizeof(pot_config_t));
    }
    sanitise_config(&pot_config);
}

//////////////////////////////////////////////////////////////////////

bool save_config()
{
    return flash_save(&pot_config, sizeof(pot_config_t));
}
