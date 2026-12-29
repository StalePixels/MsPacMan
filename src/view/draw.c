/* The picture on Layer 2: whole scenes, the maze, texts.
 *
 * Layer 2 has 320 x 256 pixels in columns: pixel x, y is at y of the 256 bytes x. A cell
 * of the original, 8 x 8, is 10 x 10 here: row r starts at y = 10r + 4, and column c at
 * x = 10c - 5. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <compress/zx7.h>

#include "layer2/layer2.h"
#include "palette/palette.h"
#include "game.h"

#define CELL          10
#define CELL_X(c)     ((uint16_t)(c) * CELL - 5)
#define CELL_Y(r)     ((uint8_t)((r) * CELL + 4))

/* Indexes, as tools/art has them */
#define TEXT_WHITE     1             /* 3 of each, from light to dark */
#define TEXT_YELLOW    4
#define TEXT_CYAN      7
#define TEXT_GREEN     10
#define TEXT_RED       13
#define WALLS         18
#define WALLS_N       14
#define DOOR          32
#define DOT           35
#define BULBS         240

#define PALETTE_STAGE 5
#define PALETTE_TITLE 4
#define PALETTE_SPRITES 6

BANK_ARRAY(uint8_t, colours, 512);      /* a palette, 9 bits */
BANK_ARRAY(uint8_t, kinds, 256);        /* the wall picture for the 8 cells around it */
#define WALL_ROW      34
BANK_ARRAY(uint8_t, walls, 25 * WALL_ROW);      /* 1: a wall. Row r, column c is at r + 1 rows, c */
BANK_ARRAY(uint8_t, glyph, 8);
BANK_ARRAY(uint8_t, tile, 100);

static uint8_t *column(uint16_t x)
{
    ZXN_WRITE_MMU2(PAGE_L2 + (uint8_t)(x >> 5));
    return SP_PTR(WIN_A | (uint16_t)((uint8_t)x & 31) << 8);
}

static void box(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t index)
{
    for (; w; --w, ++x)
        memset(column(x) + y, index, h);
}

/* ---- colours ---- */

static void colours_load(uint8_t select, uint8_t first, uint8_t n)
{
    const uint8_t *p = colours + ((uint16_t)first << 1);

    ZXN_NEXTREGA(REG_PALETTE_CONTROL, select);
    ZXN_NEXTREGA(REG_PALETTE_INDEX, first);
    do {
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    } while (--n);
}

static void palette_take(uint8_t n)
{
    art_read(4, ART_PALETTES + (uint16_t)n * 512, colours, 512);
}

static void dark(void)
{
    uint8_t n = 0;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    do {
        ZXN_NEXTREG(REG_PALETTE_VALUE_16, 0);
        ZXN_NEXTREG(REG_PALETTE_VALUE_16, 0);
    } while (--n);
}

void *draw_start(void)
{
    dark();
    palette_take(PALETTE_SPRITES);
    colours_load(RPC_SELECT_SPRITES_PALETTE_0, 0, 0);
    art_read(4, ART_KINDS, kinds, 256);
    /* sp_l2_mode_set and sp_l2_show are in page boot, which this bank cannot call. */
    ZXN_NEXTREG(REG_LAYER_2_CONTROL, SP_L2_MODE_320);
    sp_l2_320_clip_set(0, 319, 0, 255);
    IO_LAYER_2_CONFIG = 0x02;
    return 0;
}

/* ---- whole scenes ---- */

#define SCENE_PARTS   20                /* the packed streams of the scenes */
BANK_ARRAY(uint16_t, lengths, SCENE_PARTS);

static void scene_light(uint8_t palette)
{
    palette_take(palette);
    colours_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, 0);
}

void *draw_scene(uint8_t n)
{
    uint16_t from = SCENE_PARTS * 2;
    uint8_t k, page;

    dark();
    art_read(ART_SCENES, 0, (uint8_t *)lengths, SCENE_PARTS * 2);
    for (k = 0; k != n * 10; ++k)
        from += lengths[k];
    n *= 10;
    for (k = 0; k != 10; ++k) {
        page = PAGE_L2 + k;
        art_read(ART_SCENES, from, stream, lengths[n + k]);
        from += lengths[n + k];
        ZXN_WRITE_MMU2(page);
        dzx7_standard(stream, SP_PTR(WIN_A));
        sound_fill();
    }
    if (n)
        scene_light(PALETTE_STAGE);     /* the title waits for its logo */
    return 0;
}

/* ---- the maze ---- */

static uint8_t is_wall(uint8_t row, uint8_t col)
{
    return walls[(uint16_t)(row + 1) * WALL_ROW + col];
}

/* The door is above the middle of the house. In maze 4 closed cells have its colour too. */
#define DOOR_ROW      10
#define DOOR_LEFT     13
#define DOOR_RIGHT    18

static uint8_t is_door(uint8_t row, uint8_t col, uint8_t c)
{
    return row == DOOR_ROW && col >= DOOR_LEFT && col <= DOOR_RIGHT && c == door_colour;
}

static void walls_find(void)
{
    uint8_t row, col, c, *to;
    const uint8_t *from = colour + 32;

    ZXN_WRITE_MMU2(PAGE_FIELD);
    memset(walls, 0, 25 * WALL_ROW);
    for (row = 1; row != 23; ++row) {
        to = walls + (uint16_t)(row + 1) * WALL_ROW;
        ++from;
        ++to;
        for (col = 1; col != 32; ++col) {
            c = *from++;
            *to++ = c & 0x40 || is_door(row, col, c) ? 0 : 1;
        }
    }
}

static void wall_draw(uint8_t row, uint8_t col)
{
    const uint8_t *p = walls + (uint16_t)row * WALL_ROW + col - 1;
    uint8_t bits = 0, k;
    uint16_t x = CELL_X(col), n;

    if (p[0]) bits = 1;
    if (p[1]) bits |= 2;
    if (p[2]) bits |= 4;
    p += WALL_ROW;
    if (p[0]) bits |= 8;
    if (p[2]) bits |= 16;
    p += WALL_ROW;
    if (p[0]) bits |= 32;
    if (p[1]) bits |= 64;
    if (p[2]) bits |= 128;
    n = (uint16_t)maze * WALL_KINDS + kinds[bits];
    k = 0;
    while (n >= 80) {
        n -= 80;
        ++k;
    }
    ZXN_WRITE_MMU3(PAGE_ART + k);
    p = SP_PTR(WIN_B) + n * 100;
    for (k = CELL; k; --k, p += CELL)
        memcpy(column(x++) + CELL_Y(row), p, CELL);
}

static const uint8_t dot_room[16] = {
    DOT + 1, DOT + 1, DOT + 1, DOT, DOT + 1, DOT + 2, DOT + 1, DOT, DOT + 1, DOT + 1, DOT + 1, DOT, DOT, DOT, DOT, DOT
};
BANK_TABLE(uint8_t, dot);

/* A dot with its middle at x of the original, between two pixels. */
static void dot_draw(uint8_t row, uint16_t x)
{
    const uint8_t *p = dot;
    uint8_t n, y = CELL_Y(row) + 3;

    x = (x * 5 >> 2) - 5 - 2;
    for (n = 4; n; --n, p += 4)
        memcpy(column(x++) + y, p, 4);
}

/* The dots that start in this cell. In the original a dot is 2 pixels, most often the
 * last of one cell and the first of the next. */
static void cell_dots(uint8_t row, uint8_t col)
{
    const uint8_t *p;
    uint8_t b, x = col << 3;

    ZXN_WRITE_MMU2(PAGE_FIELD);
    if (colour[(uint16_t)row * 32 + col] != dot_colour)
        return;
    p = field + ((uint16_t)row << 8) + 3 * 32 + col;
    b = p[0] | p[32];
    if ((b & 0xC0) == 0xC0)
        dot_draw(row, x + 1);
    if ((b & 3) == 3)
        dot_draw(row, x + 7);
    else if (b & 1)
        dot_draw(row, (uint16_t)x + 8);
}

void *draw_maze(void)
{
    uint8_t row, col;
    uint16_t x;

    dark();
    for (x = 0; x != 320; ++x)
        memset(column(x), FLOOR, 256);
    walls_find();
    for (row = 1; row != 23; ++row) {
        for (col = 1; col != 32; ++col)
            if (is_wall(row, col))
                wall_draw(row, col);
            else {
                cell_dots(row, col);
                ZXN_WRITE_MMU2(PAGE_FIELD);
                if (is_door(row, col, colour[(uint16_t)row * 32 + col])) {
                    box(CELL_X(col), CELL_Y(row) + 3, CELL, 1, DOOR + 1);
                    box(CELL_X(col), CELL_Y(row) + 4, CELL, 2, DOOR);
                    box(CELL_X(col), CELL_Y(row) + 6, CELL, 1, DOOR + 2);
                }
            }
        sound_fill();
    }
    draw_panel();
    scene_light(maze);
    return 0;
}

void *draw_gone(void)
{
    uint8_t row = gone_row, col = gone_col, n;

    if (gone_power)                     /* the big ones are sprites */
        return 0;
    for (n = col - 1; n != col + 2; ++n)
        if (n && n < 32 && !is_wall(row, n))
            box(CELL_X(n), CELL_Y(row) + 3, CELL, 4, FLOOR);
    for (n = col - 2; n != col + 2; ++n)
        if (n && n < 32 && !is_wall(row, n))
            cell_dots(row, n);
    return 0;
}

void *draw_white(uint8_t white)
{
    static const uint8_t grey[WALLS_N * 2] = {
        0x24, 1, 0x24, 1, 0x49, 0, 0x49, 0, 0x6D, 1, 0x6D, 1, 0x92, 0, 0x92, 0,
        0xB6, 1, 0xB6, 1, 0xDB, 0, 0xFF, 1, 0xFF, 1, 0xDB, 0
    };

    palette_take(maze);
    if (white)
        memcpy(colours + WALLS * 2, grey, WALLS_N * 2);
    colours_load(RPC_SELECT_LAYER_2_PALETTE_0, WALLS, WALLS_N);
    return 0;
}

/* ---- texts ---- */

static const uint8_t ink_of_room[8] = { TEXT_WHITE, TEXT_CYAN, TEXT_RED, TEXT_RED, TEXT_GREEN, TEXT_CYAN, TEXT_YELLOW, TEXT_WHITE };
BANK_TABLE(uint8_t, ink_of);

/* A character of the original's font, 8 x 8 in its cell: light above, a shadow below. */
static void letter(uint8_t c, uint16_t x, uint8_t y, uint8_t ink, uint8_t board)
{
    uint8_t i, k, bits, before = 0, *to;

    memcpy(glyph, ORIG(O_FONT + (uint16_t)c * 8), 8);
    if (x > 311)
        return;
    for (i = 128; i; i >>= 1, ++x) {
        to = column(x) + y;
        if (board != BOARD_NONE)
            memset(to, board, 9);
        for (k = 0; k != 8; ++k) {
            bits = glyph[k];
            if (bits & i)
                to[k] = ink ? ink + (k > 4) + (k > 2) : 0;
            else if (ink && k && before && (glyph[k - 1] & before))
                to[k] = 0;
        }
        if (ink && before && (glyph[7] & before))
            to[8] = 0;
        before = i;
    }
}

static uint8_t row_y(uint8_t row) { return row ? CELL_Y(row) + 1 : 3; }

void *draw_text(void)
{
    uint16_t at = text_at;
    uint8_t n, c, ink = ink_of[orig8(at + text_n) & 7];

    for (n = 0; n != text_n; ++n) {
        c = orig8(at++);
        if (c || text_board != BOARD_NONE)
            letter(c, CELL_X(text_col + n) + 1, row_y(text_row), ink, text_board);
    }
    return 0;
}

void *draw_blank(void)
{
    box(CELL_X(text_col), CELL_Y(text_row), text_n * CELL, CELL, FLOOR);
    return 0;
}

/* ---- the panel ---- */

static uint16_t shown[3];
static uint8_t top_board;

static const uint16_t tens_room[5] = { 10000, 1000, 100, 10, 1 };
BANK_TABLE(uint16_t, tens);

static void number(uint16_t n, uint8_t col)
{
    uint8_t k, d;

    for (k = 0; k != 5; ++k) {
        for (d = 1; n >= tens[k]; ++d)
            n -= tens[k];
        letter(d, CELL_X(col + k) + 1, 3, TEXT_WHITE, top_board);
    }
}

void *draw_scores(void)
{
    if (players[0].score != shown[0])
        number(shown[0] = players[0].score, 5);
    if (high_score != shown[1])
        number(shown[1] = high_score, 15);
    if (players[1].score != shown[2])
        number(shown[2] = players[1].score, 26);
    return 0;
}

/* The top row is the same in all mazes. */
void *draw_panel(void)
{
    uint8_t col;

    top_board = FLOOR;
    for (col = 1; col != 32; ++col)
        letter(orig8(O_MAZES + col), CELL_X(col) + 1, 3, TEXT_WHITE, FLOOR);
    shown[0] = shown[1] = shown[2] = 0;
    draw_scores();
    return 0;
}

void *draw_up(void)
{
    uint8_t col = turn ? 22 : 1, n;

    for (n = 0; n != 3; ++n, ++col)
        letter(pellets_hidden ? 0 : orig8(O_MAZES + col), CELL_X(col) + 1, 3, TEXT_WHITE, FLOOR);
    return 0;
}

/* ---- the title ---- */

#define LOGO_CELLS    0xDB8C        /* 4 rows of 32 characters, each row with its colour */
#define LOGO_FONT     0x62C8
#define LOGO_W        288
#define LOGO_H        36
#define LOGO_X        16
#define LOGO_Y        31

BANK_ARRAY(uint8_t, logo, 34 * 34);     /* 256 x 32 pixels, with a rim of nothing */

BANK_ARRAY(uint8_t, left, 34);          /* a column of the logo, 1 or 0, and the next one */
BANK_ARRAY(uint8_t, right, 34);

static void logo_column(uint8_t x, uint8_t *to)
{
    const uint8_t *from = logo + 1 + (x >> 3);
    uint8_t bit = 128 >> (x & 7), n;

    for (n = 34; n; --n, from += 34)
        *to++ = *from & bit ? 1 : 0;
}

/* The original's logo, 9/8 as large. A pixel is on when more than half of what is below
 * it is. */
static void logo_draw(void)
{
    uint8_t row, col, k, y, sx = 0, fx = 0, fy, v, on, up;
    uint16_t x;
    const uint8_t *g, *a, *b;
    uint8_t *to;

    memset(logo, 0, 34 * 34);
    for (row = 0; row != 4; ++row)
        for (col = 0; col != 32; ++col) {
            k = orig8(LOGO_CELLS + (uint16_t)row * 33 + col);
            g = ORIG(LOGO_FONT + (uint16_t)k * 8);
            to = logo + (uint16_t)((row << 3) + 1) * 34 + col + 1;
            for (k = 8; k; --k, to += 34)
                *to = *g++;
        }
    for (x = 0; x != LOGO_W; ++x) {
        logo_column(sx, left);
        if (sx != 255)
            logo_column(sx + 1, right);
        else
            memset(right, 0, 34);
        a = left + 1;
        b = right + 1;
        fy = 0;
        up = 0;
        for (y = 0; y != LOGO_H; ++y) {
            v = a[0] + a[1] + b[0] + b[1];
            if (v == 4)
                on = 1;
            else {
                on = 0;
                if (v) {
                    v = 0;
                    if (a[0])
                        v = (9 - fx) * (9 - fy);
                    if (a[1])
                        v += (9 - fx) * fy;
                    if (b[0])
                        v += fx * (9 - fy);
                    if (b[1])
                        v += fx * fy;
                    if (v > 40)
                        on = 1;
                }
            }
            if (on) {
                column(LOGO_X + x + 2)[LOGO_Y + y + 2] = 0;     /* the next columns paint over it */
                to = column(LOGO_X + x) + LOGO_Y + y;
                *to = !up ? TEXT_WHITE : y < 14 ? TEXT_YELLOW : y < 27 ? TEXT_YELLOW + 1 : TEXT_YELLOW + 2;
            }
            up = on;
            fy += 8;
            if (fy >= 9) {
                fy -= 9;
                ++a;
                ++b;
            }
        }
        fx += 8;
        if (fx >= 9) {
            fx -= 9;
            ++sx;
        }
    }
}

typedef struct { uint8_t row, n; uint16_t at; } line_t;
static const line_t menu_room[10] = {
    { 9, 15, 0xDC10 }, { 11, 12, 0xDC20 }, { 12, 15, 0xDC2D }, { 13, 12, 0xDC3D }, { 14, 18, 0xDC4A },
    { 16, 19, 0xDC5D }, { 17, 19, 0xDC71 }, { 19, 13, 0xDC85 }, { 20, 14, 0xDC93 }, { 23, 27, 0xDCC2 }
};
BANK_TABLE(line_t, menu);
#define MENU_COL      7
#define BAR_W         194U          /* 19 cells, and 2 pixels at each side */

/* A line of the menu: green on the board, or dark on a green bar. */
static void menu_line(uint8_t n, uint8_t chosen)
{
    const line_t *l = menu + n;
    uint8_t k, c, y = CELL_Y(l->row);

    box(CELL_X(MENU_COL) - 2, y, BAR_W, CELL, chosen ? TEXT_GREEN + 1 : TITLE_BOARD);
    if (chosen)
        box(CELL_X(MENU_COL) - 2, y, BAR_W, 1, TEXT_GREEN);
    for (k = 0; k != l->n; ++k) {
        c = orig8(l->at + k);
        if (c)
            letter(c, CELL_X(MENU_COL + k) + 1, y + 1, chosen ? 0 : TEXT_GREEN, BOARD_NONE);
    }
}

static uint8_t bar_control, bar_players;

void *draw_menu(void)
{
    uint8_t n;

    if (bar_control != control) {
        bar_control = control;
        for (n = 0; n != 4; ++n)
            menu_line(n + 1, n == control);
    }
    if (bar_players != menu_players) {
        bar_players = menu_players;
        menu_line(5, menu_players == 1);
        menu_line(6, menu_players == 2);
    }
    return 0;
}

void *draw_title(void)
{
    logo_draw();
    draw_panel();
    menu_line(0, 0);
    menu_line(7, 0);
    menu_line(8, 0);
    bar_control = bar_players = 255;
    draw_menu();
    text_at = menu[9].at;
    text_n = menu[9].n;
    text_row = 22;
    text_col = 3;
    text_board = BOARD_NONE;
    draw_text();
    scene_light(PALETTE_TITLE);
    return 0;
}

void *draw_bulbs(void)
{
    static const uint8_t light[6] = { 0xFE, 1, 0xF4, 0, 0xA8, 0 };
    static uint8_t first;
    uint8_t n, k;

    if (++first == 3)
        first = 0;
    ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, BULBS);
    for (n = 0; n != 3; ++n) {
        k = n + first;
        if (k >= 3)
            k -= 3;
        k <<= 1;
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, light[k]);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, light[k + 1]);
    }
    return 0;
}

/* ---- the clapperboard ---- */

#define CLAPPER_X     58
#define CLAPPER_Y     38
#define BEHIND_W      186               /* the board and the name of the act */

/* What is behind the board goes to a page of its own, and comes back from there. */
static void behind(uint8_t back, uint8_t n)
{
    uint16_t x = CLAPPER_X;
    uint8_t *at = SP_PTR(WIN_B), *to;

    ZXN_WRITE_MMU3(PAGE_BEHIND);
    for (; n; --n, ++x, at += CLAPPER_H) {
        to = column(x) + CLAPPER_Y;
        if (back)
            memcpy(to, at, CLAPPER_H);
        else
            memcpy(at, to, CLAPPER_H);
    }
}

#define NAME_ROW      6
#define NAME_COL      15

void *draw_clapper(uint8_t n)
{
    static const uint16_t names[3] = { 0xD377, 0xD7D9, 0xDA90 };
    static const uint8_t names_n[3] = { 9, 9, 6 };
    static uint8_t taken;
    uint16_t x = CLAPPER_X, number_at;
    uint8_t k, i, *to, name;
    const uint8_t *p;

    number_at = act_number == 1 ? 0xD381 : act_number == 2 ? 0xD7E3 : 0xDA97;   /* 5 characters */
    name = !taken;
    if (name)
        behind(0, BEHIND_W);
    else
        behind(1, n == CLAPPER_GONE ? BEHIND_W : CLAPPER_W);
    taken = n != CLAPPER_GONE;
    if (!taken)
        return 0;
    ZXN_WRITE_MMU3(PAGE_ART + 5);
    p = SP_PTR(WIN_B) + (uint16_t)n * CLAPPER_W * CLAPPER_H;
    for (k = CLAPPER_W; k; --k, ++x) {
        to = column(x) + CLAPPER_Y;
        for (i = CLAPPER_H; i; --i, ++p, ++to)
            if (*p != 255)
                *to = *p;
    }
    for (k = 0; k != 5; ++k)
        letter(orig8(number_at + k), CLAPPER_X + 5 + k * 9, CLAPPER_Y + 28, TEXT_WHITE, BOARD_NONE);
    if (!name)
        return 0;
    text_at = names[act_number - 1];
    text_n = names_n[act_number - 1];
    text_row = NAME_ROW;
    text_col = NAME_COL;
    text_board = BOARD_NONE;
    draw_text();
    return 0;
}
