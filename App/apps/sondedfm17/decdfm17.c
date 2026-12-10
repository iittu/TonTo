/* Graw DFM17 (and DFM09) radiosonde decoder. */
#include "decdfm17.h"

#define FS         19200u
#define STEP       ((int32_t)((65536u * DFM_BAUD) / FS))
#define PLL_CTR    40960
#define PLL_SHIFT  2
#define FREQ_SHIFT 8
#define STEP_MAX   427
#define DC_SH      8
#define AMP_DECAY  8
enum { ST_SRCH = 0, ST_DATA = 1, ST_DONE = 2 };

#define SYNC_NORM  0x9A995A55u

static const uint8_t HAM_PAR[16] = {
    0x0u, 0xEu, 0xDu, 0x3u, 0xBu, 0x5u, 0x6u, 0x8u,
    0x7u, 0x9u, 0xAu, 0x4u, 0xCu, 0x2u, 0x1u, 0xFu
};

static void slRearm(dfmsl_t *s)
{
    s->state = ST_SRCH;
    s->nbit = 0;
}

static bool slChip(dfmsl_t *s, uint8_t chip)
{
    if (s->state == ST_SRCH) {
        s->sr = (s->sr << 1) | chip;
        if (++s->nbit < 32u) return false;
        uint32_t x = s->sr ^ SYNC_NORM;
        uint32_t nx = ~x;
        if ((x & (x - 1u)) == 0u) s->inv = 0;
        else if ((nx & (nx - 1u)) == 0u) s->inv = 1u;
        else return false;
        s->nbit = 0;
        s->half = 0;
        s->state = ST_DATA;
        return false;
    }
    chip ^= s->inv;
    if (!s->half) { s->half = (uint8_t)(chip + 1u); return false; }
    s->half = 0;
    s->sr = (s->sr << 1) | chip;
    if (!(++s->nbit & 7u)) s->frm[(s->nbit - 1u) >> 3] = (uint8_t)s->sr;
    if (s->nbit < DFM_FRAME_LEN * 8u) return false;
    s->state = ST_DONE;
    return true;
}

void decdfm17_init(decdfm17_t *d)
{
    uint8_t *p = (uint8_t *)d;
    for (unsigned i = 0; i < sizeof *d; i++) p[i] = 0;
    d->dcQ8 = -1;
    d->lastDat = 0xFFu;
    d->sl[0].step = STEP;
    d->sl[1].step = STEP;
}

void decdfm17_rearm(decdfm17_t *d)
{
    slRearm(&d->sl[0]);
    slRearm(&d->sl[1]);
}

bool decdfm17_busy(const decdfm17_t *d)
{
    return d->sl[0].state == ST_DATA || d->sl[1].state == ST_DATA;
}

bool decdfm17_push(decdfm17_t *d, uint16_t sample)
{
    int32_t xq = (int32_t)sample << 8, y0, y, a;
    bool done = false;
    if (d->dcQ8 < 0) d->dcQ8 = xq;
    d->dcQ8 += (xq - d->dcQ8) >> DC_SH;
    y0 = xq - d->dcQ8;
    y = y0 + ((y0 - d->yPrev) >> 1);
    d->yPrev = y0;
    a = y < 0 ? -y : y;
    if (a > d->amp) d->amp += (a - d->amp) >> 2;
    else d->amp -= d->amp >> AMP_DECAY;
    for (unsigned k = 0; k < DFM_NSL; k++) {
        dfmsl_t *s = &d->sl[k];
        if (s->state == ST_DONE) { done = true; continue; }
        int32_t threshold = d->amp >> (2u - k);
        uint8_t level = s->lev;
        if (y > threshold) level = 1u;
        else if (y < -threshold) level = 0;
        s->phase += s->step;
        if (level != s->lev) {
            int32_t err = (int16_t)(PLL_CTR - s->phase);
            int32_t step;
            s->phase += err >> PLL_SHIFT;
            step = s->step + (err >> FREQ_SHIFT);
            if (step < STEP - STEP_MAX) step = STEP - STEP_MAX;
            else if (step > STEP + STEP_MAX) step = STEP + STEP_MAX;
            s->step = step;
            s->lev = level;
        }
        if (s->phase < 65536) continue;
        s->phase -= 65536;
        if (slChip(s, level)) done = true;
    }
    return done;
}

__attribute__((noinline))
static int hammingBlock(const uint8_t *frm, unsigned bitOff, unsigned L, uint8_t *nib)
{
    int errs = 0;
    for (unsigned i = 0; i < L; i++) {
        uint8_t cw = 0;
        for (unsigned j = 0; j < 8u; j++) {
            unsigned idx = bitOff + L * j + i;
            cw = (uint8_t)((cw << 1) | ((frm[idx >> 3] >> (7u - (idx & 7u))) & 1u));
        }
        uint8_t d = (uint8_t)(cw >> 4);
        uint8_t syn = (uint8_t)(HAM_PAR[d] ^ (cw & 0x0Fu));
        if (syn) {
            uint8_t inv = (uint8_t)(syn ^ 0x0Fu);
            if ((syn & (syn - 1u)) == 0u) errs++;
            else if (inv && (inv & (inv - 1u)) == 0u) { d ^= inv; errs++; }
            else return -1;
        }
        nib[i] = d;
    }
    return errs;
}

static uint32_t nibVal(const uint8_t *n, unsigned count)
{
    uint32_t v = 0;
    while (count--) v = (v << 4) | *n++;
    return v;
}

static bool dfmSensP(const decdfm17_t *d)
{
    return d->snCh >= 0xDu ||
           (d->snCh == 0xCu && (d->measMask & (1u << 6)) &&
            d->measQ8[6] < (220000u << 8));
}

__attribute__((noinline))
static void parseConf(decdfm17_t *d, const uint8_t *n)
{
    uint8_t cid = n[0];
    if (cid >= 0xAu && n[1] == 0xCu && n[6] <= 1u) {
        if (cid != d->snCh) { d->snCh = cid; d->chMask = 0; }
        d->snHalf[n[6]] = (uint16_t)nibVal(n + 2, 4u);
        d->chMask |= (uint8_t)(1u << n[6]);
        if (d->chMask == 3u) {
            uint32_t sn = ((uint32_t)d->snHalf[0] << 16) | d->snHalf[1];
            if (sn > 0u && sn < 100000000u) d->sn = sn;
            d->chMask = 0;
        }
    }
    if (cid <= 6u) {
        uint32_t v = nibVal(n + 2, 5u);
        unsigned e = n[1];
        d->measQ8[cid] = (e <= 8u) ? (v << (8u - e)) : (v >> (e - 8u));
        d->measMask |= (uint16_t)(1u << cid);
    }
    if (d->sn && cid == (dfmSensP(d) ? 7u : 5u)) {
        uint16_t mv = (uint16_t)nibVal(n + 2, 4u);
        if (mv >= 1000u && mv <= 10000u)
            d->battDv = (uint8_t)((mv + 50u) / 100u);
    }
}

/* 1e-7 degree to centi-arcseconds (360000 per degree): x 9 / 250 without 64-bit math. */
__attribute__((noinline))
static int32_t u1e7ToCas(int32_t v)
{
    bool neg = v < 0;
    uint32_t u = (uint32_t)(neg ? -v : v);
    uint32_t cas = (u / 250u) * 9u + ((u % 250u) * 9u + 125u) / 250u;
    return neg ? -(int32_t)cas : (int32_t)cas;
}

uint32_t decdfm17_rOhms(const decdfm17_t *d)
{
    if (!d->sn) return 0;
    bool p = dfmSensP(d);
    unsigned ofs = p ? 2u : 0u;
    if ((d->measMask & (0x19u << ofs)) != (0x19u << ofs)) return 0;
    uint32_t f  = d->measQ8[0u + ofs];
    uint32_t f1 = d->measQ8[3u + ofs];
    uint32_t f2 = d->measQ8[4u + ofs];
    if (f <= f1 || !f2) return 0;
    uint32_t df = f - f1;
    bool is09 = (d->snCh == 0xCu && p) || (d->snCh == 0xAu && d->sn < 20000000u);
    uint32_t rf = is09 ? 220000u : 332000u;
    while (df > 12000u) { df >>= 1; f2 >>= 1; }
    return f2 ? (df * rf) / f2 : 0u;
}

__attribute__((noinline))
static bool commitCycle(decdfm17_t *d, sonde_info_t *out)
{
    if (!d->datSeen) return false;
    out->flags = d->sn ? SONDE_HAS_ID : 0u;
    if ((d->posMask & 3u) == 3u && (d->lat1e7 || d->lon1e7)) {
        out->latS = u1e7ToCas(d->lat1e7);
        out->lonS = u1e7ToCas(d->lon1e7);
        uint32_t hs = (d->hsCms + 50u) / 100u;
        uint16_t hdg = (uint16_t)((d->hdgCdeg + 50u) / 100u);
        if (hdg >= 360u) hdg = 0;
        out->hs_ms = (uint8_t)(hs > 255u ? 255u : hs);
        out->hdg = (uint8_t)hdg;
        out->vs_dm = (int16_t)(d->vsCms / 10);
        out->flags |= (uint8_t)(SONDE_HAS_POS | ((hdg >> 8) * SONDE_HDG_256));
    }
    if (d->posMask & 4u) {
        out->alt_m = d->altCm / 100;
        out->flags |= SONDE_HAS_ALT;
    }
    if (d->battDv) {
        out->batt_dv = d->battDv;
        out->flags |= SONDE_HAS_BATT;
    }
    d->posMask = 0;
    d->datSeen = 0;
    d->lastDat = 0;
    return true;
}

__attribute__((noinline))
static bool parseDat(decdfm17_t *d, const uint8_t *n, sonde_info_t *out)
{
    uint8_t id = n[12];
    if (id > 8u) return false;
    bool done = false;
    if (id < d->lastDat && d->lastDat != 0xFFu)
        done = commitCycle(d, out);
    d->lastDat = id;
    d->datSeen = 1u;
    if (id == 0u) d->posmode = (uint8_t)((n[4] << 4) | n[5]);
    bool altMode = (d->posmode == 3u || d->posmode == 4u);
    uint8_t pslot = (uint8_t)(id + (altMode ? 1u : 0u));
    uint8_t vslot = (uint8_t)(id + (altMode ? 2u : 0u));
    uint32_t u32 = nibVal(n, 8u);
    uint16_t u16 = (uint16_t)nibVal(n + 8, 4u);
    if (pslot == 2u) { d->lat1e7 = (int32_t)u32; d->posMask |= 1u; }
    else if (pslot == 3u) { d->lon1e7 = (int32_t)u32; d->posMask |= 2u; }
    else if (pslot == 4u) { d->altCm = (int32_t)u32; d->posMask |= 4u; }
    if (vslot == 2u) { int16_t v = (int16_t)u16; d->hsCms = (uint16_t)(altMode && v < 0 ? -v : v); }
    else if (vslot == 3u) d->hdgCdeg = u16;
    else if (vslot == 4u) d->vsCms = (int16_t)u16;
    if (id == 8u)
        done = commitCycle(d, out) || done;
    return done;
}

bool decdfm17_parse(decdfm17_t *d, sonde_info_t *out)
{
    static const uint8_t BLK[3][2] = {{0u, 7u}, {56u, 13u}, {160u, 13u}};
    for (unsigned k = 0; k < DFM_NSL; k++) {
        dfmsl_t *s = &d->sl[k];
        if (s->state != ST_DONE) continue;
        uint8_t nib[3][13];
        int ec[3];
        for (unsigned b = 0; b < 3u; b++)
            ec[b] = hammingBlock(s->frm, BLK[b][0], BLK[b][1], nib[b]);
        bool ok1 = ec[1] >= 0 && ec[1] <= 4;
        bool ok2 = ec[2] >= 0 && ec[2] <= 4;
        if ((unsigned)(ec[0] >= 0) + (unsigned)ok1 + (unsigned)ok2 >= 2u) {
            if (ec[0] == 0) parseConf(d, nib[0]);
            bool fresh = false;
            for (unsigned b = 1u; b < 3u; b++)
                if (ec[b] >= 0 && ec[b] <= 4)
                    fresh |= parseDat(d, nib[b], out);
            decdfm17_rearm(d);
            return fresh;
        }
        slRearm(s);
    }
    return false;
}
