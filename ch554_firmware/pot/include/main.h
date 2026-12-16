//////////////////////////////////////////////////////////////////////

#pragma once

#pragma disable_warning 110
#pragma disable_warning 154

#include "vs_lint.h"

//////////////////////////////////////////////////////////////////////

#if !defined(DEVICE)
#error Please define DEVICE

// for the VSCode section dimming thing
#define DEVICE DEVICE_POT
#endif

//////////////////////////////////////////////////////////////////////

#define TICK_FREQ 1000

#define UART0_BAUD 115200

#define BOOTLOADER_FLASH_LED_COUNT 30
#define BOOTLOADER_FLASH_LED_SPEED 40

#define BOOT_FLASH_LED_COUNT 10
#define BOOT_FLASH_LED_SPEED 20

//////////////////////////////////////////////////////////////////////

// full speed (12Mb) - the SysEx config transfer needs 64 byte packets
#define USB_FULL_SPEED 1
#define USB_PACKET_SIZE 64

//////////////////////////////////////////////////////////////////////

#define FIRMWARE_CURRENT_VERSION 0x010000

#define FIRMWARE_VERSION ((FIRMWARE_CURRENT_VERSION << 8) | DEVICE)

//////////////////////////////////////////////////////////////////////

#include "common.h"
#include "midi_transport.h"
#include "pot_config.h"
#include "pot.h"
#include "xdata_extra.h"
