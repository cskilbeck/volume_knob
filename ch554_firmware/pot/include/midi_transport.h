#pragma once

//////////////////////////////////////////////////////////////////////
// USB MIDI transport for the Tiny MIDI Pot: SysEx config protocol, 7-bit
// packing, the outgoing packet queue and CC sending.
//
// COPIED from midi/src/midi.c (the encoder knob) rather than shared, so the
// shipped knob firmware didn't have to change while this was written. Keep the
// wire protocol identical; see POT-FIRMWARE-PLAN.md section 6 for the plan to
// consolidate the two.

#define MIDI_QUEUE_LEN 16

typedef STRUCT_QUEUE(uint32, MIDI_QUEUE_LEN) midi_queue_t;

void midi_init();
void midi_update();
void midi_usb_receive(uint8 len);

// queue a control change: 7-bit (one message) or 14-bit (MSB on cc_msb then LSB on cc_lsb)
// returns false if there wasn't room in the queue
bool send_cc(uint8 channel, uint8 cc_msb, uint8 cc_lsb, uint16 value, bool is_extended);

// true while a SysEx reply is still going out
bool midi_sysex_busy();
