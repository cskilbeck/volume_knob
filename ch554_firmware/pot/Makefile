PROJECT_NAME = midi_pot

COMMON = ../common/

# POT = the pcb/pot board (CH554E). DEVKIT = CH554G devkit with a 10k pot
# across 5V/GND and its wiper on P1.4, plus UART debug output.
DEVICE_TYPE ?= POT

# No encoder on this device
EXCLUDE_SRC = encoder.c

include $(COMMON)project.mk
