#include "main.h"

//////////////////////////////////////////////////////////////////////
// Output engine, driven from the 1ms tick.
//
// Rotation:  each detent queues one pulse - MARK (A or B on) for SWC_MARK_MS
//            then SPACE (off) for SWC_SPACE_MS. The queue is a signed count
//            capped at +/-SWC_QUEUE_MAX; reversing direction discards
//            whatever was queued in the old direction.
//
// Button:    discards queued rotation, cuts any MARK short (via a SPACE so the
//            interface sees a release), then holds A+B for as long as the
//            button is down - at least SWC_PRESS_MIN_MS, at most SWC_HOLD_MAX_MS
//            (0 = no limit) - followed by a SPACE. Rotation is ignored while
//            the button is down.

typedef enum swc_state
{
    swc_idle = 0,
    swc_mark,
    swc_space,
    swc_hold
} swc_state_t;

static swc_state_t state;
static uint16 timer;           // ms remaining in MARK/SPACE, ms elapsed in HOLD
static int8 pending;           // queued detents, +ve = clockwise
static bool button_down;
static bool press_pending;     // a press is waiting to be output

//////////////////////////////////////////////////////////////////////

static void start_space()
{
    swc_set_output(SWC_OUT_IDLE);
    state = swc_space;
    timer = SWC_SPACE_MS;
}

//////////////////////////////////////////////////////////////////////

static void start_next()
{
    if(press_pending) {
        press_pending = false;
        swc_set_output(SWC_OUT_PRESS);
        state = swc_hold;
        timer = 0;
        led_flash();

    } else if(pending != 0) {
        if(pending > 0) {
            pending -= 1;
            swc_set_output(SWC_OUT_CW);
        } else {
            pending += 1;
            swc_set_output(SWC_OUT_CCW);
        }
        state = swc_mark;
        timer = SWC_MARK_MS;
        led_flash();

    } else {
        state = swc_idle;
    }
}

//////////////////////////////////////////////////////////////////////

void swc_init()
{
    swc_off();
    gpio_init(SWC_PORT, SWC_A_PIN, gpio_output_push_pull);
    gpio_init(SWC_PORT, SWC_B_PIN, gpio_output_push_pull);

    state = swc_idle;
    timer = 0;
    pending = 0;
    button_down = false;
    press_pending = false;
}

//////////////////////////////////////////////////////////////////////

void swc_off()
{
    swc_set_output(SWC_OUT_IDLE);
}

//////////////////////////////////////////////////////////////////////
// Before jumping to the bootloader: stop driving P3.6/P3.7 (float inputs) and
// give them back to the USB transceiver, as the bootloader expects. The 47k
// gate pull-downs (R4, R5) hold the MOSFETs off.

void swc_release_pins()
{
    swc_off();
    gpio_init(SWC_PORT, SWC_A_PIN, gpio_input_no_pullup);
    gpio_init(SWC_PORT, SWC_B_PIN, gpio_input_no_pullup);
    PIN_FUNC |= bUSB_IO_EN;
}

//////////////////////////////////////////////////////////////////////

void swc_on_tick()
{
    switch(state) {

    case swc_idle:
        start_next();
        break;

    case swc_mark:
        if(--timer == 0) {
            start_space();
        }
        break;

    case swc_space:
        if(--timer == 0) {
            start_next();
        }
        break;

    case swc_hold:
        timer += 1;
        if(!button_down && timer >= SWC_PRESS_MIN_MS) {
            start_space();
        }
#if SWC_HOLD_MAX_MS != 0
        else if(timer >= SWC_HOLD_MAX_MS) {
            start_space();    // stuck/held too long: let go, ignore until released
        }
#endif
        break;
    }
}

//////////////////////////////////////////////////////////////////////

void swc_on_rotate(int8 direction)
{
    if(button_down) {
        return;
    }

    int8 d = (direction == ROTATE_CW) ? 1 : -1;

    if((d > 0 && pending < 0) || (d < 0 && pending > 0)) {
        pending = 0;    // reversed: drop the old direction
    }

    pending += d;

    if(pending > SWC_QUEUE_MAX) {
        pending = SWC_QUEUE_MAX;
    } else if(pending < -SWC_QUEUE_MAX) {
        pending = -SWC_QUEUE_MAX;
    }
}

//////////////////////////////////////////////////////////////////////

void swc_on_press()
{
    button_down = true;
    press_pending = true;
    pending = 0;

    if(state == swc_mark) {
        start_space();    // the interface must see a release before PRESS
    }
}

//////////////////////////////////////////////////////////////////////

void swc_on_release()
{
    button_down = false;
}
