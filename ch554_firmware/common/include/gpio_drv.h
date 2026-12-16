#pragma once

//////////////////////////////////////////////////////////////////////

#define PORT1 0x90
#define PORT3 0xB0

#if DEVICE == DEVICE_ORIGINAL

// USB Micro B version

#define ROTA_PORT PORT3
#define ROTB_PORT PORT3
#define BTN_PORT PORT3
#define LED_PORT PORT1

#define ROTA_PIN 1
#define ROTB_PIN 0
#define BTN_PIN 2
#define LED_PIN 4

#define LED_ON 0
#define LED_OFF 1

#elif DEVICE == DEVICE_DIRECT

// USB A version

#define ROTA_PORT PORT1
#define ROTB_PORT PORT1
#define BTN_PORT PORT1
#define LED_PORT PORT1

#define ROTA_PIN 6
#define ROTB_PIN 4
#define BTN_PIN 7
#define LED_PIN 5

#define LED_ON 0
#define LED_OFF 1

#elif DEVICE == DEVICE_DEVKIT

// CH554G Devkit version

#define UART_TX_PORT PORT3
#define UART_RX_PORT PORT3
#define ROTA_PORT PORT3
#define ROTB_PORT PORT3
#define BTN_PORT PORT3
#define LED_PORT PORT1

#define UART_TX_PIN 0
#define UART_RX_PIN 1
#define ROTA_PIN 3
#define ROTB_PIN 4
#define BTN_PIN 2
#define LED_PIN 6

#define LED_ON 1
#define LED_OFF 0

#elif DEVICE == DEVICE_ORIGINAL_V2

#define ROTA_PORT PORT1
#define ROTB_PORT PORT1
#define BTN_PORT PORT1
#define LED_PORT PORT1

#define BTN_PIN 4
#define LED_PIN 5
#define ROTA_PIN 6
#define ROTB_PIN 7

#define LED_ON 0
#define LED_OFF 1

#elif DEVICE == DEVICE_SWC

// Resistive SWC version (pcb/resistive), CH554E MSOP-10. Checked against the
// resistive.PcbDoc netlist and the CH554E pinout (1 P1.4, 2 P1.5, 3 P1.6,
// 4 P1.7, 5 RST, 6 P3.6, 7 P3.7) on 2026-12-02. NOT the same as ORIGINAL_V2:
// the LED and button are the other way round, and the encoder A/B nets are
// swapped. The USB pins drive the ladder MOSFET gates instead of USB.

#define ROTA_PORT PORT1
#define ROTB_PORT PORT1
#define BTN_PORT PORT1
#define LED_PORT PORT1
#define SWC_PORT PORT3

#define LED_PIN 4      // pin 1, P1.4 -> D1 cathode (anode via R1 1k to 5V)
#define BTN_PIN 5      // pin 2, P1.5 -> R6 220R -> encoder switch to GND
#define ROTB_PIN 6     // pin 3, P1.6 = RB_IN
#define ROTA_PIN 7     // pin 4, P1.7 = RA_IN
#define SWC_A_PIN 6    // pin 6, P3.6 -> R2 -> GA, Q1 pin 2 -> DA -> R10 1k5 (RIGHT)
#define SWC_B_PIN 7    // pin 7, P3.7 -> R3 -> GB, Q1 pin 5 -> DB -> R9 1k (LEFT)

#define LED_ON 0
#define LED_OFF 1

#elif DEVICE == DEVICE_POT

// Tiny MIDI Pot (pcb/pot), CH554E MSOP-10. Checked against the pot.NET netlist
// (Output/2026-12-05): pin 1 P1.4 = POT (RV1 wiper, track across VUSB/GND),
// pin 2 P1.5 = LED_C (D1 cathode, anode via R1 680R to VUSB). P1.6/P1.7 unused.
// No encoder or button: the bootloader is reached via the PGM pad or SysEx 0x05.

#define LED_PORT PORT1
#define POT_PORT PORT1

#define LED_PIN 5
#define POT_PIN 4         // AIN1
#define POT_ADC_CHAN 1    // ADC_CHAN1:0 = 01 selects AIN1 (P1.4)

#define LED_ON 0
#define LED_OFF 1

#else

#error DEVICE NOT DEFINED!?

#endif

// The pot is read on AIN1 (P1.4) on the devkit too, which leaves P1.4 free
#if DEVICE == DEVICE_DEVKIT
#define POT_PORT PORT1
#define POT_PIN 4
#define POT_ADC_CHAN 1
#endif

#if defined(ROTA_PIN)
SBIT(ROTA_BIT, ROTA_PORT, ROTA_PIN);
SBIT(ROTB_BIT, ROTB_PORT, ROTB_PIN);
SBIT(BTN_BIT, BTN_PORT, BTN_PIN);
#endif
SBIT(LED_BIT, LED_PORT, LED_PIN);

//////////////////////////////////////////////////////////////////////

typedef enum gpio_state
{
    gpio_input_no_pullup = 0,
    gpio_output_push_pull = 1,
    gpio_output_open_drain = 2,
    gpio_input_pullup = 3
} gpio_state_t;

void gpio_init(uint8 port, uint8 bitpos, gpio_state_t state);
