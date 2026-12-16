<script setup>

//////////////////////////////////////////////////////////////////////
// Tiny MIDI Pot — ch554_firmware/pot, model 0x3324, device type 0x2.
//
// A panel pot sends one CC (7- or 14-bit) as it is turned. Everything here
// maps onto pot_config_t in the firmware's pot_config.h; see
// POT-FIRMWARE-PLAN.md for what each field does on the device.
//
// Layout and conventions follow MidiAdapterDevice.vue, the other "pot becomes
// a CC" device: same header, same bordered panels, the same 7/14-bit display
// domain (OUT_SCALE 129), and the same response curve picker. The pipeline is
// mirrored in ../midi/pot_map.js, which draws the live preview.

import { ref, computed, onMounted, onUnmounted } from 'vue';

import midi, { POT_LED_MODE } from '../midi/Midi.js'
import { POT_RAW_MAX, POT_FLAGS, POT_MIN_LIVE_PERCENT, POT_MIN_CAL_SPAN,
         POT_MAX_SMOOTHING, pot_window, pot_map, pot_tx } from '../midi/pot_map.js'
import CC from '../midi/CC.js'
import CCDropDown from './CCDropDown.vue'
import Modal from './Modal.vue'
import RangePair from './RangePair.vue'
import ValueSlider from './ValueSlider.vue'

//////////////////////////////////////////////////////////////////////

const props = defineProps({
    device: {
        type: Object,
        required: true
    }
});

//////////////////////////////////////////////////////////////////////
// User's label for this pot, as the other panels do it.

function cookie_name() {
    const d = props.device;
    return d.serial ? `midi_pot_${d.serial}_label` : `${d.name}_label`;
}

let device_label = ref(localStorage.getItem(cookie_name()) || "Unnamed");

function save_name() {
    if (device_label.value.length == 0) {
        device_label.value = "Unnamed";
    }
    localStorage.setItem(cookie_name(), device_label.value);
}

//////////////////////////////////////////////////////////////////////
// config, as edited

const loaded = ref(false);
const saving = ref(false);
const store_failed = ref(false);

const channel = ref(0);
const cc_msb = ref(7);
const cc_lsb = ref(39);
const extended = ref(false);

// DISPLAY domain: 0..127, or 0..16383 with Extended CC.
const out_min = ref(0);
const out_max = ref(127);

const travel_lo = ref(0);
const travel_hi = ref(100);

const in_min = ref(0);
const in_max = ref(POT_RAW_MAX);

const log_curve = ref(false);
const invert = ref(false);
const send_on_connect = ref(false);

const led_mode = ref(POT_LED_MODE.flash_at_limit);
const led_brightness = ref(100);
const led_invert = ref(false);

const jitter_filter = ref(24);
const smoothing = ref(2);

//////////////////////////////////////////////////////////////////////
// 7-bit vs 14-bit. Identical to the adapter: the device stores the 14-bit
// domain and derives 7-bit with >> 7; 129 rather than 128 because
// 16383 = 127 * 129, which keeps full scale exact both ways.

const OUT_SCALE = 129;

const out_domain_max = computed(() => extended.value ? 16383 : 127);

function to_display(v14) {
    return extended.value ? v14 : Math.round(v14 / OUT_SCALE);
}

function to_config(vdisp) {
    return extended.value ? vdisp : vdisp * OUT_SCALE;
}

function normalise_out_range() {
    const m = out_domain_max.value;
    const lo = Math.max(0, Math.min(m - 1, Math.round(out_min.value) || 0));
    const hi = Math.max(lo + 1, Math.min(m, Math.round(out_max.value) || 0));
    out_min.value = lo;
    out_max.value = hi;
}

// Reads the event, not `extended`: see the same handler in the adapter panel.
function extended_changed(event) {
    const was = !event.target.checked;
    const conv = (v) => was ? Math.round(v / OUT_SCALE) : v * OUT_SCALE;
    out_min.value = conv(out_min.value);
    out_max.value = conv(out_max.value);
    normalise_out_range();

    if (!event.target.checked) return;
    const cc = CC.CCs[cc_msb.value];
    if (CC.is_MSB(cc)) {
        cc_lsb.value = cc.alt;
    }
}

//////////////////////////////////////////////////////////////////////
// The config these controls describe, in the device's own terms. Drives the
// store, the unsaved-changes nag and the live preview, so all three agree.

function ui_flags(base) {
    let f = base ?? 0;
    const set = (mask, on) => { f = on ? (f | mask) : (f & ~mask); };
    set(POT_FLAGS.pf_14bit, extended.value);
    set(POT_FLAGS.pf_invert, invert.value);
    set(POT_FLAGS.pf_log_curve, log_curve.value);
    set(POT_FLAGS.pf_send_on_connect, send_on_connect.value);
    set(POT_FLAGS.pf_led_invert, led_invert.value);
    return f;
}

const ui_config = computed(() => ({
    channel: Math.max(0, Math.min(15, channel.value | 0)),
    cc_msb: cc_msb.value,
    cc_lsb: cc_lsb.value,
    flags: ui_flags(props.device.config.flags),
    in_min: in_min.value,
    in_max: in_max.value,
    out_min: to_config(out_min.value),
    out_max: to_config(out_max.value),
    travel_lo: travel_lo.value,
    travel_hi: travel_hi.value,
    jitter_filter: jitter_filter.value,
    smoothing: smoothing.value,
    led_mode: led_mode.value,
    led_brightness: led_brightness.value,
}));

const config_changed = computed(() => {
    if (!loaded.value) return false;
    const c = props.device.config;
    const u = ui_config.value;
    return Object.keys(u).some(k => u[k] !== c[k]);
});

function pull_from_device() {
    const c = props.device.config;
    const f = c.flags ?? 0;

    channel.value = c.channel ?? 0;
    cc_msb.value = c.cc_msb ?? 7;
    cc_lsb.value = c.cc_lsb ?? 39;
    extended.value = !!(f & POT_FLAGS.pf_14bit);
    invert.value = !!(f & POT_FLAGS.pf_invert);
    log_curve.value = !!(f & POT_FLAGS.pf_log_curve);
    send_on_connect.value = !!(f & POT_FLAGS.pf_send_on_connect);
    led_invert.value = !!(f & POT_FLAGS.pf_led_invert);

    // After `extended`, which to_display() keys off.
    out_min.value = to_display(c.out_min ?? 0);
    out_max.value = to_display(c.out_max ?? 16383);
    normalise_out_range();

    in_min.value = c.in_min ?? 0;
    in_max.value = c.in_max ?? POT_RAW_MAX;
    travel_lo.value = c.travel_lo ?? 0;
    travel_hi.value = c.travel_hi ?? 100;
    jitter_filter.value = c.jitter_filter ?? 24;
    smoothing.value = Math.min(POT_MAX_SMOOTHING, c.smoothing ?? 2);
    led_mode.value = c.led_mode ?? POT_LED_MODE.flash_at_limit;
    led_brightness.value = c.led_brightness ?? 100;

    loaded.value = true;
}

function store_config() {
    // config_version is deliberately left as the device reported it: the
    // firmware refuses any other value. See pot_config_map in Midi.js.
    Object.assign(props.device.config, ui_config.value);
    saving.value = true;
    store_failed.value = false;
    midi.write_flash(props.device.device_index);
}

function on_config_saved(_device, ok) {
    saving.value = false;
    store_failed.value = ok === false;
}

function read_from_device() {
    midi.read_flash(props.device.device_index);
}

//////////////////////////////////////////////////////////////////////
// Response curve. Drawn from the same flags the firmware uses, invert
// included, so the picture is the actual transfer function.

const CURVE_W = 68;
const CURVE_H = 38;

const curve_path = computed(() => {
    const N = 24;
    const pts = [];
    for (let i = 0; i <= N; i++) {
        const x = i / N;
        let y = log_curve.value ? x * x * x : x;
        if (invert.value) y = 1 - y;
        pts.push(`${(x * CURVE_W).toFixed(1)},${(CURVE_H - y * CURVE_H).toFixed(1)}`);
    }
    return 'M' + pts.join(' L');
});

const curve_hint = computed(() => log_curve.value
    ? 'Log response: the output moves slowly at the start of the travel and quickly at the end, so the pot feels like an audio-taper one. Halfway sends about an eighth of the range. Usually what you want for volume.'
    : 'Linear response: the output tracks the knob position in equal steps. Halfway sends half the range.');

const invert_hint = computed(() => invert.value
    ? 'Inverted: turning clockwise moves the output from the High value towards the Low value.'
    : 'Not inverted: turning clockwise moves the output from the Low value towards the High value.');

const send_on_connect_hint = computed(() => send_on_connect.value
    ? 'On: the knob\'s position is sent as soon as it is plugged in, so the host picks it up straight away. A parameter it controls may jump.'
    : 'Off: nothing is sent until the knob is turned, so plugging in never moves anything in your DAW.');

//////////////////////////////////////////////////////////////////////
// LED

const LED_MODES = [
    { value: POT_LED_MODE.off, label: 'Off',
      hint: 'The LED stays dark (or lit, if inverted).' },
    { value: POT_LED_MODE.flash_on_change, label: 'Flash when turned',
      hint: 'A short flash as the value changes, at most ten a second.' },
    { value: POT_LED_MODE.flash_at_limit, label: 'Flash at the ends',
      hint: 'Flashes once when the knob reaches either end of the range.' },
    { value: POT_LED_MODE.track_value, label: 'Brightness follows value',
      hint: 'The LED gets brighter as the value rises.' },
];

const led_hint = computed(
    () => LED_MODES.find(m => m.value === led_mode.value)?.hint ?? '');

//////////////////////////////////////////////////////////////////////
// Travel window ("dead zone"), in percent of the calibrated travel. The firmware
// keeps at least POT_MIN_LIVE_PERCENT live, and so does RangePair's min-span.

const travel_live = computed(() => travel_hi.value - travel_lo.value);

//////////////////////////////////////////////////////////////////////
// Live position, polled with the probe command. Four uint16s: raw, filtered,
// after hysteresis (what the mapping sees), and the device's own output in the
// 14-bit domain.

const PROBE_MS = 100;

const live = ref(null);
let probe_timer = null;

function on_probe(raw) {
    if (raw.length < 8) return;
    const v = (i) => raw[i * 2] | (raw[i * 2 + 1] << 8);
    live.value = { raw: v(0), filtered: v(1), held: v(2), out: v(3) };

    if (calibrating.value && cal.value) {
        const f = v(1);
        cal.value.now = f;
        if (f < cal.value.min) cal.value.min = f;
        if (f > cal.value.max) cal.value.max = f;
    }
}

function poll() {
    if (!props.device.active) {
        live.value = null;
        if (calibrating.value) cancel_calibration();
        return;
    }
    if (collapsed.value && !calibrating.value) return;
    midi.probe_device(props.device.device_index);
}

const pct = (raw) => Math.max(0, Math.min(100, raw * 100 / POT_RAW_MAX));

// Where the live window sits on the bar, from the settings as edited.
const window_marks = computed(() => {
    const w = pot_window(ui_config.value);
    return { lo: pct(w.lo), hi: pct(w.lo + w.span) };
});

// What the device sends now, and what it would send with these settings once
// stored. In the display domain, so they read like the range controls.
const live_sending = computed(() => {
    if (!live.value) return null;
    return pot_tx(live.value.out, props.device.config);
});

const live_preview = computed(() => {
    if (!live.value) return null;
    const c = ui_config.value;
    return pot_tx(pot_map(live.value.held, c), c);
});

//////////////////////////////////////////////////////////////////////
// Calibration: sweep end to end, keep the extremes. RK097s mostly reach both
// rails anyway, so this is for the odd pot that doesn't, or one wired across
// less than the full supply.

const calibrating = ref(false);
const cal = ref(null);

const cal_span = computed(() => cal.value ? Math.max(0, cal.value.max - cal.value.min) : 0);
const cal_enough = computed(() => cal_span.value >= POT_MIN_CAL_SPAN);

function start_calibration() {
    cal.value = { now: 0, min: 65535, max: 0 };
    calibrating.value = true;
}

function accept_calibration() {
    in_min.value = cal.value.min;
    in_max.value = cal.value.max;
    calibrating.value = false;
    cal.value = null;
}

function cancel_calibration() {
    calibrating.value = false;
    cal.value = null;
}

function reset_calibration() {
    in_min.value = 0;
    in_max.value = POT_RAW_MAX;
}

const is_default_cal = computed(() => in_min.value === 0 && in_max.value === POT_RAW_MAX);

//////////////////////////////////////////////////////////////////////
// Firmware update. Same CH554 SysEx route into the bootloader as the knob.

// TODO: a pot-specific page once one exists; the knob's instructions apply.
const FIRMWARE_HELP_URL = 'https://skilbeck.com/tiny-usb-midi-knob';

const firmwareModal = ref(false);
const firmware = computed(() => props.device.firmware_version_str ?? '?');

//////////////////////////////////////////////////////////////////////
// collapse — same arrow and transition as the other panels

let collapsed = ref(false);

function toggle_expand() {
    collapsed.value = !collapsed.value;
}

function rotation_matrix(cx, cy, angle) {
    const rad = angle * Math.PI / 180;
    const cos = Math.cos(rad), sin = Math.sin(rad);
    return `matrix(${cos} ${sin} ${-sin} ${cos} ` +
           `${cx - cx * cos + cy * sin} ${cy - cx * sin - cy * cos})`;
}

//////////////////////////////////////////////////////////////////////

onMounted(() => {
    props.device.on_config_loaded = pull_from_device;
    props.device.on_config_saved = on_config_saved;
    props.device.on_probe = on_probe;

    if (props.device.config && props.device.config.config_version !== undefined) {
        pull_from_device();
    }
    probe_timer = setInterval(poll, PROBE_MS);
});

onUnmounted(() => {
    if (probe_timer) {
        clearInterval(probe_timer);
        probe_timer = null;
    }
});

</script>

<template>

    <svg class='d-none'>
        <symbol id='little-arrow' xmlns="http://www.w3.org/2000/svg" width="20" height="20" fill="currentColor" viewBox="0 0 16 16">
            <path d="m12.14 8.753-5.482 4.796c-.646.566-1.658.106-1.658-.753V3.204a1 1 0 0 1 1.659-.753l5.48 4.796a1 1 0 0 1 0 1.506z" />
        </symbol>
    </svg>

    <div class="container border rounded-0 bg-device border-secondary bg-secondary-subtle pt-2 mb-4"
         :class="collapsed ? 'pb-2' : ' pb-4'" style="min-width: 1000px;">

        <!-- Header -->

        <div class='row py-1'>
            <div class='col text-left ms-2' :class="!collapsed ? 'mb-1' : ''">
                <div class="row">

                    <div class="col-5 ps-0">
                        <div class="row">
                            <div class="col pe-0 me-0">
                                <button class="btn" @click="toggle_expand()"
                                        style="--bs-btn-padding-y: .25rem; --bs-btn-padding-x: .5rem; --bs-btn-font-size: .75rem;">
                                    <svg width="20" height="20" style="transition:0.1s"
                                         :transform="rotation_matrix(0, 0, collapsed ? 0 : 90)">
                                        <use href="#little-arrow"></use>
                                    </svg>
                                </button>
                                <strong :title="device.serial ? `Serial ${device.serial}` : null">{{ device.name }}</strong>
                                <span v-if="device.demo" class="badge bg-warning text-dark ms-2 rounded-0">DEMO</span>
                                <span class="d-inline-block" style="width:1em"></span>
                                <input class="bg-secondary-subtle text-secondary rounded-0 focus-ring ps-2 bright-focus-input"
                                       type="text" @blur="save_name()" v-model="device_label"
                                       @keypress='(e) => { e.key === "Enter" && e.currentTarget.blur(); }'>
                            </div>
                        </div>
                    </div>

                    <div class="col-5">
                        <div class='btn-group rounded-0' role="group" v-if='device.active'>
                            <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle'
                                    @click='midi.flash_device_led(device.device_index)'>
                                Flash LED
                            </button>
                            <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle'
                                    @click='read_from_device()'>
                                Read from device
                            </button>
                            <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle'
                                    :class="{ 'store-nag': config_changed }"
                                    :disabled="!loaded || saving" @click='store_config()'>
                                {{ saving ? 'Storing...' : 'Store to device' }}
                            </button>
                            <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle'
                                    @click='firmwareModal = true'>
                                Firmware
                            </button>
                        </div>
                        <span v-if="store_failed" class="small text-danger ms-2">
                            The device refused the settings
                        </span>
                    </div>

                    <div class="col-2 small pt-1 pe-3" v-if="device.active">
                        <div class="row">
                            <div class="col text-end">
                                Firmware version
                                <span class="text-body-secondary font-monospace me-2">{{ firmware }}</span>
                            </div>
                        </div>
                    </div>

                </div>
            </div>
        </div>

        <div class='row p-1' v-if="!collapsed && !loaded">
            <div class="col text-body-secondary small ms-3">
                Waiting for the device to send its settings...
            </div>
        </div>

        <div class='row p-1' v-if="!collapsed && loaded">

            <!-- MIDI -->

            <div class='col-lg-2 mx-3 bg-body border border-secondary rounded'>
                <div class="row pt-2">
                    <div class='col mb-1'>
                        <strong>MIDI</strong>
                    </div>
                </div>
                <div class="row">
                    <div class='col-lg pb-2'>

                        <div class="row ps-1">
                            <div class="col">
                                <div class="form-check">
                                    <label class="form-check-label user-select-none"
                                           :for="`pext-${props.device.device_index}`">
                                        Extended CC
                                    </label>
                                    <input class="form-check-input pull-left" type="checkbox"
                                           :id="`pext-${props.device.device_index}`"
                                           v-model="extended"
                                           @change="extended_changed">
                                </div>
                            </div>
                        </div>

                        <div class="row">
                            <div class='col'>
                                <CCDropDown v-model="cc_msb">
                                    {{ extended ? 'MSB' : 'CC' }}
                                </CCDropDown>
                            </div>
                        </div>

                        <div class="row">
                            <div class='col' :class="{ hide: !extended }">
                                <CCDropDown v-model="cc_lsb">
                                    LSB
                                </CCDropDown>
                            </div>
                        </div>

                        <div class="row">
                            <div class="col">
                                <div class="input-group mb-1">
                                    <input type="number" class="form-control" min="0" max="15"
                                           v-model.number="channel">
                                    <span class="input-group-text user-select-none">Chan</span>
                                </div>
                            </div>
                        </div>

                        <div class="form-check mt-2" :title="send_on_connect_hint">
                            <label class="form-check-label user-select-none small"
                                   :for="`psoc-${props.device.device_index}`">
                                Send position on plug-in
                            </label>
                            <input class="form-check-input pull-left" type="checkbox"
                                   :id="`psoc-${props.device.device_index}`"
                                   v-model="send_on_connect">
                        </div>

                    </div>
                </div>
            </div>

            <!-- Output -->

            <div class='col-lg-3 me-3 bg-body border border-secondary rounded'>
                <div class="row pt-2">
                    <div class='col mb-1'>
                        <strong>Output</strong>
                        <span class="text-body-secondary small ms-2">
                            0 &ndash; {{ out_domain_max }}
                        </span>
                    </div>
                </div>
                <div class="row">
                    <div class='col-lg pb-3'>

                        <RangePair v-model:low="out_min" v-model:high="out_max"
                                   :max="out_domain_max" ordered
                                   low-label="Low" high-label="High" />
                        <div class="text-body-secondary small mt-2">
                            The ends of the knob's travel send these values.
                        </div>

                        <div class="mt-3 mb-1">
                            <strong class="small">Dead zone</strong>
                            <span class="text-body-secondary small ms-2">
                                {{ travel_live }}% of the travel is live
                            </span>
                        </div>
                        <RangePair v-model:low="travel_lo" v-model:high="travel_hi"
                                   :max="100" ordered :min-span="POT_MIN_LIVE_PERCENT"
                                   low-label="Start %" high-label="End %" />
                        <div class="text-body-secondary small mt-2">
                            Turning outside this part of the travel holds the output at
                            that end's value. The rest still covers the whole range.
                        </div>

                        <div class="mt-3" :title="curve_hint">
                            <strong class="small">Response</strong>
                            <div class="d-flex align-items-center gap-2 mt-1">
                                <select class="form-select form-select-sm" v-model="log_curve">
                                    <option :value="false">Linear (even)</option>
                                    <option :value="true">Log (audio taper)</option>
                                </select>
                                <svg :width="CURVE_W" :height="CURVE_H" class="flex-shrink-0 border border-secondary-subtle"
                                     :viewBox="`0 0 ${CURVE_W} ${CURVE_H}`" role="img"
                                     aria-label="response curve">
                                    <path :d="invert ? `M0,0 L${CURVE_W},${CURVE_H}` : `M0,${CURVE_H} L${CURVE_W},0`"
                                          fill="none" stroke="currentColor" stroke-opacity="0.25"
                                          stroke-width="1" stroke-dasharray="2 2" />
                                    <path :d="curve_path" fill="none" stroke="currentColor"
                                          stroke-width="1.5" />
                                </svg>
                            </div>
                        </div>

                        <div class="form-check mt-3" :title="invert_hint">
                            <label class="form-check-label user-select-none"
                                   :for="`pinv-${props.device.device_index}`">
                                Invert
                            </label>
                            <input class="form-check-input pull-left" type="checkbox"
                                   :id="`pinv-${props.device.device_index}`"
                                   v-model="invert">
                        </div>

                    </div>
                </div>
            </div>

            <!-- LED and feel -->

            <div class='col-lg-3 me-3 bg-body border border-secondary rounded'>
                <div class="row pt-2">
                    <div class='col mb-1'>
                        <strong>LED</strong>
                    </div>
                </div>
                <div class="row">
                    <div class='col-lg pb-3'>
                        <select class="form-select form-select-sm" v-model="led_mode">
                            <option v-for="m in LED_MODES" :key="m.value" :value="m.value">{{ m.label }}</option>
                        </select>
                        <div class="text-body-secondary small mt-1">{{ led_hint }}</div>

                        <div class="mt-2">
                            <ValueSlider v-model="led_brightness" :min="0" :max="100"
                                         label="Brightness" suffix="%"
                                         :disabled="led_mode === POT_LED_MODE.off" />
                        </div>

                        <div class="form-check mt-2">
                            <label class="form-check-label user-select-none"
                                   :for="`pledinv-${props.device.device_index}`">
                                Invert LED
                            </label>
                            <input class="form-check-input pull-left" type="checkbox"
                                   :id="`pledinv-${props.device.device_index}`"
                                   v-model="led_invert">
                        </div>

                        <div class="mt-3 mb-1">
                            <strong>Feel</strong>
                        </div>
                        <ValueSlider v-model="jitter_filter" :min="0" :max="64" label="Jitter filter" />
                        <div class="mt-1">
                            <ValueSlider v-model="smoothing" :min="0" :max="POT_MAX_SMOOTHING" label="Smoothing" />
                        </div>
                        <div class="text-body-secondary small mt-2">
                            Raise the jitter filter if the value flickers when the knob
                            is left alone. Smoothing trades a little lag for steadier values.
                        </div>
                    </div>
                </div>
            </div>

            <!-- Live position and calibration -->

            <div class='col-lg bg-body border border-secondary rounded me-3' style="min-width: 0">
                <div class="row pt-2">
                    <div class='col mb-1'>
                        <strong>{{ calibrating ? 'Calibrating' : 'Position' }}</strong>
                        <span class="text-body-secondary small ms-3" v-if="calibrating">
                            turn the knob all the way to both ends
                        </span>
                    </div>
                </div>
                <div class="row">
                    <div class="col pb-3">

                        <template v-if="!device.active">
                            <div class="text-body-secondary small">Not connected.</div>
                        </template>

                        <template v-else>
                            <div class="position-relative">
                                <div class="progress border bg-body border-secondary rounded-0" style="height:18px">
                                    <div class="progress-bar value-bar"
                                         :style="`width:${live ? pct(live.filtered) : 0}%`"></div>
                                </div>
                                <!-- the live window, from the settings as edited -->
                                <div v-if="!calibrating" class="pot-window"
                                     :style="`left:${window_marks.lo}%; width:${window_marks.hi - window_marks.lo}%`"></div>
                            </div>

                            <div class="small font-monospace text-body-secondary mt-1" v-if="live && !calibrating">
                                raw {{ live.filtered }} / {{ POT_RAW_MAX }}
                            </div>

                            <div class="mt-2" v-if="live && !calibrating">
                                Sending
                                <span class="font-monospace fs-5 ms-2">{{ live_sending }}</span>
                                <span class="small text-body-secondary ms-3" v-if="config_changed">
                                    {{ live_preview }} once stored
                                </span>
                            </div>

                            <template v-if="calibrating && cal">
                                <div class="small font-monospace mt-1">
                                    now {{ cal.now }} &nbsp;
                                    min {{ cal.max >= cal.min ? cal.min : '-' }} &nbsp;
                                    max {{ cal.max }} &nbsp;
                                    span {{ cal_span }}
                                </div>
                                <div class="small text-body-secondary my-2" v-if="!cal_enough">
                                    Not enough movement yet.
                                </div>
                                <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle mt-1'
                                        :disabled="!cal_enough" @click='accept_calibration()'>
                                    Use this range
                                </button>
                                <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle ms-2 mt-1'
                                        @click='cancel_calibration()'>
                                    Cancel
                                </button>
                            </template>

                            <div class="mt-3" v-if="!calibrating">
                                <div class="small text-body-secondary">
                                    Calibrated range
                                    <span class="font-monospace ms-2">{{ in_min }} .. {{ in_max }}</span>
                                    <span class="ms-2" v-if="is_default_cal">(full scale)</span>
                                </div>
                                <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle mt-2'
                                        @click='start_calibration()'>
                                    Calibrate
                                </button>
                                <button class='btn btn-sm rounded-0 tertiary-bg border border-secondary-subtle mt-2 ms-2'
                                        :disabled="is_default_cal" @click='reset_calibration()'>
                                    Reset
                                </button>
                                <div class="small text-body-secondary mt-2">
                                    Only needed if the knob can't reach one end of the range.
                                </div>
                            </div>
                        </template>

                    </div>
                </div>
            </div>

        </div>
    </div>

    <!-- Modals -->

    <Modal v-model="firmwareModal" maxwidth="25%" closeable header="Advanced Functions">
        <div class="row mx-2 my-1">
            <div class="col">
                <p class="text-center red-text">
                    Warning! Only click this if you know what you're doing</p>
                <p class="text-center">
                    Instructions for firmware updating are
                    <a :href='FIRMWARE_HELP_URL' target="_blank" rel="noreferrer noopener">
                        available here</a>.
                </p>
                <p class="text-center">
                    To get back to normal mode, unplug and plug it back in.
                </p>
            </div>
        </div>
        <div class="row mx-2 my-2">
            <div class="col text-center">
                <button class='btn btn-sm btn-danger' @click='midi.flash_mode(device.device_index); firmwareModal = false'>
                    Put device in Firmware Update Mode
                </button>
            </div>
        </div>
    </Modal>

</template>

<style scoped>

/* The live window drawn over the position bar: a bracket rather than a fill,
   so the position bar stays readable through it. */
.pot-window {
    position: absolute;
    top: -3px;
    bottom: -3px;
    border-left: 2px solid var(--bs-warning);
    border-right: 2px solid var(--bs-warning);
    pointer-events: none;
}

</style>
