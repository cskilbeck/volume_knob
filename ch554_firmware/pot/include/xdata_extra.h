// DO NOT PUT #pragma once in here!

#if !defined(XDATA)
#define XDATA extern __xdata
#endif

XDATA uint8 midi_send_buffer[48];
XDATA uint8 midi_recv_buffer[48];
XDATA midi_queue_t midi_queue;
XDATA pot_config_t pot_config;
XDATA pot_config_t pot_config_rx;    // SysEx set_flash lands here and is checked before use

#undef XDATA
