//////////////////////////////////////////////////////////////////////
// Tiny MIDI Pot: the firmware's raw -> CC mapping, in JS.
//
// A line-for-line mirror of map_value() and pot_config_changed() in
// ch554_firmware/pot/src/pot.c, integer arithmetic included, so the panel's
// preview and the demo device agree with real hardware to the count. If the
// firmware's maths changes, change this with it.

export const POT_RAW_MAX = 4080;            // 16 x 8-bit ADC readings, summed
export const POT_OUT_MAX = 16383;
export const POT_MIN_LIVE_PERCENT = 10;
export const POT_MIN_CAL_SPAN = 256;
export const POT_MAX_SMOOTHING = 6;

const END_MARGIN_DIV = 50;                  // 2% trimmed off each end, always
const CURVE_SHIFT = 12;

export const POT_FLAGS = {
    pf_invert: 0x0002,
    pf_14bit: 0x0004,
    pf_log_curve: 0x0080,
    pf_send_on_connect: 0x0100,
    pf_led_invert: 0x0200,
};

// The live window in raw counts: { lo, span }.
export function pot_window(c) {
    let lo = c.in_min;
    let span = c.in_max - lo;
    const margin = Math.floor(span / END_MARGIN_DIV);
    lo += margin;
    span -= margin * 2;
    const win_lo = lo + Math.floor(span * c.travel_lo / 100);
    let win_span = Math.floor(span * (c.travel_hi - c.travel_lo) / 100);
    if (win_span === 0) win_span = 1;
    return { lo: win_lo, span: win_span };
}

// raw (0..4080) -> output in the 14-bit domain
export function pot_map(raw, c, win) {
    const w = win || pot_window(c);
    let v = Math.max(raw, w.lo) - w.lo;
    if (v > w.span) v = w.span;

    let pos = Math.floor((v << CURVE_SHIFT) / w.span);
    if (c.flags & POT_FLAGS.pf_log_curve) {
        const sq = Math.floor(pos * pos / 4096);
        pos = Math.floor(sq * pos / 4096);
    }

    const olo = c.out_min, ohi = c.out_max;
    let out = ohi >= olo
        ? olo + Math.floor(pos * (ohi - olo) / 4096)
        : olo - Math.floor(pos * (olo - ohi) / 4096);

    if (c.flags & POT_FLAGS.pf_invert) {
        out = olo + ohi - out;
    }
    return out;
}

// output (14-bit domain) -> what actually goes down the wire
export function pot_tx(out, c) {
    return (c.flags & POT_FLAGS.pf_14bit) ? out : (out >> 7);
}
