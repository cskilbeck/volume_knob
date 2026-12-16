//////////////////////////////////////////////////////////////////////
// USB MIDI transport for the Tiny MIDI Pot.
//
// COPIED from midi/src/midi.c (the encoder knob) and trimmed: the SysEx
// protocol, 7-bit packing and queue handling are the same on the wire. The
// differences are the model number, the config it reads and writes, a probe
// command, and no incoming-CC tracking (the host can't move a pot). See
// POT-FIRMWARE-PLAN.md section 6 for consolidating the two copies.

#include "main.h"

#define XDATA __xdata
#include "xdata_extra.h"
#undef XDATA

//////////////////////////////////////////////////////////////////////

#define MIDI_MANUFACTURER_ID 0x36    // same family as the encoder knob and TRS adapter
#define MIDI_FAMILY_CODE 0x5544
#define MIDI_MODEL_NUMBER 0x3324     // 0x3322 encoder knob, 0x3323 TRS adapter

//////////////////////////////////////////////////////////////////////
// requests

enum
{
    sysex_request_device_id = 0x01,
    sysex_request_toggle_led = 0x02,
    sysex_request_get_flash = 0x03,
    sysex_request_set_flash = 0x04,
    sysex_request_bootloader = 0x05,
    sysex_request_probe = 0x06
};

//////////////////////////////////////////////////////////////////////
// responses

enum
{
    sysex_response_unused_01 = 0x01,
    sysex_response_device_id = 0x02,
    sysex_response_get_flash = 0x03,
    sysex_response_set_flash_ack = 0x04,
    sysex_response_unused_05 = 0x05,
    sysex_response_probe = 0x06
};

//////////////////////////////////////////////////////////////////////

typedef struct sysex_hdr
{
    uint8 sysex_start;           // 0xF0
    uint8 sysex_realtime;        // 0x7F (realtime) or 0x7E (non-realtime)
    uint8 sysex_device_index;    // get it from the identity request
    uint8 sysex_type;            // 0x06
    uint8 sysex_code;            // see enums above
} sysex_hdr_t;

//////////////////////////////////////////////////////////////////////

typedef struct sysex_identity_response
{
    uint8 manufacturer_id;
    uint16 family_code;
    uint16 model_number;
    uint32 version_number;
} sysex_identity_response_t;

//////////////////////////////////////////////////////////////////////

enum midi_packet_header_t
{
    midi_packet_start = 0x04,    // SysEx starts or continues with following three bytes
    midi_packet_end_1 = 0x05,    // 1 Single-byte System Common Message or SysEx ends with following single byte.
    midi_packet_end_2 = 0x06,    // SysEx ends with following two bytes.
    midi_packet_end_3 = 0x07,    // SysEx ends with following three bytes.
    midi_packet_cc = 0x0b,       // Change Control msg
};

//////////////////////////////////////////////////////////////////////

static uint8 device_id = 0;
static uint8 *midi_sysex_ptr;
static uint8 midi_sysex_remain = 0;
static uint8 recv_length = 0;
static uint8 recv_packet_offset = 0;

#define CONFIG_7BIT_LEN (((CONFIG_MAX_LEN * 8) + 6) / 7)

// probe reply: raw, filtered, held, output (uint16 each, little endian)
#define PROBE_VALUES 4
#define PROBE_7BIT_LEN (((PROBE_VALUES * 2 * 8) + 6) / 7)

//////////////////////////////////////////////////////////////////////
// expand some bytes into an array of 7 bit values

static void bytes_to_bits7(uint8 *src_data, uint8 offset, uint8 len, uint8 *dest)
{
    uint8 bits_available = 0;
    uint16 cur_src = 0;
    uint8 bits_remaining = len * 8;
    uint8 dest_index = 0;

    while(true) {

        if(bits_available < 7) {
            cur_src = (cur_src << 8) | src_data[offset++];
            bits_available += 8;
        }

        while(bits_available >= 7) {
            bits_available -= 7;
            dest[dest_index++] = (cur_src >> bits_available) & 0x7f;
            bits_remaining -= 7;
        }

        if(bits_remaining < 7) {
            dest[dest_index++] = (cur_src << (7 - bits_remaining)) & 0x7f;
            break;
        }
    }
}

//////////////////////////////////////////////////////////////////////
// convert some 7 bit values to bytes

static void bits7_to_bytes(uint8 *src_data, uint8 offset, uint8 len, uint8 *dest)
{
    uint8 bits_available = 0;
    uint16 cur_src = 0;
    uint8 dest_index = 0;

    while(dest_index < len) {

        if(bits_available < 8) {
            cur_src = (cur_src << 7) | src_data[offset++];
            bits_available += 7;
        }

        while(bits_available >= 8) {
            bits_available -= 8;
            dest[dest_index++] = (cur_src >> bits_available) & 0xff;
        }
    }
}

//////////////////////////////////////////////////////////////////////

static void *init_sysex_response(uint8 sysex_code)
{
    if(midi_sysex_remain != 0) {
        return NULL;
    }

    sysex_hdr_t *p = (sysex_hdr_t *)midi_send_buffer;
    p->sysex_start = 0xF0;
    p->sysex_realtime = 0x7E;
    p->sysex_device_index = device_id;
    p->sysex_type = 0x07;    // machine control response
    p->sysex_code = sysex_code;
    return (void *)(midi_send_buffer + sizeof(sysex_hdr_t));
}

//////////////////////////////////////////////////////////////////////
// send the next waiting packet(s) if there are any and the usb is ready

static void midi_flush_queue()
{
    if(usb_is_endpoint_idle(endpoint_2)) {

        uint32 *end = (uint32 *)(usb_endpoint_2_tx_buffer + USB_PACKET_SIZE);

        uint32 *dst = (uint32 *)usb_endpoint_2_tx_buffer;

        for(; dst < end && !QUEUE_IS_EMPTY(midi_queue); ++dst) {

            QUEUE_POP(midi_queue, *dst);
        }

        uint8 num_bytes = (uint8 *)dst - usb_endpoint_2_tx_buffer;

        if(num_bytes != 0) {

            usb_send(endpoint_2, num_bytes);
        }
    }
}

//////////////////////////////////////////////////////////////////////
// send as much midi sysex data as we can

static void midi_send_update()
{
    while(midi_sysex_remain != 0 && !QUEUE_IS_FULL(midi_queue)) {

        uint8 r = midi_sysex_remain;
        if(r > 3) {
            r = 3;
        }
        uint8 cmd = midi_packet_start;
        if(r < 3 || midi_sysex_remain <= 3) {
            cmd = midi_packet_end_1 + r - 1;
        }
        uint32 packet = 0;
        uint8 *dst = (uint8 *)&packet;
        *dst++ = cmd;
        for(uint8 i = 0; i < r; ++i) {
            *dst++ = *midi_sysex_ptr++;
        }
        QUEUE_PUSH(midi_queue, packet);
        midi_sysex_remain -= r;
    }
}

//////////////////////////////////////////////////////////////////////

static void midi_send_sysex(uint8 payload_length)
{
    uint8 total_length = sizeof(sysex_hdr_t) + payload_length + 1;    // +1 for 0xF7 terminator
    midi_send_buffer[total_length - 1] = 0xF7;
    midi_sysex_remain = total_length;
    midi_sysex_ptr = midi_send_buffer;
}

//////////////////////////////////////////////////////////////////////

bool midi_sysex_busy()
{
    return midi_sysex_remain != 0;
}

//////////////////////////////////////////////////////////////////////

static void handle_set_flash()
{
    uint8 *buf = init_sysex_response(sysex_response_set_flash_ack);
    if(buf == NULL) {
        return;
    }

    // unpack into a scratch copy and only adopt it if it's ours: a config for
    // another device type (or a newer format) must not land in pot_config
    bits7_to_bytes(midi_recv_buffer, 5, CONFIG_MAX_LEN, (uint8 *)&pot_config_rx);
    hexdump("WRITE Flash", (uint8 *)&pot_config_rx, CONFIG_MAX_LEN);

    *buf = 0x01;
    if(pot_config_rx.config_version != CONFIG_VERSION) {
        printf("Rejected config version %02x\n", pot_config_rx.config_version);
        *buf = 0x7f;    // refused (0xff would be illegal inside SysEx)
    } else {
        sanitise_config(&pot_config_rx);
        memcpy(&pot_config, &pot_config_rx, sizeof(pot_config_t));
        pot_config_changed();
        if(!save_config()) {
            puts("Error saving flash");
            *buf = 0x7f;    // refused (0xff would be illegal inside SysEx)
        }
    }
    midi_send_sysex(1);
}

//////////////////////////////////////////////////////////////////////

static void handle_probe()
{
    uint8 *buf = init_sysex_response(sysex_response_probe);
    if(buf == NULL) {
        return;
    }
    uint16 values[PROBE_VALUES];
    values[0] = pot_probe_raw();
    values[1] = pot_probe_filtered();
    values[2] = pot_probe_held();
    values[3] = pot_probe_output();
    bytes_to_bits7((uint8 *)values, 0, sizeof(values), buf);
    midi_send_sysex(PROBE_7BIT_LEN);
}

//////////////////////////////////////////////////////////////////////
// Handle a sysex midi message

static void handle_sysex_in()
{
    if(recv_length >= 6 &&                                 // header + code + terminator
       midi_recv_buffer[0] == 0xF0 &&                      // sysex status byte
       midi_recv_buffer[1] == 0x7E &&                      // non-realtime
       midi_recv_buffer[3] == 0x06 &&                      // machine control command
       midi_recv_buffer[recv_length - 1] == 0xF7)    // sysex terminator
    {
        hexdump("SYSEX", midi_recv_buffer, recv_length);

        switch(midi_recv_buffer[4]) {

        // identity request
        case sysex_request_device_id: {
            device_id = midi_recv_buffer[2];
            sysex_identity_response_t *response = init_sysex_response(sysex_response_device_id);
            if(response != NULL) {
                response->manufacturer_id = MIDI_MANUFACTURER_ID;
                response->family_code = MIDI_FAMILY_CODE;
                response->model_number = MIDI_MODEL_NUMBER;
                response->version_number = FIRMWARE_VERSION;
                midi_send_sysex(sizeof(sysex_identity_response_t));
            }
        } break;

        // flash the led
        case sysex_request_toggle_led: {
            led_flash();
        } break;

        // get config
        case sysex_request_get_flash: {
            hexdump("READ Flash", (uint8 *)&pot_config, sizeof(pot_config));
            uint8 *buf = init_sysex_response(sysex_response_get_flash);
            if(buf != NULL) {
                bytes_to_bits7((uint8 *)&pot_config, 0, sizeof(pot_config), buf);
                midi_send_sysex(CONFIG_7BIT_LEN);
            }
        } break;

        // set config
        case sysex_request_set_flash: {
            if(recv_length >= 5 + CONFIG_7BIT_LEN + 1) {
                handle_set_flash();
            }
        } break;

        case sysex_request_bootloader: {
            pot_led_stop();    // so goto_bootloader's flashes reach the LED
            goto_bootloader();
        } break;

        case sysex_request_probe: {
            handle_probe();
        } break;
        }
    }
    recv_length = 0;
}

//////////////////////////////////////////////////////////////////////

static void sysex_parse_add(uint8 length)
{
    if(length > (sizeof(midi_recv_buffer) - recv_length)) {
        recv_length = 0;
    } else {
        memcpy(midi_recv_buffer + recv_length, usb_endpoint_2_rx_buffer + recv_packet_offset + 1, length);
        recv_length += length;
    }
}

//////////////////////////////////////////////////////////////////////

static void process_midi_packet_in(uint8 length)
{
    hexdump("midi_in", usb_endpoint_2_rx_buffer, length);

    recv_packet_offset = 0;

    while(recv_packet_offset < length) {

        uint8 cmd = usb_endpoint_2_rx_buffer[recv_packet_offset];

        switch(cmd) {

        case midi_packet_cc:
            // a host echoing CCs back is harmless: nothing to track on a pot
            break;

        case midi_packet_start:
        case midi_packet_end_3:
            sysex_parse_add(3);
            break;

        case midi_packet_end_1:
            sysex_parse_add(1);
            break;

        case midi_packet_end_2:
            sysex_parse_add(2);
            break;

        default:
            recv_length = 0;
            recv_packet_offset = length;
            break;
        }
        recv_packet_offset += 4;
    }
    handle_sysex_in();
}

//////////////////////////////////////////////////////////////////////
// Send a control change
//
//  if is_extended
//      send 14 bit value as two midi packets (MSB on cc_msb, then LSB on cc_lsb)
//  else
//      send 7 bit value as a single midi packet

bool send_cc(uint8 channel, uint8 cc_msb, uint8 cc_lsb, uint16 value, bool is_extended)
{
    uint8 space_needed = is_extended ? 2 : 1;

    if(QUEUE_SPACE(midi_queue) < space_needed) {
        return false;
    }

    uint32 midi_packet;

#define _pkt ((uint8 *)&midi_packet)

    _pkt[0] = 0x0B;
    _pkt[1] = 0xB0 | channel;
    _pkt[2] = cc_msb;

    if(is_extended) {
        _pkt[3] = (value >> 7) & 0x7F;
        QUEUE_PUSH(midi_queue, midi_packet);
        _pkt[2] = cc_lsb;
    }

    _pkt[3] = value & 0x7f;
    QUEUE_PUSH(midi_queue, midi_packet);

#undef _pkt

    return true;
}

//////////////////////////////////////////////////////////////////////

void midi_init()
{
    QUEUE_INIT(midi_queue);
}

//////////////////////////////////////////////////////////////////////

void midi_usb_receive(uint8 len)
{
    process_midi_packet_in(len);
}

//////////////////////////////////////////////////////////////////////

void midi_update()
{
    midi_flush_queue();
    midi_send_update();
}
