#pragma once

//////////////////////////////////////////////////////////////////////
// Resistive SWC output
//
// Both ladder MOSFETs drain onto the single SWC wire, so the interface sees:
//
//   neither on  -> open        (idle)
//   A on        -> R10 = 1k5   (RIGHT / clockwise)          A = P3.6
//   B on        -> R9  = 1k    (LEFT / counter-clockwise)   B = P3.7
//   A and B on  -> 600R        (PRESS)

#define SWC_A (1u << SWC_A_PIN)
#define SWC_B (1u << SWC_B_PIN)
#define SWC_MASK (SWC_A | SWC_B)

#define SWC_OUT_IDLE 0
#define SWC_OUT_CW SWC_A
#define SWC_OUT_CCW SWC_B
#define SWC_OUT_PRESS (SWC_A | SWC_B)

//////////////////////////////////////////////////////////////////////
// Set the output in a single write to P3 so PRESS goes straight from
// open to 600R without passing through 1k or 1k5.
// Nothing else (and no ISR) writes P3.

#define swc_set_output(bits) (P3 = (P3 & (uint8)~SWC_MASK) | (uint8)(bits))

//////////////////////////////////////////////////////////////////////

void swc_init();
void swc_off();
void swc_release_pins();
void swc_on_tick();
void swc_on_rotate(int8 direction);
void swc_on_press();
void swc_on_release();
