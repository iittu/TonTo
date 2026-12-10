/* Manual FM-satellite Doppler, shared by the overlay and the host test.
 *
 * A pass is treated as one cosine. t = 0 is the moment MENU is pressed and
 * T is the duration the operator typed, so no clock, GPS fix or TLE is used:
 *
 *   k(t) = cos(pi * t / T)                         +1 at the start, -1 at the end
 *   shift = f * 7500 / 299792458 * k(t)            7500 m/s, the LEO radial speed
 *   RX = f_rx + shift(f_rx)                        high while the satellite approaches
 *   TX = f_tx - shift(f_tx)                        low, so the satellite hears its uplink
 *
 * 39972 is round(c / 7500). Dividing a 10 Hz frequency by it, rounding to the
 * nearest unit, is the full-scale shift. The cosine table stores +1 as 32767
 * (the largest int16), and the shift divides by that same 32767, so the start
 * of the pass is this rounded full scale rather than one 10 Hz step short.
 * The quadrant is cos(i * pi / 2 / 64) for i = 0..64, with i = 64 forced to 0.
 *
 * satfm_round_khz() is applied by the overlay before the LO is programmed.
 * Each 10 Hz step is audible, so the correction is the nearest kilohertz and
 * the synthesizer is rewritten only when that kilohertz changes.
 */
#ifndef SATFM_DOPPLER_H
#define SATFM_DOPPLER_H

#include <stdint.h>

#define SATFM_DOPPLER_DIV 39972u
#define SATFM_COS_ONE     32767

static inline int16_t satfm_cos_q15(uint32_t elapsed_ms, uint32_t duration_ms,
                                    const int16_t *quad)
{
    uint32_t p, idx, frac;
    int neg;
    int32_t c0, c1, c;

    if (duration_ms == 0 || elapsed_ms >= duration_ms)
        return elapsed_ms ? (int16_t)(-SATFM_COS_ONE) : (int16_t)SATFM_COS_ONE;

    /* 0 at the start, 512 at mid-pass (90 degrees), 1024 at the end. */
    p = (elapsed_ms * 1024u) / duration_ms;
    neg = 0;
    if (p > 512u) {
        neg = 1;
        p = 1024u - p;
    }
    idx = p >> 3;             /* 0..64, one table step is 1/8 of this half */
    frac = p & 7u;
    c0 = quad[idx];
    c1 = quad[idx < 64u ? idx + 1u : 64u];
    c = c0 + (c1 - c0) * (int32_t)frac / 8;
    return neg ? (int16_t)(-c) : (int16_t)c;
}

/* Shift in the radio's 10 Hz units. Positive while the satellite approaches. */
static inline int32_t satfm_shift_10hz(uint32_t freq_10hz, int16_t cos_q15)
{
    uint32_t magc = (uint32_t)(cos_q15 < 0 ? -cos_q15 : cos_q15);
    uint32_t base = (freq_10hz + (SATFM_DOPPLER_DIV / 2u)) / SATFM_DOPPLER_DIV;
    uint32_t mag = (base * magc) / (uint32_t)SATFM_COS_ONE;

    return cos_q15 < 0 ? -(int32_t)mag : (int32_t)mag;
}

/* Nearest 1 kHz of a signed shift in 10 Hz units. 100 units is 1 kHz.
 * Halfway rounds away from zero, so +500 Hz and -500 Hz both take the step. */
static inline int32_t satfm_round_khz(int32_t shift_10hz)
{
    uint32_t mag = (uint32_t)(shift_10hz < 0 ? -shift_10hz : shift_10hz);

    mag = ((mag + 50u) / 100u) * 100u;
    return shift_10hz < 0 ? -(int32_t)mag : (int32_t)mag;
}

static inline uint32_t satfm_add_10hz(uint32_t freq_10hz, int32_t delta)
{
    if (delta >= 0)
        return freq_10hz + (uint32_t)delta;
    if (freq_10hz < (uint32_t)(-delta))
        return 0;
    return freq_10hz - (uint32_t)(-delta);
}

static inline uint32_t satfm_rx_10hz(uint32_t freq_10hz, int32_t shift)
{
    return satfm_add_10hz(freq_10hz, shift);
}

static inline uint32_t satfm_tx_10hz(uint32_t freq_10hz, int32_t shift)
{
    return satfm_add_10hz(freq_10hz, -shift);
}

#endif /* SATFM_DOPPLER_H */
