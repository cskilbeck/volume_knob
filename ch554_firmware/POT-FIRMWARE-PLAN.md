# Tiny MIDI Pot firmware plan

**Date:** 2026-12-08 (decisions agreed the same day, §7)
**Hardware:** `pcb/pot` (CH554E, RK097 B10K across VUSB/GND, wiper on P1.4/AIN1,
LED sinks on P1.5 via 680R from VUSB, bootloader pad PGM = D+ via 10k to 3V3)
**Configurator:** `web_config/web_unified_config`, served at midiknob.com alongside the
encoder knob

---

## 1. Shape of the thing

The pot knob is **its own device type** to the configurator, not a variant of the encoder
knob. The registry machinery for that already exists and was built for exactly this
(`DEVICE_TYPES` in `Midi.js`, `MIDI_COMPONENTS` dispatch in `DeviceList.vue`), and the
TRS MIDI adapter already went down this road.

| | Encoder knob | TRS adapter | **Pot knob** |
|---|---|---|---|
| MIDI model number | `0x3322` | `0x3323` | **`0x3324`** |
| config device-type nibble | `0x0` | `0x1` | **`0x2`** |
| config length | 26 | 32 | **26** (CH554 flash slot limit) |
| SysEx `0x05` bootloader | yes | no | **yes** (already in the knob code) |
| SysEx `0x06` probe | no | raw ADC readings | **raw ADC reading** (same command) |
| panel component | `MidiDevice` | `MidiAdapterDevice` | **`MidiPotDevice`** |
| USB product string | "Tiny Midi Knob" | | **"Tiny MIDI Pot"** |

Same VID/PID (16D0:1317), manufacturer `0x36` and family `0x5544`. The model number in the
identity reply is what tells them apart.

**Why not reuse the encoder knob's config:** almost none of its 26 bytes mean anything for a
pot (relative mode, delta, acceleration, button values, the current value that an encoder
has to remember). The adapter's **expression-pedal mode** is the real match: a pot,
calibrated input window, output range, deadzones, curve, invert, 14-bit, jitter filter,
smoothing. The pot borrows that design, and its value-mapping code (§3.2), with three
changes the user asked for:

- **Dead zone as a travel window.** It's a start % and end % of travel (default 0..100),
  rather than the adapter's "percent dead at each end".
- **CC range.** It's a minimum and maximum output value (default 0..127).
- **LED behaviour is one choice of four.** Off, flash on change, flash at limit, or
  brightness tracks value.

## 2. Config (`pot_config_t`, 26 bytes, version byte `0x21`)

```
off  type    field           default  notes
 0   uint8   config_version  0x21     (devtype 0x2 << 4) | format 0x1
 1   uint8   channel         0        0..15
 2   uint8   cc_msb          7        CC number (MSB when 14-bit)
 3   uint8   cc_lsb          39       LSB controller (msb + 32 by convention)
 4   uint16  flags           0        see below
 6   uint16  in_min          0        calibrated raw reading at the low end
 8   uint16  in_max          4080     ...and the high end (oversampled 12-bit scale)
10   uint16  out_min         0        CC range, always stored 14-bit (see below)
12   uint16  out_max         16383
14   uint8   travel_lo       0        extra dead zone: live travel starts at this %...
15   uint8   travel_hi       100      ...and ends at this %
16   uint8   jitter_filter   24       hysteresis, raw counts (~1.5 LSB of the 8-bit ADC)
17   uint8   smoothing       2        IIR shift, 0 = none
18   uint8   led_mode        2        0 off, 1 flash on change, 2 flash at limit,
                                      3 brightness tracks value
19   uint8   led_brightness  100      0..100, scales all modes
20   uint8   pad[6]                   append-only from here
```

Flags:

```
0x0002  PF_INVERT           reverse direction of travel
0x0004  PF_14BIT            send MSB + LSB rather than MSB alone
0x0080  PF_LOG_CURVE        cube the response (audio-taper feel)
0x0100  PF_SEND_ON_CONNECT  send the current position once after USB enumeration
0x0200  PF_LED_INVERT       LED normally on
```

`PF_INVERT`, `PF_14BIT` and `PF_LOG_CURVE` keep the adapter's bit values, so the
configurator's curve drawing and toggles can be shared.

- **`PF_SEND_ON_CONNECT` is off by default.** Nothing is sent until the knob first moves,
  so plugging in never makes a DAW parameter jump. Users who want the host to know the
  position straight away can turn it on.
- **Built-in end margin vs the user's dead zone:**
  - **Built-in margin.** The firmware always shrinks the calibrated window `in_min..in_max`
    by a fixed `END_MARGIN` (start with 2% of the span at each end, tune at bring-up). That
    makes both ends of the CC range reliably reachable on every pot, calibrated or not, and
    is not a setting.
  - **Travel window.** `travel_lo..travel_hi` is the user's **extra** dead zone, as a
    percentage of the travel that is left. The default 0..100 means none.
  - **Window rules.** Any window is allowed (e.g. 50..100 to use only the top half), as
    long as at least 10% stays live. The firmware enforces that by clamping, never trusting
    the host. That's a deliberate difference from the adapter, which caps each end at 45%.
- **CC range storage.** `out_min..out_max` are always 14-bit, so switching `PF_14BIT` never
  changes their meaning.
  - **Unit conversion in the UI.** In 7-bit mode the UI shows 0..127 and stores
    `v7 * 129` (0 → 0, 127 → 16383, and `>> 7` gives back exactly v7 for every value). In
    14-bit mode it shows and stores 0..16383 directly.
  - **Reversed range.** `out_min > out_max` is allowed and reverses the output, the same as
    the adapter.
- **"At limit"** means the output has just arrived at `out_min` or `out_max`. The LED
  flashes once on arrival, not continuously while it sits there.
- **Defaults need no calibration.** The pot is ratiometric (track across VUSB, ADC referenced
  to VCC = VUSB), so the full travel spans roughly the full ADC range on every unit.
  Calibrating just narrows `in_min..in_max` to a particular pot.
- **Append-only, like the other two.** The version byte read from the device is the byte
  written back, so a newer configurator never wipes an older unit's settings. This is the
  same rule as the adapter.

## 3. Firmware

### 3.1 Structure

Add a new project `ch554_firmware/pot/` (`PROJECT_NAME = midi_pot`) beside `midi/`, `hid/`
and `swc/`, sharing `common/`.

- **`device.h`:** add `DEVICE_POT 5`. In `gpio_drv.h`, `LED_PORT PORT1`, `LED_PIN 5`,
  `LED_ON 0`. Add `POT_ADC_CHAN 1` (AIN1 = P1.4). There's no encoder or button, so guard the
  `ROTA/ROTB/BTN` SBITs.
- **`pot/src/main.c`:** the midi main loop minus the encoder, button and boot-button check.
  The bootloader is reached via the PGM pad or SysEx `0x05`.
- **`pot/src/midi_transport.c`:** SysEx parse/reply, 7-bit packing, the queue, identity,
  get/set flash, bootloader, `send_cc`. **This is copied from `midi/src/midi.c`, not
  extracted.** Extracting it means changing and re-verifying shipped encoder-knob firmware,
  which isn't worth it under time pressure. Add a note in both files and consolidate later
  (§6).
  - Adds `0x06` probe, which returns the current raw and filtered reading.
  - Drops incoming-CC tracking. A pot can't be moved by the host.
- **`pot/src/pot.c`:** ADC, the value pipeline (§3.2) and the LED modes (§3.3).
- **`pot/src/pot_config.c`:** defaults, load and save, plus range clamping of every field
  after load (a config is never trusted). It reuses `flash.c` as-is, since 26 bytes is the
  same slot size.

Code space isn't a concern: the encoder MIDI build is 8.0KB of the 14KB.

### 3.2 Value pipeline

```
ADC (8-bit, VCC ref)  ->  16x oversample (sum = 12-bit scale)  ->  IIR smoothing
   ->  hysteresis vs last accepted raw (jitter_filter)
   ->  window: in_min..in_max, shrunk by END_MARGIN, then cut to travel_lo..travel_hi %
   ->  clamp, rescale to out_min..out_max, optional cube curve, invert LAST
   ->  quantise to 7-bit (>>7) or keep 14-bit
   ->  send CC only if the TRANSMITTED value changed, at most one per 5 ms
```

- **ADC setup.** `ADC_CFG = bADC_EN | bADC_CLK` (fast clock, about 4µs per conversion) and
  `ADC_CHAN = 01` (AIN1). P1.4 is a high-impedance input: `P1_MOD_OC` and `P1_DIR_PU` bits
  cleared.
  - **This must happen before anything else touches P1.4.** It's the only thing protecting
    the pin, since there's no series resistor on this revision.
- **Sampling.** Take 16 conversions per 1kHz tick, about 64µs of the 1ms. Polled, not
  interrupt-driven.
- **`map_value()` is ported from `midi_adapter/firmware/src/pedal.c`.** It's integer-only,
  and the adapter has already debugged the window and curve logic. Only the window
  calculation changes, from per-end dead percentages to a start/end percentage. On the 8051
  it needs `int32` in a couple of places, which is slow but fine at 1kHz. An 8-bit input
  means the cube can use a smaller fixed-point scale.
- **Hysteresis is what makes 7-bit output steady.** 256 ADC steps for 128 CC steps leaves
  little margin. Only accept a new raw reading if it has moved by `jitter_filter` from the
  last accepted one.
- **Narrow windows.** A small travel window or a narrow CC range just means fewer distinct
  output values over the travel. Nothing special is needed.
- **About 14-bit mode.** Effective resolution is about 9–10 bits after oversampling, so
  14-bit output will step by roughly 16–32 LSB. It's still smoother than 7-bit, which is
  why it's offered, but the UI should not promise 16384 distinct steps.
- **`PF_SEND_ON_CONNECT`.** After `usb_wait_for_connection()` and the settle delay, if set,
  send the current mapped value once. Either way, record it as "last sent", so a knob at
  rest doesn't send anything spontaneously.

### 3.3 LED (`led_mode`)

- **0 off:** LED stays at its off level (on, if `PF_LED_INVERT`).
- **1 flash on change:** `led_flash()` on each transmitted change, rate-limited to one flash
  per 100ms so a sweep doesn't read as a strobe.
- **2 flash at limit:** `led_flash()` once when the output arrives at either end of the CC
  range.
- **3 brightness tracks value:** the output value's position within the CC range drives
  `led_brightness` through the existing gamma table and software PWM in `led.c`.

`led_brightness` scales every mode. The boot flash pattern stays as on the encoder knob.

### 3.4 Develop on the devkit first

`DEVICE_DEVKIT` (CH554G) leaves P1.4 free. Put a 10k pot across 5V/GND with the wiper on
P1.4, and UART debug output works there. The whole pipeline and the configurator can be
finished before the boards arrive.

## 4. Configurator

1. **`Midi.js`:** registry entry `{ label: "Tiny MIDI Pot", component: "MidiPotDevice",
   device_type: 0x2, model: [0x24, 0x33], config_len: 26, config_map, default_config,
   flags, min_format: 1, max_format: 1, can_flash: true }`.
   - Put the config map below the knob's and adapter's tables. There's a temporal dead zone
     note in the file about this.
   - `probe_device()` / `on_probe` are already generic.
2. **`site.js`:**
   - Add `'MidiPotDevice'` to `midi_components` for `midiknob` and `all`.
   - Update both blurbs.
   - `demos: ['midi', 'pot']` on midiknob.
3. **`dummy_midi.js`:** a demo pot device. It needs a probe that answers with a slow sine,
   so the panel and calibration can be built with no hardware.
4. **`MidiPotDevice.vue`.** The panel holds:
   - **MIDI:** channel and CC number (`CCDropDown`), 14-bit toggle.
   - **CC range:** min..max (`RangePair`). It shows 0..127 in 7-bit mode and 0..16383 in
     14-bit mode, with conversion as in §2.
   - **Travel:** extra dead zone as start %..end % (`RangePair`, default 0..100), with the
     10% minimum live travel enforced in the control as well as the firmware.
   - **Response:** linear / audio-taper curve with the drawn curve, invert.
   - **LED:** mode (off / flash on change / flash at limit / brightness tracks value),
     brightness, invert.
   - **Behaviour:** "Send position when plugged in" (off by default).
   - **Advanced:** jitter filter, smoothing.
   - **Live position bar** from the probe, showing the raw reading, the travel window and
     the output value.
   - **Optional calibration:** sweep end to end, record min and max into
     `in_min`/`in_max`. Plus a reset-to-defaults.
   - **Firmware update button.**

   The curve picker and calibration can be adapted from the expression section of
   `MidiAdapterDevice.vue`.
5. **Later:** pull the shared pieces (curve picker, calibration) out of
   `MidiAdapterDevice.vue` into a component used by both panels. The adapter is shipped, so
   that refactor gets its own verification pass (§6).

The encoder knob's panel, map and defaults are untouched throughout.

## 5. Bring-up checklist (when the JLC boards arrive)

1. Bridge PGM and 3V3, plug in, and flash. A blank chip will be in the bootloader anyway.
2. Check the raw probe at both ends of travel. Expect about 0 and about 4080; record the
   actual values across several units, and set `END_MARGIN` from them.
3. Check direction: pin 1 is GND, so clockwise should increase the value. If not, invert in
   firmware (in the pipeline, not the `PF_INVERT` default, so the user's invert option keeps
   meaning "reverse from normal").
4. Check the noise floor with the knob still, and tune the default `jitter_filter`. There
   must be no CC chatter at rest at any position, including on a noisy laptop USB port.
5. Plug in through a hub and through a phone charger: the value must not move.
6. Test SysEx `0x05` re-enters the bootloader, and the configurator's firmware-update path
   works.
7. With `PF_SEND_ON_CONNECT` off, plugging in sends nothing. With it on, it sends exactly one
   value.

## 6. Later / not now

- Consolidate `midi_transport.c` with the encoder knob's `midi.c` (needs a regression pass on
  shipped knob hardware).
- Extract the shared curve/calibration UI from the adapter panel.
- Next PCB revision: 1k series resistor on the wiper.
- Product instructions page (`instructions/content`).

## 7. Decisions (agreed 2026-12-08)

1. **Product name / USB product string:** "Tiny MIDI Pot".
2. **Send position on plug-in:** a configurator option, default **off**.
3. **LED:** a configurator option: off / flash on change / flash at limit / brightness tracks
   value. Default **flash at limit**, matching the encoder knob's default.
4. **Model `0x3324`, config devtype `0x2`:** agreed.
5. **Extra dead zone:** a travel window in % (default 0..100), on top of a fixed built-in end
   margin.
6. **CC range:** min..max (default 0..127, or the 14-bit equivalent).
