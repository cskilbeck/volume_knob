//////////////////////////////////////////////////////////////////////
// Pot -> CC pipeline. See POT-FIRMWARE-PLAN.md section 3.2:
//
//   ADC (8-bit, VCC ref) -> 16x oversample (sum, 0..4080) -> IIR smoothing
//     -> hysteresis (jitter_filter) -> window (calibration, END_MARGIN, travel %)
//     -> rescale to out_min..out_max, optional cube curve, invert LAST
//     -> 7-bit (>> 7) or 14-bit -> send only if the TRANSMITTED value changed
//
// The track is across VUSB/GND and the ADC is referenced to VCC = VUSB, so the
// reading is ratiometric: the same knob position reads the same on any host.

#include "main.h"

//////////////////////////////////////////////////////////////////////

// 2% of the calibrated span is always trimmed off each end, so both ends of the
// CC range are reachable on every pot, calibrated or not. Tune at bring-up.
#define END_MARGIN_DIV 50

// fixed point for the position along the live window, 0..CURVE_ONE
#define CURVE_SHIFT 12
#define CURVE_ONE (1u << CURVE_SHIFT)

// the IIR accumulator holds the reading << SMOOTH_FRAC (4080 << 4 fits a uint16)
#define SMOOTH_FRAC 4

// at most one CC per this many ticks (ms)
#define SEND_INTERVAL_TICKS 5

// flash-on-change: at most one flash per this many ticks, or a sweep strobes
#define LED_FLASH_INTERVAL_TICKS 100

#define NOTHING_SENT 0xFFFF

// On the POT board the LED is on P1.5, which is PWM1, so it's dimmed in
// hardware. Software PWM (comparing against TL0 from the main loop) flickered
// at low duty: pot_tick holds the loop for 100us+ every 1ms (16 ADC
// conversions plus 32-bit maths), and the pin can't change while it does.
// The devkit's LED is on P1.6 (no PWM), so it keeps the software version.
#if DEVICE == DEVICE_POT
#define POT_LED_HW_PWM 1
#define PWM_CLOCK_DIV 4    // 24MHz / 4 / 256 steps = 23.4kHz, well above visible or audible
#endif

//////////////////////////////////////////////////////////////////////

extern __code uint8 const led_gamma[256];

static uint16 raw_sum;       // latest POT_OVERSAMPLE conversions, summed
static uint16 acc;           // IIR state, << SMOOTH_FRAC
static uint16 held;          // after hysteresis: what the mapping sees

static uint16 win_lo;        // live window in raw counts
static uint16 win_span;      // never 0 (sanitise_config guarantees a usable window)

static uint16 out_value;     // mapped, 14-bit domain
static uint16 tx_value;      // in the units actually sent (7- or 14-bit)
static uint16 last_sent;     // tx units, NOTHING_SENT before the first send
static uint16 limit_a;       // ends of the CC range in tx units
static uint16 limit_b;
static uint8 track_level;    // led_mode_track_value: 0..255

static uint16 led_scale;     // led_brightness % as 0..256
static uint8 send_wait;      // ticks since the last send (saturating)
static uint8 flash_wait;     // ticks since the last activity flash (saturating)
static bool armed;           // USB is up: sending allowed

#if defined(POT_LED_HW_PWM)
static bool led_pwm_on;      // PWM1 owns the LED pin (after the boot flashes)
static uint8 led_duty;       // last value written to PWM_DATA1
#endif

//////////////////////////////////////////////////////////////////////

static uint8 adc_convert()
{
    ADC_START = 1;
    while(ADC_START) {
    }
    return ADC_DATA;
}

//////////////////////////////////////////////////////////////////////

static uint16 adc_sample()
{
    uint16 sum = 0;
    for(uint8 i = 0; i < POT_OVERSAMPLE; ++i) {
        sum += adc_convert();
    }
    return sum;
}

//////////////////////////////////////////////////////////////////////

static uint16 to_tx_units(uint16 v)
{
    return POT_FLAG(pf_14bit) ? v : (v >> 7);
}

//////////////////////////////////////////////////////////////////////
// held (raw) -> 14-bit output

static uint16 map_value(uint16 v)
{
    if(v < win_lo) {
        v = win_lo;
    }
    v -= win_lo;
    if(v > win_span) {
        v = win_span;
    }

    uint16 pos = (uint16)(((uint32)v << CURVE_SHIFT) / win_span);    // 0..CURVE_ONE

    // cube it: a linear pot feels like an audio-taper one (halfway lands at 1/8)
    if(POT_FLAG(pf_log_curve)) {
        uint16 sq = (uint16)(((uint32)pos * pos) >> CURVE_SHIFT);
        pos = (uint16)(((uint32)sq * pos) >> CURVE_SHIFT);
    }

    uint16 olo = pot_config.out_min;
    uint16 ohi = pot_config.out_max;
    uint16 out;

    if(ohi >= olo) {
        out = olo + (uint16)(((uint32)pos * (ohi - olo)) >> CURVE_SHIFT);
    } else {
        out = olo - (uint16)(((uint32)pos * (olo - ohi)) >> CURVE_SHIFT);
    }

    // invert LAST, so it reverses whatever came before it, curve included
    // (same rule as the TRS adapter)
    if(POT_FLAG(pf_invert)) {
        out = olo + ohi - out;
    }
    return out;
}

//////////////////////////////////////////////////////////////////////
// recompute everything downstream of `held`

static void update_output()
{
    out_value = map_value(held);
    tx_value = to_tx_units(out_value);

    uint16 olo = pot_config.out_min;
    uint16 ohi = pot_config.out_max;
    uint16 range = (ohi >= olo) ? (ohi - olo) : (olo - ohi);
    uint16 from_lo = (out_value >= olo) ? (out_value - olo) : (olo - out_value);

    track_level = (range == 0) ? 255 : (uint8)(((uint32)from_lo * 255) / range);
}

//////////////////////////////////////////////////////////////////////

void pot_init()
{
    // high-impedance input, no pull-up: the wiper must never be driven
    gpio_init(POT_PORT, POT_PIN, gpio_input_no_pullup);

    ADC_CFG = bADC_EN | bADC_CLK;    // power on, fast clock (96 Fosc per conversion)
    ADC_CHAN1 = (POT_ADC_CHAN >> 1) & 1;
    ADC_CHAN0 = POT_ADC_CHAN & 1;

    adc_sample();    // let the ADC settle; throw the first lot away

    // prime the filters with where the knob is now, so nothing ramps up from 0
    raw_sum = adc_sample();
    acc = raw_sum << SMOOTH_FRAC;
    held = raw_sum;

    last_sent = NOTHING_SENT;
    send_wait = 255;
    flash_wait = 255;
    armed = false;
}

//////////////////////////////////////////////////////////////////////

void pot_config_changed()
{
    uint16 lo = pot_config.in_min;
    uint16 span = pot_config.in_max - lo;
    uint16 margin = span / END_MARGIN_DIV;

    lo += margin;
    span -= margin * 2;

    win_lo = lo + (uint16)(((uint32)span * pot_config.travel_lo) / 100);
    win_span = (uint16)(((uint32)span * (pot_config.travel_hi - pot_config.travel_lo)) / 100);
    if(win_span == 0) {
        win_span = 1;
    }

    limit_a = to_tx_units(pot_config.out_min);
    limit_b = to_tx_units(pot_config.out_max);

    led_scale = ((uint16)pot_config.led_brightness * 256) / 100;

    update_output();

    // a new config doesn't send anything by itself: the next movement does
    if(armed) {
        last_sent = tx_value;
    }

    printf("window %u + %u, out %u..%u\n", win_lo, win_span, pot_config.out_min, pot_config.out_max);
}

//////////////////////////////////////////////////////////////////////

void pot_connected()
{
    armed = true;

    // pf_send_on_connect: leave last_sent unset so the current value goes out
    // on the next tick. Otherwise nothing is sent until the knob moves, so
    // plugging in never makes a DAW parameter jump.
    if(!POT_FLAG(pf_send_on_connect)) {
        last_sent = tx_value;
    }
}

//////////////////////////////////////////////////////////////////////

static void on_sent(uint16 v)
{
    switch(pot_config.led_mode) {

    case led_mode_flash_on_change:
        if(flash_wait >= LED_FLASH_INTERVAL_TICKS) {
            flash_wait = 0;
            led_flash();
        }
        break;

    case led_mode_flash_at_limit:
        // only on arrival: we only send on change, so v differs from the last value
        if(v == limit_a || v == limit_b) {
            led_flash();
        }
        break;
    }
}

//////////////////////////////////////////////////////////////////////

void pot_tick()
{
    if(send_wait != 255) {
        send_wait += 1;
    }
    if(flash_wait != 255) {
        flash_wait += 1;
    }

    // sample + smooth

    raw_sum = adc_sample();

    uint16 target = raw_sum << SMOOTH_FRAC;
    uint8 shift = pot_config.smoothing;

    if(shift == 0) {
        acc = target;
    } else if(target > acc) {
        acc += (target - acc) >> shift;
    } else {
        acc -= (acc - target) >> shift;
    }
    uint16 filtered = acc >> SMOOTH_FRAC;

    // hysteresis: `held` trails the reading by up to jitter_filter counts, so a
    // knob at rest never chatters, but a moving one is tracked continuously

    uint8 j = pot_config.jitter_filter;

    if(filtered > held + j) {
        held = filtered - j;
        update_output();
    } else if(filtered + j < held) {
        held = filtered + j;
        update_output();
    }

    // send

    if(armed && tx_value != last_sent && send_wait >= SEND_INTERVAL_TICKS && !midi_sysex_busy()) {

        if(send_cc(pot_config.channel, pot_config.cc_msb, pot_config.cc_lsb, tx_value, POT_FLAG(pf_14bit))) {
            last_sent = tx_value;
            send_wait = 0;
            on_sent(tx_value);
        }
    }

    // LED level

    if(pot_config.led_mode == led_mode_track_value) {
        led_brightness = track_level;
    } else {
        led_on_tick();    // fade out the last flash
    }
}

//////////////////////////////////////////////////////////////////////

void pot_led_update()
{
    uint8 level = led_brightness;

    if(pot_config.led_mode == led_mode_off) {
        level = 0;
    }
    if(POT_FLAG(pf_led_invert)) {
        level = 255 - level;
    }
    uint8 duty = (uint8)(((uint16)led_gamma[level] * led_scale) >> 8);

#if defined(POT_LED_HW_PWM)
    if(led_pwm_on && duty != led_duty) {
        led_duty = duty;
        PWM_DATA1 = duty;    // on for duty/256 of each cycle
    }
#else
    LED_BIT = (duty <= TL0) ? LED_OFF : LED_ON;
#endif
}

//////////////////////////////////////////////////////////////////////

void pot_led_start()
{
#if defined(POT_LED_HW_PWM)
    led_duty = 0;
    PWM_DATA1 = 0;
    PWM_CK_SE = PWM_CLOCK_DIV;
    // active low (the LED sinks into P1.5): idle high, low for PWM_DATA1 counts.
    // Writing this also releases bPWM_CLR_ALL, which is set out of reset.
    PWM_CTRL = bPWM1_POLAR | bPWM1_OUT_EN;
    led_pwm_on = true;
#endif
}

//////////////////////////////////////////////////////////////////////

void pot_led_stop()
{
#if defined(POT_LED_HW_PWM)
    led_pwm_on = false;
    PWM_CTRL = bPWM_CLR_ALL;    // reset state: P1.5 follows LED_BIT again
    LED_BIT = LED_OFF;
#endif
}

//////////////////////////////////////////////////////////////////////

uint16 pot_probe_raw()
{
    return raw_sum;
}

uint16 pot_probe_filtered()
{
    return acc >> SMOOTH_FRAC;
}

uint16 pot_probe_held()
{
    return held;
}

uint16 pot_probe_output()
{
    return out_value;
}
