//////////////////////////////////////////////////////////////////////
// Tiny MIDI Pot - see POT-FIRMWARE-PLAN.md
//
// No encoder or button, so no boot-button check: the bootloader is reached by
// bridging the PGM and 3V3 pads while plugging in (D+ pulled up), or with
// SysEx 0x05 from the configurator. A blank chip starts in the bootloader.

#include "main.h"

void main()
{
    clk_init();

    // before anything else: P1.4 (the wiper) must be a high-impedance input
    pot_init();

    tick_init();
    uart0_init();
    led_init();

    EA = 1;    // global irq enable

    printf(CLEAR_CONSOLE "---------- Tiny MIDI Pot ----------\nCHIP ID: %08lX\n", chip_id);

    load_config();
    pot_config_changed();
    midi_init();
    usb_init();
    led_flash_n_times(BOOT_FLASH_LED_COUNT, BOOT_FLASH_LED_SPEED);
    usb_wait_for_connection();

    tick_wait(250);

    led_flash();

    pot_connected();

    pot_led_start();

    while(1) {

        if(TF2) {    // 1kHz tick
            TF2 = 0;
            pot_tick();
        }

        for(uint8 i = 0; i < num_endpoints; ++i) {    // process or discard any incoming USB data
            uint8 got = usb.recv_len[i];
            if(got != 0 && i == endpoint_2) {
                midi_usb_receive(got);
            }
            usb.recv_len[i] = 0;
        }

        midi_update();

        pot_led_update();
    }
}
