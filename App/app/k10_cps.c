#include <string.h>
#include "app/k10_cps.h"
#include "dcs.h"
#include "driver/py25q16.h"
#include "frequencies.h"
#include "misc.h"
#include "settings.h"
#include "radio.h"

bool gK10ChannelProgramming;
enum { RECORD = 64, ATTR = 0x11000 };
typedef struct {
    uint8_t data[16], name[16];
    ChannelAttributes_t attr;
} channel_t;

static uint32_t get32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

static void load(unsigned ch, channel_t *c)
{
    PY25Q16_ReadBuffer(16 * ch, c->data, 16);
    PY25Q16_ReadBuffer(0x4000 + 16 * ch, c->name, 16);
    MR_LoadChannelAttributesFromFlash(ch, &c->attr);
}

static bool empty(const channel_t *c)
{
    return c->attr.band == 7 || !get32(c->data) || get32(c->data) == UINT32_MAX;
}

/* The mobile client's band boundaries differ from the F4HWN bands. */
static uint8_t mobile_band(const channel_t *c)
{
    static const uint32_t upper[] = {7600000, 13600000, 17400000, 35000000, 40000000, 47000000};
    if (empty(c))
        return 0xff;
    unsigned i = 0;
    while (i < sizeof(upper) / sizeof(upper[0]) && get32(c->data) >= upper[i])
        i++;
    return i;
}

static void encode(const channel_t *c, uint8_t out[RECORD])
{
    if (empty(c)) {
        memset(out, 0xff, RECORD);
        return;
    }
    memset(out, 0, RECORD);
    memcpy(out, c->data, 8);
    out[12] = c->data[11] & 15;
    out[13] = (c->data[12] >> 1) & 1;
    unsigned power = (c->data[12] >> 2) & 7;
    out[16] = power == OUTPUT_POWER_HIGH ? 2 : power == OUTPUT_POWER_MID ? 1 : 0;
    out[21] = c->data[11] >> 4;
    out[23] = c->data[14];
    for (unsigned i = 0; i < 10 && c->name[i] && c->name[i] != 0xff; i++)
        out[24 + i] = c->name[i];
    for (unsigned i = 0; i < 2; i++) {
        unsigned type = (c->data[10] >> (4 * i)) & 15, index = c->data[8 + i];
        if (type == CODE_TYPE_CONTINUOUS_TONE && index < 50) {
            out[10 + i] = 1;
            uint32_t hz10 = CTCSS_Options[index];
            memcpy(out + 40 + 4 * i, &hz10, 4);
        }
    }
}

static bool decode(const uint8_t *in, channel_t *c)
{
    uint8_t before[RECORD];
    encode(c, before);
    if (!memcmp(before, in, RECORD))
        return true;
    uint32_t freq = get32(in), offset = get32(in + 4);
    if (freq == UINT32_MAX) {
        for (unsigned i = 0; i < RECORD; i++)
            if (in[i] != 0xff)
                return false;
        memset(c, 0xff, sizeof(*c));
        return true;
    }
    if (RX_freq_check(freq) || in[12] > 2 || in[13] > 1 || in[16] > 2 || in[21] > MODULATION_USB ||
        in[23] >= STEP_N_ELEM || offset >= 100000000u || (in[12] == 2 && offset >= freq))
        return false;
    if (in[12] && RX_freq_check(in[12] == 1 ? freq + offset : freq - offset))
        return false;
    if (empty(c)) {
        memset(c, 0, sizeof(*c));
        c->data[12] = (OUTPUT_POWER_LOW1 << 2) | 0x40; /* standard TX lock */
    }
    memcpy(c->data, in, 8);
    c->attr.band = FREQUENCY_GetBand(freq);
    c->data[11] = (in[21] << 4) | in[12];
    c->data[12] = (c->data[12] & ~2u) | (in[13] << 1);
    if (in[16] != before[16]) {
        static const uint8_t levels[] = {OUTPUT_POWER_LOW1, OUTPUT_POWER_MID, OUTPUT_POWER_HIGH};
        c->data[12] = (c->data[12] & ~0x1cu) | (levels[in[16]] << 2);
    }
    c->data[14] = in[23];
    memset(c->name, 0, sizeof(c->name));
    for (unsigned i = 0; i < 16 && in[24 + i]; i++) {
        if (i >= 10 || in[24 + i] < 32 || in[24 + i] > 126)
            return false;
        c->name[i] = in[24 + i];
    }
    for (unsigned i = 0; i < 2; i++) {
        uint32_t tone = get32(in + 40 + 4 * i);
        if (in[10 + i] > 1 || (!!tone != !!in[10 + i]))
            return false;
        if (tone == get32(before + 40 + 4 * i) && in[10 + i] == before[10 + i])
            continue;
        unsigned index = 0;
        if (tone) {
            while (index < 50 && CTCSS_Options[index] != tone)
                index++;
            if (index == 50)
                return false;
        }
        c->data[8 + i] = index;
        c->data[10] = (c->data[10] & ~(15u << (4 * i))) | ((tone ? 1u : 0u) << (4 * i));
    }
    return true;
}

bool K10_CPS_Read(uint32_t addr, uint8_t *dst, unsigned n)
{
    if (!n || n > 128)
        return false;
    channel_t c;
    if (addr >= ATTR && addr - ATTR <= MR_CHANNELS_MAX - n) {
        for (unsigned i = 0; i < n; i++) {
            load(addr - ATTR + i, &c);
            dst[i] = mobile_band(&c);
        }
        return true;
    }
    if (addr > RECORD * MR_CHANNELS_MAX - n)
        return false;
    while (n) {
        uint8_t wire[RECORD];
        unsigned off = addr % RECORD, take = RECORD - off < n ? RECORD - off : n;
        load(addr / RECORD, &c);
        encode(&c, wire);
        memcpy(dst, wire + off, take);
        addr += take;
        dst += take;
        n -= take;
    }
    return true;
}

bool K10_CPS_Write(uint32_t addr, const uint8_t *src, unsigned n)
{
    if (!n || n > 128)
        return false;
    if (addr >= ATTR && addr - ATTR <= MR_CHANNELS_MAX - n) {
        /* The associated record write already committed the native attributes. */
        uint8_t actual[128];
        return K10_CPS_Read(addr, actual, n) && !memcmp(actual, src, n);
    }
    if (addr % RECORD || n % RECORD || addr > RECORD * MR_CHANNELS_MAX - n)
        return false;
    channel_t batch[2];
    unsigned count = n / RECORD, start = addr / RECORD;
    for (unsigned i = 0; i < count; i++) {
        load(start + i, &batch[i]);
        if (!decode(src + i * RECORD, &batch[i]))
            return false;
    }
    for (unsigned i = 0; i < count; i++) {
        unsigned ch = start + i;
        channel_t *c = &batch[i], verify;
        PY25Q16_WriteBuffer(16 * ch, c->data, 16, false);
        PY25Q16_WriteBuffer(0x4000 + 16 * ch, c->name, 16, false);
        MR_SetChannelAttributes(ch, &c->attr);
        load(ch, &verify);
        if (memcmp(c, &verify, sizeof(*c)))
            return false;
    }
    return true;
}
