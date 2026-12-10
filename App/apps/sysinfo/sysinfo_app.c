/* Copyright 2026 Armel F4HWN
 * Licensed under the Apache License, Version 2.0.
 *
 * Labs system information overlay. Static UI strings live in the app assets;
 * enumeration and aggregation stay in the overlay to preserve firmware flash.
 */

#include "../../ui/language.h"
#include <stdint.h>
#include <stdbool.h>
#include "../app_api.h"
#include "sysinfo_assets.h"

#define VISIBLE_ROWS      7u
#define ROW_HEIGHT        8u
#define SCROLL_STEP       8u
#define SCROLL_FRAME_STEP 2u
#define INPUT_TICK_MS     15u
#define NAV_REPEAT_DELAY_MS 300u
#define NAV_REPEAT_MS     120u
#define VALUE_X          54u
#define ROW_BLANK         0x7Fu
#define ROW_SECTION(n)    (0x80u | (n))
#define ROW_QR(wiki, page) (0x40u | ((wiki) << 3) | (page))
#define QR_WIDTH          33u
#define QR_X              47u
#define UPTIME_ROW        14u
#define RAM_FREE_FIRST_ROW 19u
#define RAM_FREE_LAST_ROW  21u
#define BATTERY_LEVEL_ROW  39u

static const uint8_t rows[] = {
    ROW_BLANK, ROW_SECTION(0), ROW_BLANK, 0, 1, 2, 3, 4, ROW_BLANK,
    ROW_SECTION(1), ROW_BLANK, 27, 7, 8, 21, 25, 26, 5, 6, 42, 43, 44,
    28, 29, 30, 31,
    32, 33, 34, 41, 35, 36, 37, 38, 39, 40,
    ROW_BLANK,
    ROW_SECTION(2), ROW_BLANK, 9, 10, ROW_BLANK,
    ROW_SECTION(3), ROW_BLANK, 11, 12, 13, 14, 15, 16, 17, 22, 23, 24,
    ROW_BLANK,
    ROW_SECTION(4), ROW_BLANK, 18, 19, 20, ROW_BLANK,
    ROW_SECTION(5), ROW_BLANK,
    ROW_QR(0, 0), ROW_QR(0, 1), ROW_QR(0, 2), ROW_QR(0, 3), ROW_QR(0, 4),
    ROW_BLANK,
    ROW_SECTION(6), ROW_BLANK,
    ROW_QR(1, 0), ROW_QR(1, 1), ROW_QR(1, 2), ROW_QR(1, 3), ROW_QR(1, 4),
};
#define ROW_COUNT ((uint16_t)sizeof(rows))

#include "sysinfo_state.h"
static struct sysinfo_state g;
#define A (g.api)

static void read_text(uint16_t offset, char *out, uint16_t size)
{
#ifdef ENABLE_K10_ZH
    if (LCD_IS_ENGLISH) offset += TEXT_EN_OFFSET;
#endif
    A->asset_read(offset, out, size);
}

static uint64_t divide(uint32_t n, uint32_t d)
{
    return A->uidivmod(n, d);
}

/* The resident formatter (API level 3). One local stub keeps every call a
 * plain bl: the service lies past the ldr immediate range of the table. */
__attribute__((noinline))
static char *put_u32(char *out, uint32_t value)
{
    out = A->append_u32(out, value);
    *out = '\0';
    return out;
}

static char *put_char(char *out, char value)
{
    *out++ = value;
    *out = '\0';
    return out;
}

static char *put_2digits(char *out, uint32_t value)
{
    if (value < 10u)
        out = put_char(out, '0');
    return put_u32(out, value);
}

static char *put_text(char *out, const char *text)
{
    uint8_t length = 0u;
    while (*text && length++ < 10u)
        *out++ = *text++;
    *out = '\0';
    return out;
}

static char *put_hex32(char *out, uint32_t value)
{
    for (int8_t shift = 28; shift >= 0; shift -= 4) {
        const uint8_t digit = (uint8_t)((value >> shift) & 0x0Fu);
        *out++ = (char)(digit < 10u ? '0' + digit : 'A' + digit - 10);
    }
    *out = '\0';
    return out;
}

static uint8_t text_length(const char *text)
{
    uint8_t length = 0;
    while (text[length])
        length++;
    return length;
}

#ifdef ENABLE_K10_ZH
#define refresh_power(s) A->sysinfo_collect(s, 1)
#define refresh_memory(s) A->sysinfo_collect(s, 2)
#define refresh_temperature(s) A->sysinfo_collect(s, 3)
#define load_system_info(s) A->sysinfo_collect(s, 0)
#else
#include "sysinfo_collect.h"
#endif

__attribute__((noinline, noclone))
static void format_size(char *out, uint32_t bytes, uint32_t total)
{
    uint64_t qr = divide(bytes, 1024u);
    out = put_u32(out, (uint32_t)qr);
    out = put_char(out, '.');
    out = put_u32(out, (uint32_t)divide((uint32_t)(qr >> 32) * 10u, 1024u));
    if (total != 0u) {
        out = put_char(out, '/');
        out = put_u32(out, (uint32_t)divide(total, 1024u));
    }
    put_char(out, 'K');
}

static char *format_pair(char *out, uint16_t value, uint16_t total)
{
    out = put_u32(out, value);
    out = put_char(out, '/');
    return put_u32(out, total);
}

static void format_voltage(char *out, uint16_t millivolts)
{
    const uint64_t qr = divide(millivolts, 1000u);
    out = put_u32(out, (uint32_t)qr);
    out = put_char(out, '.');
    const uint32_t hundredths =
        (uint32_t)divide((uint32_t)(qr >> 32), 10u);
    if (hundredths < 10u)
        out = put_char(out, '0');
    out = put_u32(out, hundredths);
    put_char(out, 'V');
}

static void format_uptime(char *out)
{
    uint32_t seconds = (uint32_t)divide(A->ticks_ms(), 1000u);
    uint64_t qr = divide(seconds, 60u);
    const uint32_t second = (uint32_t)(qr >> 32);
    qr = divide((uint32_t)qr, 60u);
    const uint32_t minute = (uint32_t)(qr >> 32);
    const uint32_t hour = (uint32_t)qr;

    out = put_u32(out, hour);
    out = put_char(out, ':');
    out = put_2digits(out, minute);
    out = put_char(out, ':');
    put_2digits(out, second);
}

static char *put_build_date(char *out, const char *date)
{
    *out++ = date[4] == ' ' ? '0' : date[4];
    *out++ = date[5];
    *out++ = ' ';
    *out++ = date[0];
    *out++ = date[1];
    *out++ = date[2];
    *out++ = ' ';
    *out++ = date[9];
    *out++ = date[10];
    *out = '\0';
    return out;
}

static void format_item_value(uint8_t item, char *out)
{
    switch (item) {
    case 0:  put_text(out, g.core.edition); break;
    case 1: {
        const char *version = g.core.version;
        while (*version && *version != ' ')
            version++;
        if (*version == ' ')
            version++;
        put_text(out, version);
        break;
    }
    case 2:  put_build_date(out, g.core.build_date); break;
    case 3:  put_text(out, g.core.build_time); break;
    case 4:  put_text(out, g.core.build_commit); break;
    case 5:  format_size(out, g.core.flash_used, g.core.flash_total); break;
    case 6:  format_size(out, g.core.ram_used, g.core.ram_total); break;
    case 7:
        out = put_u32(out, g.core.cpu_mhz);
        out = put_char(out, 'M');
        out = put_char(out, 'H');
        put_char(out, 'z');
        break;
    case 8:
        out = put_char(out, 'A');
        out = put_char(out, 'B');
        out = put_char(out, 'I');
        out = put_u32(out, A->abi_major);
        out = put_char(out, '/');
        out = put_char(out, 'A');
        out = put_char(out, 'P');
        out = put_char(out, 'I');
        put_u32(out, A->api_level);
        break;
    case 9: {
        const uint64_t qr = divide(g.core.battery_voltage, 100u);
        out = put_u32(out, (uint32_t)qr);
        out = put_char(out, '.');
        const uint8_t decimals = (uint8_t)(qr >> 32);
        if (decimals < 10u) out = put_char(out, '0');
        out = put_u32(out, decimals);
        out = put_char(out, 'V');
        out = put_char(out, ' ');
        out = put_u32(out, g.core.battery_percent);
        put_char(out, '%');
        break;
    }
    case 10: {
        const uint8_t type = g.core.battery_type < 6u ? g.core.battery_type : 5u;
        read_text(T_BATTERY + type * T_BATTERY_STRIDE, out,
                      T_BATTERY_STRIDE);
        break;
    }
    case 11: format_pair(out, g.channels_used, 1024u); break;
    case 12: format_pair(out, g.lists_used, 24u); break;
    case 13: put_u32(out, g.channels_hf); break;
    case 14: put_u32(out, g.channels_vhf); break;
    case 15: put_u32(out, g.channels_uhf); break;
    case 16: put_u32(out, g.channels_air); break;
    case 17: put_u32(out, g.channels_other); break;
    case 18: put_hex32(out, g.core.uid[0]); break;
    case 19: put_hex32(out, g.core.uid[1]); break;
    case 20: put_hex32(out, g.core.uid[2]); break;
    case 21: format_uptime(out); break;
    case 22: format_pair(out, g.channels_am, g.channels_fm); break;
    case 23: format_pair(out, g.channels_wide, g.channels_narrow); break;
    case 24: format_pair(out, g.channels_ctcss, g.channels_dcs); break;
    case 25: put_hex32(out, g.core.cpuid); break;
    case 26:
        if (!g.core.temperature_valid) {
            out = put_char(out, '-');
            out = put_char(out, '-');
        } else if (g.core.temperature < 0) {
            out = put_char(out, '-');
            out = put_u32(out, (uint32_t)-g.core.temperature);
        } else {
            out = put_u32(out, (uint32_t)g.core.temperature);
        }
        put_char(out, 'C');
        break;
    case 27: read_text(T_CPU, out, T_CPU_LEN); break;
    case 28:
        read_text(T_RESET + g.core.reset_source * T_RESET_STRIDE, out,
                      T_RESET_STRIDE);
        break;
    case 29: put_hex32(out, g.core.silicon_rev); break;
    case 30:
        read_text(T_CLOCK + g.core.clock_source * T_CLOCK_STRIDE, out,
                      T_CLOCK_STRIDE);
        break;
    case 31:
        read_text(T_RDP + g.core.rdp_state * T_RDP_STRIDE, out,
                      T_RDP_STRIDE);
        break;
    case 32:
        if (g.core.vdd_valid)
            format_voltage(out, g.core.vdd_mv);
        else {
            out = put_char(out, '-');
            put_char(out, '-');
        }
        break;
    case 33:
        read_text(T_BOR + g.core.bor_state * T_BOR_STRIDE, out,
                      T_BOR_STRIDE);
        break;
    case 34: read_text(T_HW_FLASH, out, T_HW_FLASH_LEN); break;
    case 35:
        read_text(T_BOOT + g.core.boot_mode * T_BOOT_STRIDE, out,
                      T_BOOT_STRIDE);
        break;
    case 36:
        read_text(T_WDG + (g.core.option_modes & 1u) * T_WDG_STRIDE, out,
                      T_WDG_STRIDE);
        break;
    case 37:
        if (g.core.flash_wait_states <= 2u) {
            out = put_u32(out, g.core.flash_wait_states);
            out = put_char(out, ' ');
            out = put_char(out, 'W');
            put_char(out, 'S');
        } else {
            out = put_char(out, '-');
            put_char(out, '-');
        }
        break;
    case 38:
        read_text(T_WDG + ((g.core.option_modes >> 1) & 1u) * T_WDG_STRIDE,
                      out, T_WDG_STRIDE);
        break;
    case 39:
        read_text(T_NRST + ((g.core.option_modes >> 2) & 1u) * T_NRST_STRIDE,
                      out, T_NRST_STRIDE);
        break;
    case 40:
        read_text(T_IWDG_STOP + ((g.core.option_modes >> 4) & 1u) *
                      T_IWDG_STOP_STRIDE, out, T_IWDG_STOP_STRIDE);
        break;
    case 41:
#ifdef APP_K10
        put_text(out, LCD_STR("UNPROBED", "未探测"));
#else
        read_text(T_SPI_FLASH, out, T_SPI_FLASH_LEN);
#endif
        break;
    case 42: format_size(out, g.core.ram_free_now, 0u); break;
    case 43: format_size(out, g.core.ram_free_min, 0u); break;
    case 44: format_size(out, g.core.stack_used_max, 0u); break;
    default: *out = '\0'; break;
    }
    out[10] = '\0';
}

#ifdef ENABLE_K10_ZH
/* A native 12-pixel title and two 16-pixel data rows fit the 56-pixel body.
 * QR entries keep their original five LCD pages and scroll as one entry. */
static bool visible_entry(uint8_t row)
{
    return row != ROW_BLANK && ((row & 0xf0u) != 0x40u || !(row & 7u));
}

static void draw_status_zh(void)
{
    A->status_clear();
    A->print_tiny("SYS INFO", 2, 1, true, true);
    A->draw_battery();
    A->blit_status();
}

static void draw_zh(void)
{
    char text[32], value[24];
    A->display_clear();
    draw_status_zh();
    unsigned first = g.scroll / ROW_HEIGHT;
    if ((rows[first] & 0xf0u) == 0x40u) {
        unsigned off = (rows[first] & 8u) ? QR_WIKI : QR_CODE;
        for (unsigned i=0; i<5; i++)
            A->asset_read(off + i*QR_WIDTH, A->fb[i+1]+QR_X, QR_WIDTH);
    } else {

        refresh_memory(&g);
        unsigned y=0;
        for (unsigned i=first; i<g.row_count && y<=42; i++) {
            unsigned item = rows[i];
            if (!visible_entry(item)) continue;
            if ((item & 0xf0u)==0x40u) break;
            if (item & 0x80u) {
                read_text(T_SECTION+(item&0x7fu)*T_SECTION_STRIDE,text,T_SECTION_STRIDE);
                A->ui_text_at(text,2,0,y,6);
            } else {
                read_text(T_KEY+item*T_KEY_STRIDE,text,T_KEY_STRIDE);
                format_item_value(item,value);
                A->ui_text_at(text,1,0,y,6);
                A->ui_text_at(value,67,0,y,6);
            }
            y+=14;
        }
    }
    A->blit_full();
}

static void navigate_zh(int8_t direction)
{
    int i = (int)(g.target/ROW_HEIGHT) + direction;
    while (i>=0 && i<g.row_count && !visible_entry(rows[i])) i+=direction;
    if (i>=0 && i<g.row_count) {
        g.target = g.scroll = i*ROW_HEIGHT;
        g.dirty = true;
    }
}
#endif
static void draw_tiny_capsule(const char *text, uint8_t line, bool status)
{
    const uint8_t end = (uint8_t)(2u + text_length(text) * 4u);
    A->print_inverse(text, 2u, line, status, true, end);
}

static void draw_section_capsule(const char *text, uint8_t line, bool close_top)
{
    const uint8_t start = 2u;
    const uint8_t end = (uint8_t)(start + text_length(text) * 7u + 1u);

    A->print_normal(text, start, 0u, line);
    A->fb[line][start - 1u] ^= 0x7Fu;
    for (uint8_t x = start; x < end; x++)
        A->fb[line][x] ^= 0xFFu;

    if (line != 0u) {
        for (uint8_t x = 1u; x < 127u; x += 2u)
            A->fb[line - 1u][x] |= 0x08u;
        for (uint8_t x = start; x < end; x++)
            A->fb[line - 1u][x] ^= 0x80u;
    }
    A->fb[line][end] ^= 0x7Fu;

    if (line == 0u && close_top) {
        /* Move the complete nine-pixel capsule into the visible area. Every
         * section is followed by a blank row, which receives its last pixel. */
        for (uint8_t x = start - 1u; x <= end; x++) {
            const uint8_t body = A->fb[0][x];
            A->fb[0][x] = (uint8_t)(body << 1);
            A->fb[1][x] |= body >> 7;
        }
        for (uint8_t x = start; x < end; x++)
            A->fb[0][x] |= 0x01u;
    }
}

static void draw_row(uint16_t row, uint8_t line, char *text, bool close_top)
{
    const uint8_t definition = rows[row];
    if (definition == ROW_BLANK)
        return;

    if (definition & 0x80u) {
        const uint8_t section = definition & 0x7Fu;
        read_text(T_SECTION + section * T_SECTION_STRIDE, text,
                      T_SECTION_STRIDE);
        draw_section_capsule(text, line, close_top);
        return;
    }

    if ((definition & 0xF0u) == 0x40u) {
        const uint16_t qr = (definition & 0x08u) ? QR_WIKI : QR_CODE;
        const uint8_t page = definition & 0x07u;
        A->asset_read(qr + (uint16_t)page * QR_WIDTH,
                      &A->fb[line][QR_X], QR_WIDTH);
        return;
    }

    char *value = text + 12u;
    read_text(T_KEY + definition * T_KEY_STRIDE, text, T_KEY_STRIDE);
    format_item_value(definition, value);
    draw_tiny_capsule(text, line, false);
    A->print_normal(value, VALUE_X, 0u, line);
}

static void shift_frame(uint8_t pixels, const uint8_t *next_row)
{
    for (uint8_t line = 0u; line < VISIBLE_ROWS; line++) {
        for (uint8_t x = 0u; x < 128u; x++) {
            const uint8_t next = line + 1u < VISIBLE_ROWS
                ? A->fb[line + 1u][x] : next_row[x];
            A->fb[line][x] = (uint8_t)((A->fb[line][x] >> pixels) |
                                      (next << (ROW_HEIGHT - pixels)));
        }
    }
}

static void draw_status(void)
{
#ifdef ENABLE_K10_ZH
    if (!LCD_IS_ENGLISH) { draw_status_zh(); return; }
#endif
    char title[T_TITLE_LEN];

    A->status_clear();
    read_text(T_TITLE, title, T_TITLE_LEN);
    draw_tiny_capsule(title, 0u, true);
    A->draw_battery();
    A->blit_status();
}

static void draw(void)
{
#ifdef ENABLE_K10_ZH
    if (!LCD_IS_ENGLISH) { draw_zh(); return; }
#endif
    char text[32];
    uint8_t next_row[128];
    const uint16_t first = g.scroll / ROW_HEIGHT;
    const uint8_t phase = (uint8_t)(g.scroll & (ROW_HEIGHT - 1u));

    if (first <= RAM_FREE_LAST_ROW &&
        first + VISIBLE_ROWS > RAM_FREE_FIRST_ROW)
        refresh_memory(&g);

    draw_status();

    if (phase != 0u) {
        A->display_clear();
        const uint16_t next = first + VISIBLE_ROWS;
        if (next < g.row_count)
            draw_row(next, 0u, text, false);
        for (uint8_t x = 0u; x < 128u; x++)
            next_row[x] = A->fb[0][x];
    }

    A->display_clear();
    for (uint8_t visible = 0; visible < VISIBLE_ROWS; visible++) {
        const uint16_t row = first + visible;
        if (row >= g.row_count)
            break;
        draw_row(row, visible, text, phase == 0u && visible == 0u);
    }
    if (phase != 0u)
        shift_frame(phase, next_row);
    A->blit_full();
}

static void navigate(int8_t direction)
{
#ifdef ENABLE_K10_ZH
    if (!LCD_IS_ENGLISH) { navigate_zh(direction); return; }
#endif
    const int32_t maximum = (int32_t)(g.row_count - VISIBLE_ROWS) * ROW_HEIGHT;
    int32_t target = (int32_t)g.target + (int32_t)direction * SCROLL_STEP;
    if (target < 0)
        target = 0;
    if (target > maximum)
        target = maximum;
    g.target = (uint16_t)target;
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api)
{
    A = api;
    load_system_info(&g);
    g.row_count = ROW_COUNT;
#ifdef ENABLE_K10_ZH
    if (!LCD_IS_ENGLISH) g.target = g.scroll = ROW_HEIGHT;
#endif
    g.running = true;
    g.dirty = true;
    A->backlight_on();

    uint8_t previous = APP_KEY_INVALID;
    uint8_t battery_ticks = 0;
    uint16_t repeat_ms = 0u;
    while (g.running) {
        const uint8_t key = A->get_key();
        if (key == APP_KEY_SAVER) {
            previous = APP_KEY_INVALID;
            repeat_ms = 0u;
            g.suspended = true;
        } else if (key == APP_KEY_WAKE) {
            previous = APP_KEY_INVALID;
            repeat_ms = 0u;
            g.suspended = false;
            refresh_power(&g);
            refresh_temperature(&g);
            battery_ticks = 0u;
            g.dirty = true;
        } else if (key == APP_KEY_INVALID) {
            previous = key;
            repeat_ms = 0u;
        } else if (key != previous) {
            const int8_t direction = (key == APP_KEY_DOWN) - (key == APP_KEY_UP);
            A->backlight_on();
            if (key == APP_KEY_EXIT)
                g.running = false;
            else if (direction != 0)
                navigate(direction);
            else if (key != APP_KEY_PTT)
                A->play_tone(500u, 60u);
            previous = key;
            repeat_ms = direction != 0 ? NAV_REPEAT_DELAY_MS : 0u;
        } else {
            const int8_t direction = (key == APP_KEY_DOWN) - (key == APP_KEY_UP);
            if (direction != 0) {
                if (repeat_ms > INPUT_TICK_MS) {
                    repeat_ms -= INPUT_TICK_MS;
                } else {
                    A->backlight_on();
                    navigate(direction);
                    repeat_ms = NAV_REPEAT_MS;
                }
            }
        }

        if (!g.suspended) {
            if (g.scroll < g.target) {
                g.scroll += SCROLL_FRAME_STEP;
                g.dirty = true;
            }
            if (g.scroll > g.target) {
                g.scroll -= SCROLL_FRAME_STEP;
                g.dirty = true;
            }
            if (g.dirty) { draw(); g.dirty = false; }
        }

        A->delay_ms(INPUT_TICK_MS);
        if (!g.suspended && ++battery_ticks >= 67u) {
            const uint16_t first = g.scroll / ROW_HEIGHT;
            battery_ticks = 0u;
            refresh_power(&g);
            if ((first <= UPTIME_ROW &&
                 first + VISIBLE_ROWS > UPTIME_ROW) ||
                (first <= RAM_FREE_LAST_ROW &&
                 first + VISIBLE_ROWS > RAM_FREE_FIRST_ROW) ||
                (first <= BATTERY_LEVEL_ROW &&
                 first + VISIBLE_ROWS > BATTERY_LEVEL_ROW))
                g.dirty = true;
            else
                draw_status();
        }
        A->backlight_update();
    }
}
