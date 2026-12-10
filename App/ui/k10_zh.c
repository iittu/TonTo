/* Native 12x12 Dondji/WenQuanYi glyphs, with a 1-column advance space. */
#include "ui/k10_zh.h"
#include "driver/st7565.h"
#include "font.h"
#include "ui/k10_zh_font.inc"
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

static bool pair(const uint8_t *p)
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
        if (pair(p)) { w += 13; ++p; }
        else w += pitch;
    }
    return w;
}

static const uint8_t *glyph(const uint8_t *p, uint8_t rows[18])
{
    unsigned key = p[0] * 256u + p[1], lo = 0, hi = sizeof(zh_keys)/sizeof(*zh_keys);
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (zh_keys[mid] == key) {
            uint32_t offset = mid < ZH_FONT_FIRST ? APP_ASSET_OFFSET + 18u * mid :
                APP_CODE_OFFSET + 2u + 18u * (mid - ZH_FONT_FIRST);
            PY25Q16_ReadBuffer(APP_SLOT_BASE(K10_FONT_SLOT) + offset, rows, 18);
            return rows;
        }
        if (zh_keys[mid] < key) lo = mid + 1; else hi = mid;
    }
    static const uint8_t missing[18] = {0,0x07,0xfe,0x40,0x24,0x02,0x40,0x24,0x02,
                                        0x40,0x24,0x02,0x40,0x27,0xfe,0,0,0};
    return missing;
}

void ZH_Draw(const char *text, unsigned x, unsigned end, unsigned y, unsigned pitch)
{
    if (x >= LCD_WIDTH || y + 12 > FRAME_LINES * 8) return;
    unsigned limit = end > x && end < LCD_WIDTH ? end + 1 : LCD_WIDTH;
    unsigned width = ZH_Width(text,pitch);
    if (end > x && width < limit - x) x += (limit - x - width) / 2;
    for (const uint8_t *p = (const uint8_t *)text; *p; ++p) {
        if (pair(p)) {
            if (x + 12 > limit) break;
            uint8_t storage[18];
            const uint8_t *rows = glyph(p++, storage);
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
