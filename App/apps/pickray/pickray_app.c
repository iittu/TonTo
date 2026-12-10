/* Pickray: the console game juego_de_la_nave.c as an F4HWN V7 overlay app.
 *
 * Same screens, texts and rules as the console game, with the radio's keys:
 *   2  insert the box's number in the pointer's column
 *   5  take the bottom number of the pointer's column into the box
 *   4 and 6  move the pointer
 *   *  scan: fire the ray
 *   1  back (controls, tutorial, menus)
 *   UP / DOWN choose, MENU confirms, EXIT leaves the app
 * The top 4 scores are kept in the app's config; they are listed under
 * TUTORIAL > PUNTUACIONES, once a score is registered.
 * Numbers are 1..3, 0 is empty, and each column stacks from the top row down.
 * Random numbers: xorshift32, seeded from the radio's state (see seed_rng).
 * Texts, the tutorial's steps and maps are in the asset blob (gen_assets.py).
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../app_api.h"
#include "pickray_text_ids.h"             /* the texts, and where the tutorial's steps and maps are */

/* Host tests only: the map's row count when a map is on the screen, else 0.
 * Empty on the radio. */
#ifndef PK_MAP_SHOWN
#define PK_MAP_SHOWN(n) ((void)0)
#endif

#define PK_MARK     4            /* a cell the ray removes: drawn as '*' */
#define MAXX        6u           /* largest map: 6 x 6 */
#define CELL_W      14           /* pixels per column */
#define ROW_H       6            /* pixels per map row */
#define MAP_Y       8            /* top of the map, frame buffer rows */
#define RAY_MS      600u         /* the ray removes one cell per step */
#define STOP_SCORE  100000000u   /* above this the score stops growing */

#define PK_NOKEY    0xFFu        /* a tutorial step with no key to show */
#define PK_BOX_RAY  0xFEu        /* a tutorial step whose box shows '*' */

#define K_INSERT    APP_KEY_2
#define K_LEFT      APP_KEY_4
#define K_EXTRACT   APP_KEY_5
#define K_RIGHT     APP_KEY_6
#define K_FIRE      APP_KEY_STAR
#define K_BACK      APP_KEY_1
#define IS_UP(k)    ((k) == APP_KEY_UP)
#define IS_DOWN(k)  ((k) == APP_KEY_DOWN)
/* The small helpers are called from many places: kept as one copy each (smaller code). */
#define NOINLINE    __attribute__((noinline))

/* The warnings' texts are consecutive in the asset blob, in this order: the
 * text of message m is TX_MSG_PICK + (m - M_PICK), and TX_NONE for M_NONE. */
enum { M_NONE, M_PICK, M_NOSEL, M_NOSPACE, M_MOVES, M_BOXFULL, M_LINE, M_BONUS };

static const app_api_t *A;
static uint32_t rng, rayT, score;
static uint32_t best[4];               /* the top 4 scores, highest first; 0 = empty */
static int moves;
static uint8_t quit, games, prevKey, size, cx, held, msg, rayOn, rayN, ctrlSeen, tutSeen;
static uint8_t menuSel;                /* the pointer of the menu on the screen; kept when it comes back */
static uint8_t g[MAXX][MAXX];          /* g[row][col]: 0 empty, 1..3 number, PK_MARK */
static char tbuf[48], *tline2;         /* a text record: line 1 and line 2 */
/* One scratch line, used in turn: the status line (drawn first), the box and the
 * prompt, a menu item, a number. Longest: "MOVIMIENTOS RESTANTES " + 2 digits. */
static char sbuf[26];

/* The compiler may turn this byte loop back into a call to memset; keep it a loop. */
__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memset(void *d, int c, size_t n) {
    uint8_t *p = d;
    while (n--)
        *p++ = (uint8_t)c;
    return d;
}

/* ---- random numbers ---- */

static uint32_t rnd(void) {            /* xorshift32; the top bits are the good ones */
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static uint32_t fmix(uint32_t h) {
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

/* Seed from the radio's state, not from time: the RX frequency, the RSSI noise,
 * the battery voltage (when the Labs info is there) and the games so far.
 * The app API has no temperature reading. */
static void seed_rng(void) {
    uint32_t s = fmix(A->rx_freq() ^ ((uint32_t)(uint16_t)A->rssi_dbm() << 16) ^ rng);
    if (A->sys_battery_voltage)
        s = fmix(s ^ (uint32_t)*A->sys_battery_voltage);
    s = fmix(s ^ ((uint32_t)games * 0x9E3779B9u));
    if (!s)
        s = 0x2545F491u;
    rng = s;
    for (uint8_t i = 0; i < 16; i++)
        rnd();
}

/* ---- keys, text and screens ---- */

static NOINLINE uint8_t pressed(void) {         /* a key press once, not while it is held */
    const uint8_t k = A->get_key();
    if (k == APP_KEY_INVALID || k >= APP_KEY_SAVER) {
        prevKey = APP_KEY_INVALID;
        return APP_KEY_INVALID;
    }
    if (k == prevKey)
        return APP_KEY_INVALID;
    prevKey = k;
    return k;
}

static void ray_step(void);

/* A key press, or APP_KEY_INVALID after one ray step (the caller redraws). */
static uint8_t wait_event(void) {
    for (;;) {
        if (rayOn && (A->ticks_ms() - rayT) >= RAY_MS) {
            rayT = A->ticks_ms();
            ray_step();
            return APP_KEY_INVALID;
        }
        const uint8_t k = pressed();
        if (k != APP_KEY_INVALID)
            return k;
        A->delay_ms(20);
    }
}

static char *put(char *p, const char *s) {
    while ((*p = *s++))
        p++;
    return p;
}

static NOINLINE void load(uint16_t id) {        /* text record id -> tbuf, tline2 */
    char *bar = tbuf;
    const uint16_t n = A->asset_read((uint16_t)(id * 48u), tbuf, 47);
    tbuf[n] = 0;
    while (*bar && *bar != '|')
        bar++;
    if (*bar) {
        *bar = 0;
        tline2 = bar + 1;
    } else {
        tline2 = bar;
    }
}

static NOINLINE void line(const char *s, uint8_t y) {
    if (s && *s)
        A->print_tiny(s, 2, y, false, true);
}

static void text2(uint16_t id, uint8_t y) {   /* two lines, y and y + 8 */
    load(id);
    line(tbuf, y);
    line(tline2, (uint8_t)(y + 8));
}

static void item(uint16_t id, bool on, uint8_t y) {   /* a menu line with the pointer */
    load(id);
    char *p = put(sbuf, on ? "> " : "  ");
    put(p, tbuf);
    line(sbuf, y);
}

static NOINLINE void begin(void) {
    PK_MAP_SHOWN(0);
    A->display_clear();
    A->status_clear();
}

static NOINLINE void end_screen(void) {          /* the frame and the status line (the game's moves) */
    A->blit_full();
    A->blit_status();
    A->backlight_update();
}

/* Waits ms. With keys, the presses are read and 1 is returned when the user
 * leaves (EXIT quits the app, 1 goes back); without, they are ignored. */
static uint8_t wait_ms(uint32_t ms, uint8_t keys) {
    const uint32_t t0 = A->ticks_ms();
    for (;;) {
        if (keys) {
            const uint8_t k = pressed();
            if (k == APP_KEY_EXIT) {
                quit = 1;
                return 1;
            }
            if (k == K_BACK)
                return 1;
        }
        if ((A->ticks_ms() - t0) >= ms)
            return 0;
        A->delay_ms(20);
    }
}
#define grace(ms) ((void)wait_ms((ms), 0))

/* The top 4 scores are kept in the app's config as the 16 bytes of best[] (the
 * radio is little-endian). A missing config reads as an empty board, and erased
 * flash (all 0xFF) as an empty slot. */
static void board_load(void) {
    uint8_t i;
    for (i = 0; i < 4; i++)
        best[i] = 0;
    A->cfg_load((uint8_t *)best, 16);
    for (i = 0; i < 4; i++)
        if (best[i] == 0xFFFFFFFFu)
            best[i] = 0;
}

static void board_save(void) {
    A->cfg_save((const uint8_t *)best, 16);
}

/* The game's score goes on the board. Returns true when it beats a best that
 * was already there (the first score on an empty board is not a record). */
static bool register_score(void) {
    const bool rec = best[0] != 0 && score > best[0];
    uint8_t i = 0, j;
    while (i < 4 && best[i] >= score)
        i++;
    if (i < 4) {
        for (j = 3; j > i; j--)
            best[j] = best[j - 1];
        best[i] = score;
        board_save();
    }
    return rec;
}

/* ---- the map ---- */

static int col_x(uint8_t n, uint8_t j) {        /* left edge of column j, centred */
    return 64 - (int)n * 7 + (int)j * CELL_W;
}

static void draw_map(uint8_t n) {
    char c[2] = { 0, 0 };
    for (uint8_t i = 0; i < n; i++) {
        for (uint8_t j = 0; j < n; j++) {
            const uint8_t v = g[i][j];
            if (!v)
                continue;
            c[0] = (char)(v == PK_MARK ? '*' : '0' + v);
            A->print_tiny(c, (uint8_t)(col_x(n, j) + 5), (uint8_t)(MAP_Y + i * ROW_H), false, true);
        }
    }
    const int px = col_x(n, cx) + 6;
    const int py = MAP_Y + n * ROW_H + 1;
    A->draw_line(A->fb, (int16_t)px, (int16_t)py, (int16_t)px, (int16_t)(py + 3), true);
    A->draw_line(A->fb, (int16_t)(px - 2), (int16_t)(py + 3), (int16_t)(px + 2), (int16_t)(py + 3), true);
}

/* The base screen: status bar, top text, map, pointer and box. No blit here. */
static void draw_base(uint16_t top, const char *st, uint8_t n, uint8_t prompt) {
    PK_MAP_SHOWN(n);
    if (st)
        A->print_tiny(st, 2, 1, true, true);
    if (top != TX_NONE) {
        load(top);
        line(tbuf, 0);
    }
    draw_map(n);
    const int by = MAP_Y + n * ROW_H + 6;
    char *p = put(sbuf, "CAJA ");
    if (held == PK_BOX_RAY || rayOn)
        *p++ = '*';
    else if (held)
        *p++ = (char)('0' + held);
    else
        *p++ = '-';
    *p = 0;
    A->print_tiny(sbuf, 2, (uint8_t)by, false, true);
    if (prompt != PK_NOKEY) {
        p = put(sbuf, "---> ");
        *p++ = (prompt == APP_KEY_STAR) ? '*' : (char)('0' + prompt);
        *p = 0;
        A->print_tiny(sbuf, 56, (uint8_t)by, false, true);
    }
}

/* ---- the game's rules ---- */

static int bottom(uint8_t c) {                   /* lowest number of column c, -1 if none */
    for (int i = (int)size - 1; i >= 0; i--)
        if (g[i][c])
            return i;
    return -1;
}

static uint8_t count(uint8_t c) {                /* numbers in column c */
    uint8_t k = 0;
    for (uint8_t i = 0; i < size; i++)
        if (g[i][c])
            k++;
    return k;
}

static void gen_map(void) {                      /* random 0..3 per cell, stacked from the top */
    for (uint8_t j = 0; j < size; j++) {
        uint8_t tmp[MAXX], k = 0;
        for (uint8_t i = 0; i < size; i++) {
            const uint8_t v = (uint8_t)(rnd() >> 30);
            if (v)
                tmp[k++] = v;
        }
        for (uint8_t i = 0; i < size; i++)
            g[i][j] = (i < k) ? tmp[i] : 0u;
    }
}

static void fire(void) {                         /* marks the bottom run of the pointer's column */
    int r = bottom(cx);
    if (r < 0) {
        msg = M_LINE;
        return;
    }
    const uint8_t v = g[r][cx];
    while (r >= 0 && g[r][cx] == v) {
        g[r][cx] = PK_MARK;
        r--;
    }
    rayOn = 1;
    rayN = 0;
    rayT = A->ticks_ms();
}

/* One step of the ray: removes one marked cell. When none is left, the ray is
 * over and the moves and the score are settled, as in the console game. */
static void ray_step(void) {
    int r = (int)size - 1;
    rayN++;
    while (r >= 0 && g[r][cx] != PK_MARK)
        r--;
    if (r >= 0) {
        g[r][cx] = 0;
        return;
    }
    rayOn = 0;
    moves += (int)rayN - 10;
    if (score < STOP_SCORE)
        score *= rayN;
    if ((int)rayN * 4 > (int)size * 3) {         /* bonus: more than 3/4 of the map */
        msg = M_BONUS;
        if (score < STOP_SCORE)
            score *= 2u;
    }
    rayN = 0;
}

static void move(int d) {
    const int c = (int)cx + d;
    if (c < 0 || c >= (int)size)
        return;
    cx = (uint8_t)c;
    moves--;
    score++;
}

static void extract(void) {                      /* the box must be empty */
    if (held) {
        msg = M_BOXFULL;
        return;
    }
    const int r = bottom(cx);
    if (r < 0) {
        msg = M_PICK;
        return;
    }
    held = g[r][cx];
    g[r][cx] = 0;
}

static void insert(void) {                       /* on top of the column's numbers */
    if (!held) {
        msg = M_NOSEL;
        return;
    }
    const uint8_t c = count(cx);
    if (c >= size) {
        msg = M_NOSPACE;
        return;
    }
    g[c][cx] = held;
    held = 0;
}

static void try_fire(void) {
    if (moves < 5) {
        msg = M_MOVES;
        return;
    }
    if (held) {
        msg = M_BOXFULL;
        return;
    }
    fire();
}

/* ---- screens ---- */

/* start = 0: from the menu, 1 or MENU goes back. start = 1: after the size, any
 * key goes on, but only after 2 s, so the player can read the controls. */
static void controls_screen(uint8_t start) {
    if (!start)
        ctrlSeen = 1;
    for (;;) {
        begin();
        for (uint8_t i = 0; i < 6; i++) {
            load((uint16_t)(TX_CTRL_0 + i));
            line(tbuf, (uint8_t)(i * 8));
        }
        load(start ? TX_CTRL_CONT : TX_CTRL_6);
        line(tbuf, 48);
        end_screen();
        if (start)
            grace(2000);
        const uint8_t k = wait_event();
        if (k == APP_KEY_EXIT) {
            quit = 1;
            return;
        }
        if (start || k == K_BACK || k == APP_KEY_MENU)
            return;
    }
}

/* The top 4 scores, as "1. 403" and so on, until 1 (or MENU or EXIT). */
static void board_screen(void) {
    uint8_t i, k;
    char *p;
    begin();
    load(TX_BOARD_TITLE);
    line(tbuf, 0);
    for (i = 0; i < 4 && best[i]; i++) {
        sbuf[0] = (char)('1' + i);
        sbuf[1] = '.';
        sbuf[2] = ' ';
        p = A->append_u32(sbuf + 3, best[i]);
        *p = 0;
        line(sbuf, (uint8_t)(12 + i * 8));
    }
    load(TX_BOARD_HELP);
    line(tbuf, 46);
    end_screen();
    for (;;) {
        k = wait_event();
        if (k == APP_KEY_EXIT) {
            quit = 1;
            return;
        }
        if (k == K_BACK || k == APP_KEY_MENU)
            return;
    }
}

/* The automatic tutorial: the 32 screens of eltutorial(), each for its time. */
static void auto_tutorial(void) {
    uint8_t st[5];                             /* map, cur, box, prompt, tenms of this screen */
    for (uint8_t i = 0; i < PK_TUT_COUNT; i++) {
        A->asset_read((uint16_t)(PK_STEP_OFF + i * 5), st, 5);
        for (uint8_t r = 0; r < 3; r++)        /* the map: 3 rows of 3 cells */
            A->asset_read((uint16_t)(PK_MAP_OFF + st[0] * 9 + r * 3), g[r], 3);
        cx = st[1];
        held = st[2];
        begin();
        draw_base(TX_TUT_HEAD, NULL, 3, st[3]);
        load((uint16_t)(TX_TUT_1 + i));
        line(tbuf, 38);
        line(tline2, 46);
        end_screen();
        if (wait_ms((uint32_t)st[4] * 100u, 1))
            return;
    }
}

/* A list of items with the pointer, the console game's menus: UP and DOWN
 * choose, MENU returns the item (0..n-1), EXIT leaves the app (MENU_EXIT), and 1
 * returns MENU_BACK when back is set. The item texts are consecutive from first,
 * the first on row y0 and 10 rows apart. The help text is two lines at helpY. */
#define MENU_BACK 0xFEu
#define MENU_EXIT 0xFFu
static uint8_t choose(uint16_t help, uint8_t helpY, uint8_t n, uint16_t first, uint8_t y0, uint8_t back) {
    uint8_t i, k;
    for (;;) {
        begin();
        text2(help, helpY);
        for (i = 0; i < n; i++)
            item((uint16_t)(first + i), menuSel == i, (uint8_t)(y0 + 10 * i));
        end_screen();
        k = wait_event();
        if (k == APP_KEY_EXIT) {
            quit = 1;
            return MENU_EXIT;
        }
        if (back && k == K_BACK)
            return MENU_BACK;
        if (IS_UP(k)) {
            if (menuSel)
                menuSel--;
        } else if (IS_DOWN(k)) {
            if (menuSel + 1 < n)
                menuSel++;
        } else if (k == APP_KEY_MENU) {
            return menuSel;
        }
    }
}

/* Controles / Como jugar / Puntuaciones (the last one only with a score). */
static void sub_menu(void) {
    menuSel = 0;
    for (;;) {
        const uint8_t m = choose(TX_SUB_HELP, 0, best[0] ? 3 : 2, TX_SUB_CONTROLS, 24, 1);
        if (m == MENU_EXIT || m == MENU_BACK)
            return;
        if (m == 0) {
            controls_screen(0);
        } else if (m == 1) {
            tutSeen = 1;
            auto_tutorial();
        } else {
            board_screen();
        }
        if (quit)
            return;
    }
}

/* Map size 3..6, typed with the number keys, then MENU. 0 = leave the app. */
static uint8_t ask_size(void) {
    uint8_t typed = 0, bad = 0;
    for (;;) {
        begin();
        if (bad) {
            text2(TX_SIZE_BAD, 4);
        } else {
            load(TX_SIZE_TITLE);
            line(tbuf, 4);
        }
        load(TX_SIZE_HINT);
        line(tbuf, 20);
        char *p = put(sbuf, "TAMANO ");
        if (typed)
            p = A->append_u32(p, typed);
        *p = 0;
        line(sbuf, 34);
        end_screen();
        bad = 0;
        const uint8_t k = wait_event();
        if (k == APP_KEY_EXIT) {
            quit = 1;
            return 0;
        }
        if (k <= APP_KEY_9) {
            if (typed < 10)
                typed = (uint8_t)(typed * 10 + k);
        } else if (k == APP_KEY_MENU) {
            if (typed >= 3 && typed <= MAXX)
                return typed;
            bad = 1;
            typed = 0;
        }
    }
}

/* "No has visto el tutorial, quieres verlo?" Si / No. 1 = yes. */
static uint8_t ask_tut(void) {
    menuSel = 0;
    return choose(TX_ASK_TUT, 8, 2, TX_YES, 30, 0) == 0;
}

static void game(void) {
    uint8_t k;
    gen_map();
    cx = 0;
    held = 0;
    moves = 8 * (int)size - 2;
    score = 1;
    msg = M_NONE;
    rayOn = 0;
    rayN = 0;

    while (moves >= 0) {
        load(TX_STATUS);
        char *p = put(sbuf, tbuf);
        p = A->append_i32(p, moves);
        *p = 0;
        begin();
        draw_base(msg ? (uint16_t)(TX_MSG_PICK + msg - M_PICK) : (uint16_t)TX_NONE, sbuf, size, PK_NOKEY);
        end_screen();

        k = wait_event();
        if (k == APP_KEY_INVALID)
            continue;
        if (k == APP_KEY_EXIT) {
            quit = 1;
            return;
        }
        if (rayOn)
            continue;                            /* no keys while the ray runs */
        msg = M_NONE;
        if (k == K_LEFT)
            move(-1);
        else if (k == K_RIGHT)
            move(1);
        else if (k == K_EXTRACT)
            extract();
        else if (k == K_INSERT)
            insert();
        else if (k == K_FIRE)
            try_fire();
    }

    /* the moves are gone: the score, then after 2 s any key goes back to the menu */
    const bool rec = register_score();
    begin();
    load(TX_SCORE);
    char *p = put(sbuf, tbuf);
    p = A->append_u32(p, score);
    *p = 0;
    line(sbuf, 20);
    if (rec) {
        load(TX_NEW_RECORD);
        line(tbuf, 30);
    }
    end_screen();
    grace(2000);
    if (wait_event() == APP_KEY_EXIT)
        quit = 1;
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api) {
    A = api;
    rng = 1u;
    quit = 0;
    games = 0;
    prevKey = APP_KEY_INVALID;
    size = 4;
    cx = 0;
    held = 0;
    msg = M_NONE;
    rayOn = 0;
    rayN = 0;
    moves = 0;
    score = 1;
    rayT = 0;
    ctrlSeen = 0;
    tutSeen = 0;
    board_load();
    seed_rng();
    A->backlight_on();

    for (;;) {                                   /* the main menu, as in the console game */
        menuSel = 0;
        const uint8_t m = choose(TX_MENU_HELP, 0, 2, TX_MENU_START, 24, 0);   /* 0 Iniciar, 1 Tutorial */
        if (m == MENU_EXIT)
            return;
        if (m == 1) {
            sub_menu();
            if (quit)
                return;
            continue;
        }
        /* Iniciar: the size, the question about the tutorial (not after the
         * tutorial or the controls were opened from the menu), the controls. */
        size = ask_size();
        if (quit || !size)
            return;
        if (!tutSeen && !ctrlSeen) {
            tutSeen = 1;
            if (ask_tut())
                auto_tutorial();
            if (quit)
                return;
        }
        controls_screen(1);
        if (quit)
            return;
        games++;
        seed_rng();
        game();                                  /* then back to the menu, or the app ends on EXIT */
        if (quit)
            return;
    }
}
