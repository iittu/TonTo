/* Native 12x12 Dondji/WenQuanYi glyphs, with a 1-column advance space. */
#include "ui/k10_zh.h"
#include "driver/st7565.h"
#include "font.h"
#include "k10_font_resource.h"
#include "apps/app_overlay.h"
#include "driver/py25q16.h"
#include <string.h>
#include "ui/language.h"

uint8_t gK10EnglishPreference;
void ZH_RefreshLanguage(void)
{
    app_header_t h;
    PY25Q16_ReadBuffer(APP_SLOT_BASE(K10_FONT_SLOT), &h, sizeof(h));
    bool ready = h.magic == APP_MAGIC && (h.flags & APP_FLAG_COMMITTED) &&
                 h.code_crc32 == ZH_FONT_CODE_CRC && h.asset_crc == ZH_FONT_ASSET_CRC &&
                 !memcmp(h.name, "K10Font", 8);
    gK10English = gK10EnglishPreference || !ready;
}

bool __attribute__((noinline)) ZH_IsPair(const uint8_t *p)
{
    return p[0] >= 0xa1 && p[0] <= 0xf7 && p[1] >= 0xa1 && p[1] <= 0xfe;
}

bool ZH_HasText(const char *text)
{
    for (const uint8_t *p = (const uint8_t *)text; *p; ++p)
        if (*p >= 0x80) return true;
    return false;
}

unsigned ZH_Width(const char *text, unsigned pitch)
{
    unsigned w = 0;
    for (const uint8_t *p = (const uint8_t *)text; *p; ++p) {
        if (ZH_IsPair(p)) { w += 13; ++p; }
        else w += pitch;
    }
    return w;
}

static const uint8_t *glyph(const uint8_t *p, uint8_t rows[18])
{
    uint16_t key = ((unsigned)p[0] << 8) | p[1];
    unsigned block = 0;
    while (block + 1 < sizeof(zh_blocks)/sizeof(*zh_blocks) && zh_blocks[block+1] <= key)
        block++;
    uint16_t keys[16];
    unsigned start = block * 16, count = ZH_FONT_COUNT - start < 16 ? ZH_FONT_COUNT - start : 16;
    PY25Q16_ReadBuffer(APP_SLOT_BASE(K10_FONT_SLOT) + APP_CODE_OFFSET + ZH_FONT_INDEX +
                       2u * start, keys, count * sizeof(*keys));
    for (unsigned i = 0; i < count; i++) {
        if (keys[i] == key) {
            unsigned idx = start + i;
            uint32_t offset = idx < ZH_FONT_FIRST ? APP_ASSET_OFFSET + 18u * idx :
                APP_CODE_OFFSET + 2u + 18u * (idx - ZH_FONT_FIRST);
            PY25Q16_ReadBuffer(APP_SLOT_BASE(K10_FONT_SLOT) + offset, rows, 18);
            return rows;
        }
    }
    return NULL;
}

static void __attribute__((noinline)) draw_factory_glyph(const uint8_t *p, unsigned x, unsigned y)
{
    /* The factory GB2312 table contains two LCD pages per 16-column glyph.
     * Fold the outer strokes into the 12x12 box used by the Chinese UI. */
    uint8_t raw[32];
    unsigned index = (p[0] - 0xa1u) * 94u + p[1] - 0xa1u;
    PY25Q16_ReadBufferPhysical(0x56c00u + 32u * index, raw, sizeof(raw));
    const unsigned shift = y & 7u;
    for (unsigned i = 2; i < 14; ++i) {
        unsigned ink = raw[i] | (raw[i + 16] << 8);
        if (i == 13)
            ink |= raw[14] | (raw[30] << 8);
        ink = ink == 0xffffu ? 0x801u : ((ink >> 2) & 0xfffu) |
              ((ink >> 1) & 1u) | ((ink >> 3) & 0x800u);
        ink <<= shift;
        uint8_t *dst = &gFrameBuffer[y / 8u][x + i - 2u];
        dst[0] |= ink;
        dst[LCD_WIDTH] |= ink >> 8;
        if (shift > 4u)
            dst[2u * LCD_WIDTH] |= ink >> 16;
    }
}

void ZH_Draw(const char *text, unsigned x, unsigned end, unsigned y, unsigned pitch)
{
    if (x >= LCD_WIDTH || y + 12 > FRAME_LINES * 8) return;
    unsigned limit = end > x && end < LCD_WIDTH ? end + 1 : LCD_WIDTH;
    unsigned width = ZH_Width(text,pitch);
    if (end > x && width < limit - x) x += (limit - x - width) / 2;
    for (const uint8_t *p = (const uint8_t *)text; *p; ++p) {
        if (ZH_IsPair(p)) {
            if (x + 12 > limit) break;
            uint8_t storage[18];
            const uint8_t *rows = glyph(p, storage);
            if (!rows) {
                draw_factory_glyph(p++, x, y);
                x += 13;
                continue;
            }
            ++p;
            for (unsigned row = 0; row < 12; row++) {
                const uint8_t *pair_rows = rows + 3u * (row / 2u);
                uint16_t ink = (row & 1u) ? ((pair_rows[1] & 15u) << 8 | pair_rows[2])
                                          : (pair_rows[0] << 4 | pair_rows[1] >> 4);
                uint8_t *dst = &gFrameBuffer[(y+row)/8][x];
                uint8_t bit = 1u << ((y+row)%8);
                for (unsigned col = 0; col < 12; col++)
                    if (ink & (0x800u >> col)) dst[col] |= bit;
            }
            x += 13;
        } else {
            if (x + 5 > limit) break;
            if (*p > ' ' && *p < 127) {
                const uint8_t *g = gFontSmallK10[*p-33];
                for (unsigned col=0; col<5; col++)
                    for (unsigned row=0; row<8; row++)
                        if (g[col] & (1u<<row))
                            gFrameBuffer[(y+2+row)/8][x+col] |= 1u<<((y+2+row)%8);
            }
            x += pitch;
        }
    }
}

#include <string.h>
#include "ui/language.h"
#include "ui/k10_labels.inc"

void K10_ReadLabel(char *dst, const char *src, uint32_t size)
{
    if (!size) return;
    const uint8_t tag = (uint8_t)src[0];
    if (tag && tag < 32u) {
        src = k10_labels + (tag - 1u) * 256u + (uint8_t)src[1];
        if (!gK10English) src += strlen(src) + 1u;
    }
    strncpy(dst, src, size - 1u);
    dst[size - 1u] = 0;
}
