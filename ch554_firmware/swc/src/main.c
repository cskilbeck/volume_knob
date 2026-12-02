#include "main.h"

#define BOOT_FLASH_LED_COUNT 10
#define BOOT_FLASH_LED_SPEED 20

//////////////////////////////////////////////////////////////////////
// Runs before RAM init, as early as possible after reset.
// Out of reset P3.6/P3.7 are quasi-bidirectional with weak pull-ups, which
// would switch the ladder MOSFETs on - drive them low (push-pull) right away.
// Returning 0 lets the normal RAM initialisation proceed.

unsigned char __sdcc_external_startup(void)
{
    P3 &= (uint8)~SWC_MASK;
    P3_MOD_OC &= (uint8)~SWC_MASK;
    P3_DIR_PU |= SWC_MASK;
    return 0;
}

//////////////////////////////////////////////////////////////////////
// Button held at power-up: after BOOTLOADER_HOLD_MS go to the bootloader,
// otherwise wait for it to be (cleanly) released and carry on, swallowing
// that press so it doesn't send PRESS.

static void check_bootloader_hold()
{
    if(BTN_BIT != 0) {
        return;
    }

    uint16 elapsed = 0;
    uint8 released = 0;

    TF2 = 0;
    while(released < BOOT_RELEASE_MS) {
        if(TF2) {
            TF2 = 0;
            elapsed += 1;
            released = (BTN_BIT != 0) ? released + 1 : 0;

            // slow blink so it's obvious something is happening
            LED_BIT = (elapsed & 0x100) ? LED_ON : LED_OFF;

            if(elapsed >= BOOTLOADER_HOLD_MS) {
                swc_off();
                goto_bootloader();
            }
        }
    }
    LED_BIT = LED_OFF;
}

//////////////////////////////////////////////////////////////////////

void main()
{
    watchdog_mode_select(0);    // may still be enabled after a watchdog reset
    swc_init();

    clk_init();
    tick_init();
    led_init();
    encoder_init();

    check_bootloader_hold();

    led_flash_n_times(BOOT_FLASH_LED_COUNT, BOOT_FLASH_LED_SPEED);

    // watchdog counts at Fsys/65536 and resets on overflow from 0xFF:
    // fed with 0 every 1ms tick, it fires after ~2.8s at 6MHz if the loop hangs,
    // and the reset releases the ladder MOSFETs
    watchdog_mode_select(1);

    bool button_state = false;
    uint8 button_debounce_ticks = 0;

    while(1) {

        bool new_state = !BTN_BIT;

        if(new_state != button_state && button_debounce_ticks > 1) {
            button_debounce_ticks = 0;
            button_state = new_state;
            if(new_state) {
                swc_on_press();
            } else {
                swc_on_release();
            }
        }

        if(TF2) {    // 1ms tick
            TF2 = 0;
            watchdog_feed(0);
            if(button_debounce_ticks <= 2) {
                button_debounce_ticks += 1;
            }
            swc_on_tick();
            led_on_tick();
        }

        int8 direction = encoder_read();
        if(direction != 0) {
            swc_on_rotate(direction);
        }

        led_update();
    }
}
