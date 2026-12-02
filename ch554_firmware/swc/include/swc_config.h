#pragma once

//////////////////////////////////////////////////////////////////////
// Build-time configuration. Values normally come from the Makefile
// (see swc/Makefile); these defaults apply if built some other way.
// All times in milliseconds (1 tick = 1ms).

#if DEVICE != DEVICE_SWC
#error swc project must be built with DEVICE_TYPE=SWC
#endif

#ifndef BOOTLOADER_HOLD_MS
#define BOOTLOADER_HOLD_MS 1000
#endif

#ifndef SWC_MARK_MS
#define SWC_MARK_MS 50
#endif

#ifndef SWC_SPACE_MS
#define SWC_SPACE_MS 50
#endif

#ifndef SWC_PRESS_MIN_MS
#define SWC_PRESS_MIN_MS 150
#endif

#ifndef SWC_HOLD_MAX_MS
#define SWC_HOLD_MAX_MS 5000
#endif

#ifndef SWC_QUEUE_MAX
#define SWC_QUEUE_MAX 8
#endif

#ifndef SWC_DEBOUNCE_MS
#define SWC_DEBOUNCE_MS 10
#endif

// how long the button must be continuously released to end the power-up hold
#define BOOT_RELEASE_MS 50

//////////////////////////////////////////////////////////////////////

// (#error rather than STATIC_ASSERT: SDCC only warns on a failed _Static_assert)

#if BOOTLOADER_HOLD_MS < 1000 || BOOTLOADER_HOLD_MS > 60000
#error BOOTLOADER_HOLD_MS out of range (1000..60000)
#endif

#if SWC_MARK_MS < 20 || SWC_MARK_MS > 5000
#error SWC_MARK_MS out of range (20..5000)
#endif

#if SWC_SPACE_MS < 20 || SWC_SPACE_MS > 5000
#error SWC_SPACE_MS out of range (20..5000)
#endif

#if SWC_PRESS_MIN_MS < 20 || SWC_PRESS_MIN_MS > 5000
#error SWC_PRESS_MIN_MS out of range (20..5000)
#endif

#if SWC_HOLD_MAX_MS != 0 && (SWC_HOLD_MAX_MS < SWC_PRESS_MIN_MS || SWC_HOLD_MAX_MS > 60000)
#error SWC_HOLD_MAX_MS must be 0 (no limit) or SWC_PRESS_MIN_MS..60000
#endif

#if SWC_QUEUE_MAX < 1 || SWC_QUEUE_MAX > 100
#error SWC_QUEUE_MAX out of range (1..100)
#endif

#if SWC_DEBOUNCE_MS < 2 || SWC_DEBOUNCE_MS > 100
#error SWC_DEBOUNCE_MS out of range (2..100)
#endif
