# swc_knob - resistive steering-wheel-control knob

Firmware for the 12V-powered CH554E board in `pcb/resistive`. The knob drives a
single SWC wire through two MOSFETs, for learning SWC interfaces (PAC SWI-RC /
SWI-CP2) and Android head-unit KEY1/KEY2 inputs.

| Knob action | MOSFETs on | SWC wire sees |
|---|---|---|
| idle | none | open |
| clockwise detent | A (P3.6) | 1k5 (R10) |
| counter-clockwise detent | B (P3.7) | 1k (R9) |
| press | A + B | 600R |

Pins (CH554E): P1.4 LED (active low), P1.5 button, P1.6/P1.7 encoder B/A,
P3.6/P3.7 MOSFET gates A/B. USB is not used at runtime. The J1 pads are
only for flashing via the CH554 bootloader.

## Build

```
cd swc
make                 # -> bin/SWC/swc_knob_SWC.bin
make flash           # wchisp flash
```

Runs at 6MHz. Tunables (milliseconds), override on the command line, e.g.
`make SWC_MARK_MS=250 SWC_SPACE_MS=150`:

| Variable | Default | Meaning |
|---|---|---|
| `BOOTLOADER_HOLD_MS` | 1000 | hold the button this long at power-up to enter the bootloader |
| `SWC_MARK_MS` | 50 | output on-time per detent |
| `SWC_SPACE_MS` | 50 | output off-time after each pulse/press |
| `SWC_PRESS_MIN_MS` | 150 | minimum press output, even for a quick tap |
| `SWC_HOLD_MAX_MS` | 5000 | press output is released after this even if still held (0 = no limit) |
| `SWC_QUEUE_MAX` | 8 | max detents queued; faster spinning is dropped |
| `SWC_DEBOUNCE_MS` | 10 | button must read the same this long before a press/release counts |

Out-of-range values stop the build (see `include/swc_config.h`).

## Behaviour

- Each detent queues one mark/space pulse. Reversing direction discards the
  queue for the old direction.
- Pressing the button discards queued detents, cuts a pulse in progress short
  (via a space, so the interface sees a release), then holds PRESS for as long
  as the button is down. Turning while pressed is ignored.
- PRESS is set in a single write to P3, so the wire goes straight from open to
  600R without passing through 1k or 1k5.
- P3.6/P3.7 are driven low in `__sdcc_external_startup()`, before RAM init, so
  the reset-default weak pull-ups can't switch the MOSFETs on.
- The watchdog (~2.8s at 6MHz) resets the chip if the main loop hangs, which
  releases the MOSFETs.
- The LED flashes on every output pulse; it blinks slowly while the button is
  held at power-up, then flashes rapidly just before jumping to the bootloader.

## Bootloader

Hold the button while applying power (from J1 or 12V) for `BOOTLOADER_HOLD_MS`.
Releasing earlier starts normally and the press is ignored. Leave the WCHISPTool
boot pin at the default (P3.6).

## To confirm on the first prototype

- Rotation sense: if clockwise sends 1k (LEFT), swap `ROTATE_CW`/`ROTATE_CCW`
  for `DEVICE_SWC` in `common/include/encoder.h`.
- Scope the SWC pin with ~2k2 pull-up to 5V: three levels, timings, no glitch at
  power-up, queue cap, reversal, press during rotation.
