#pragma once

#pragma disable_warning 110
#pragma disable_warning 154

//////////////////////////////////////////////////////////////////////

#if !defined(FREQ_SYS)
#define FREQ_SYS 6000000
#endif

//////////////////////////////////////////////////////////////////////

// common headers reference this even though USB isn't used here
#define USB_PACKET_SIZE 64

#define FIRMWARE_CURRENT_VERSION 0x01000000lu

#define FIRMWARE_VERSION (FIRMWARE_CURRENT_VERSION | DEVICE)

#include "device.h"
#include "common.h"
#include "swc_config.h"
#include "swc.h"
