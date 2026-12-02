PROJECT_NAME = swc_knob

COMMON = ../common/

# Only one hardware variant for this project
DEVICE_TYPE ?= SWC

# 6MHz (the CH554 reset default) keeps current down; nothing here needs more
FREQ_SYS = 6000000

# No USB at runtime: P3.6/P3.7 drive the ladder MOSFETs
EXCLUDE_SRC = usb_drv.c xdata.c flash.c

#####################################################################
# Tunables - override on the command line, e.g. make SWC_MARK_MS=250
# All times in milliseconds.

# Hold the button for this long at power-up to enter the bootloader
BOOTLOADER_HOLD_MS ?= 1000

# Per encoder detent: output on (mark) then off (space)
SWC_MARK_MS ?= 50
SWC_SPACE_MS ?= 50

# Button: output held while pressed, at least PRESS_MIN, at most HOLD_MAX (0 = no limit)
SWC_PRESS_MIN_MS ?= 150
SWC_HOLD_MAX_MS ?= 5000

# Max detents queued ahead of the output (fast spins are truncated to this)
SWC_QUEUE_MAX ?= 8

# Button must read the same for this long before a press/release counts
SWC_DEBOUNCE_MS ?= 10

EXTRA_DEFS = -DNO_USB \
             -DSWC_DEBOUNCE_MS=$(SWC_DEBOUNCE_MS) \
             -DBOOTLOADER_HOLD_MS=$(BOOTLOADER_HOLD_MS) \
             -DSWC_MARK_MS=$(SWC_MARK_MS) \
             -DSWC_SPACE_MS=$(SWC_SPACE_MS) \
             -DSWC_PRESS_MIN_MS=$(SWC_PRESS_MIN_MS) \
             -DSWC_HOLD_MAX_MS=$(SWC_HOLD_MAX_MS) \
             -DSWC_QUEUE_MAX=$(SWC_QUEUE_MAX)

include $(COMMON)project.mk
