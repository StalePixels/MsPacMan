/* The sprites: everyone in the maze, the acts, the title and the signs. 4 bits for a
 * pixel, and all the pictures are in pattern RAM from the start. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "sprite/sprite.h"
#include "game.h"

#define MIRRORED      0x08
#define GROUP(n)      ((n) << 4)
#define GROUP_WHITE   6             /* scared, near the end */

#define MAZE_LEFT     2             /* the window of a maze: pixel 4 */
#define SIGN          SPRITES_DRAWN /* the pattern of the sign */

/* The place on the screen for a place of the original, for 16 x 16 pixels. */
#define PUT_X(x)      (((uint16_t)(x) * 5 >> 2) - 3)
#define PUT_Y(y)      ((uint8_t)(((uint16_t)(y) * 5 >> 2) + 1))

static uint8_t *next;
static uint8_t used;

static void sprites_begin(void)
{
    while (picture_ready)               /* the last one is still to go */
        ;
    next = sprite_bytes;
    used = 0;
}

static void sprite(uint16_t x, uint8_t y, uint8_t n, uint8_t group, uint8_t turn)
{
    if (used == SPRITES)
        return;
    ++used;
    *next++ = (uint8_t)x;
    *next++ = y;
    *next++ = GROUP(group) | turn | ((uint8_t)(x >> 8) & 1);
    *next++ = 0xC0 | n >> 1;
    *next++ = 0x80 | (n & 1 ? 0x40 : 0);
}

static void sprites_end(void)
{
    /* A sprite that is off has its five bytes too. */
    for (; used != SPRITES; ++used) {
        next[3] = 0x40;
        next += 5;
    }
    picture_ready = 1;
}

/* At the right edge of a maze, the part that is over it shows at the left, as in the
 * original. */
static uint8_t wraps;

static void around(uint16_t x, uint8_t y, uint8_t n, uint8_t group, uint8_t turn)
{
    sprite(x, y, n, group, turn);
    if (wraps && x > 298)
        sprite(x - 310, y, n, group, turn);
}

void *view_start(void)
{
    ZXN_WRITE_MMU3(PAGE_ART + 3);
    sp_spr_4bpp_pattern_upload(0, SPRITES_DRAWN, SP_PTR(WIN_B));
    sp_spr_transparency_set(0xE0);
    view_none();
    return 0;
}

/* The window of the sprites, in pairs of pixels. */
static void window(uint8_t left, uint8_t right)
{
    wraps = left == MAZE_LEFT;
    sp_spr_clip_set(left, right, 0, 255);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_ENABLE_SPRITES_CLIPING_OVER_BORDER |
                      RSLS_LAYER_PRIORITY_SLU | 0x40);
}

void *view_none(void)
{
    sprites_begin();
    sprites_end();
    return 0;
}

/* ---- one character ---- */

/* Her mouth, or his, goes with the way: closed, half open, open, half open. */
static void eater(uint8_t first, uint16_t x, uint8_t y, int8_t dx, int8_t dy, uint8_t phase)
{
    static const uint8_t mouths[4] = { 0, 1, 2, 1 };
    uint8_t n = first + mouths[phase & 3];

    if (dx)
        around(x, y, n, GROUP_LADY, dx < 0 ? MIRRORED : 0);
    else
        around(x, y, n + (dy < 0 ? 3 : 6), GROUP_LADY, 0);
}

static uint8_t look(int8_t dx, int8_t dy)
{
    if (dx)
        return dx > 0 ? 0 : 1;
    return dy < 0 ? 2 : 3;
}

/* ---- in the maze ---- */

static uint16_t between(uint8_t was, uint8_t now)
{
    int16_t from;
    int8_t d;

    if (!pass_part)
        return (uint16_t)now * 5 >> 2;
    d = now - was;
    if (d > 4 || d < -4)                /* it came round the edge */
        return (uint16_t)now * 5 >> 2;
    from = (int16_t)was * 5 + (int16_t)((int16_t)d * 5 * (pass_part >> 2)) / 64;
    return (uint16_t)from >> 2;
}

static void someone(uint8_t n)
{
    const who_t *w = who + n;
    uint16_t x = between(w->x_was, w->x) - 3;
    uint8_t y = (uint8_t)between(w->y_was, w->y) + 1, level;

    if (n == LADY) {
        eater(SP_LADY, x, y, w->dx, w->dy, (uint8_t)(w->x + w->y) >> 1);
        return;
    }
    if (n == FRUIT) {
        level = players[turn].level;
        around(x, y, SP_FRUIT + (level > 7 ? 7 : level) - 1, GROUP_FRUIT, 0);
        return;
    }
    level = (uint8_t)passes >> 3 & 1;
    if (w->flags & F_EYES)
        around(x, y, SP_EYES + look(w->dx, w->dy), GROUP_EYES, 0);
    else if ((w->flags & F_SCARED) && !(w->flags & F_HOUSE))
        around(x, y, SP_SCARED + level, mode & M_FLASH ? GROUP_WHITE : GROUP_SCARED, 0);
    else if (w->flags & F_SCARED)       /* scared in the house, with its own shape */
        around(x, y, SP_SCARED + level, mode & M_FLASH ? GROUP_WHITE : GROUP_SCARED, 0);
    else
        around(x, y, SP_GHOST + (level << 2) + look(w->dx, w->dy), GROUP_GHOST + n - 1, 0);
}

static void bottom(void)
{
    uint8_t n, k = view_lives;
    uint16_t x = 8;

    if (k > 6)
        k = 6;
    for (; k; --k, x += 22)
        sprite(x, 238, SP_LADY + 1, GROUP_LADY, MIRRORED);
    k = players[turn].level;
    if (k > 7)
        k = 7;
    x = 296;
    for (n = 0; n != k; ++n, x -= 20)
        sprite(x, 238, SP_FRUIT + n, GROUP_FRUIT, 0);
}

/* The energizers are where their colour is and where something is left of them. */
static void energizers(void)
{
    const uint8_t *c;
    uint8_t row, side, col, n = (uint8_t)passes >> 2 & 3;

    if (n == 3)
        n = 1;
    if (pellets_hidden)
        return;
    ZXN_WRITE_MMU2(PAGE_FIELD);
    for (side = 0; side != 2; ++side) {
        col = side ? 29 : 2;
        c = colour + 32 + col;
        for (row = 1; row != 23; ++row, c += 32)
            if (*c == power_colour && field[((uint16_t)row << 8) + 4 * 32 + col])
                sprite(PUT_X(col << 3), PUT_Y(row << 3), SP_POWER + n, GROUP_POWER, 0);
    }
}

void *view_play(void)
{
    uint8_t n;

    window(MAZE_LEFT, 157);
    sprites_begin();
    if (view_signed)
        sprite(PUT_X(who[event_who].x), PUT_Y(who[event_who].y), SIGN, GROUP_POWER, 0);
    if (view_people) {
        if (!view_signed)
            someone(LADY);
        for (n = GHOST4; n != 255; --n)
            if (who[n].on && !(view_signed && n == event_who))
                someone(n);
    }
    energizers();
    bottom();
    sprites_end();
    return 0;
}

/* She turns: down, left, up, right, and so on. */
void *view_spin(uint8_t step)
{
    const who_t *w = who + LADY;
    uint16_t x = PUT_X(w->x);
    uint8_t y = PUT_Y(w->y);

    window(MAZE_LEFT, 157);
    sprites_begin();
    switch (step & 3) {
    case 0: around(x, y, SP_LADY + 7, GROUP_LADY, 0); break;
    case 1: around(x, y, SP_LADY + 1, GROUP_LADY, MIRRORED); break;
    case 2: around(x, y, SP_LADY + 4, GROUP_LADY, 0); break;
    case 3: around(x, y, SP_LADY + 1, GROUP_LADY, 0); break;
    }
    energizers();
    bottom();
    sprites_end();
    return 0;
}

/* ---- the signs: the numbers of the original, with a dark line around them ---- */

#define SIGNS_GHOST   0xCACB        /* 2 characters and a colour for each */
#define SIGNS_FRUIT   0xCE67

BANK_ARRAY(uint8_t, sign, 128);
BANK_ARRAY(uint8_t, bits, 10 * 18);

void *view_sign(void)
{
    uint16_t at;
    uint8_t n, k, x, y, v, c, light;
    const uint8_t *g, *b;
    uint8_t *to = sign;

    if (event_who == FRUIT) {
        n = players[turn].level;
        at = SIGNS_FRUIT + (n > 7 ? 7 : n) * 3 - 3;
        light = 5;
    } else {
        at = SIGNS_GHOST + (uint8_t)(caught - 1) * 3;
        light = 2;
    }
    memset(bits, 0, 10 * 18);
    for (n = 0; n != 2; ++n) {
        c = orig8(at + n);
        g = ORIG(O_FONT + (uint16_t)c * 8);
        for (y = 0; y != 8; ++y) {
            v = *g++;
            for (k = 0; k != 8; ++k, v <<= 1)
                bits[(uint16_t)(y + 1) * 18 + (n << 3) + k + 1] = v & 0x80 ? 1 : 0;
        }
    }
    memset(sign, 0, 128);
    to += 3 * 8;
    for (y = 0; y != 10; ++y) {
        b = bits + (uint16_t)y * 18 + 1;
        for (x = 0; x != 16; ++x, ++b) {
            v = 0;
            if (*b)
                v = light + (y < 4 ? 2 : y < 7 ? 1 : 0);
            else if (b[-1] || b[1] || (y && b[-18]) || (y < 9 && b[18]))
                v = 1;
            if (x & 1)
                *to++ |= v;
            else
                *to = v << 4;
        }
    }
    sp_spr_4bpp_pattern_upload(SIGN, 1, sign);
    return 0;
}

/* ---- the acts ---- */

#define WAIT_X        24

void *view_act(void)
{
    const actor_t *a = actors;
    uint8_t n, y, wave = (uint8_t)act_passes >> 3 & 1;
    uint16_t x;

    window(18, 141);                    /* between the curtains */
    sprites_begin();
    if (act_kiss)
        sprite(PUT_X(120), PUT_Y(28), SP_STORK + 5, GROUP_STORK, 0);
    for (n = 0; n != 4; ++n, ++a) {
        if (!a->on)
            continue;
        x = PUT_X(a->x);
        y = PUT_Y(a->y);
        if (act_junior && n == 1) {
            sprite(x, y, SP_JUNIOR + wave, GROUP_JUNIOR, MIRRORED);
            continue;
        }
        if (act_number == 3 && n > 1) {     /* they wait, clear of the curtain */
            eater(n == 2 ? SP_PACMAN : SP_LADY, x + WAIT_X, y, 1, 0, 1);
            continue;
        }
        switch (a->base) {
        case O_PACMAN:
        case O_LADY:
            if (act_kiss)               /* face to face */
                eater(a->base == O_LADY ? SP_LADY : SP_PACMAN, x, y, n ? 1 : -1, 0, act_kiss);
            else
                eater(a->base == O_LADY ? SP_LADY : SP_PACMAN, x, y, a->dx, a->dy, (uint8_t)(a->x + a->y) >> 2);
            break;
        case O_GHOST:
            sprite(x, y, SP_GHOST + (wave << 2) + look(a->dx, a->dy), n == 1 ? GROUP_GHOST : GROUP_GHOST + 3, 0);
            break;
        case O_STORK:
            sprite(x - 8, y, SP_STORK + (wave << 1), GROUP_STORK, 0);
            sprite(x + 8, y, SP_STORK + 1 + (wave << 1), GROUP_STORK, 0);
            break;
        case O_JUNIOR:                  /* the bundle jumps along the ground */
            y -= (uint8_t)(a->x & 7) < 4 ? a->x & 3 : 3 - (a->x & 3);
        case O_BUNDLE:
            sprite(x - (a->dy || a->base == O_JUNIOR ? 0 : 10), y + (a->dy || a->base == O_JUNIOR ? 0 : 7), SP_STORK + 4, GROUP_STORK, 0);
            break;
        }
    }
    sprites_end();
    return 0;
}

/* ---- the title: they run behind her to the right, and then before her to the left ---- */

void *view_parade(void)
{
    static uint16_t at;
    uint8_t n, wave;
    uint16_t x;

    if (++at == 960)
        at = 0;
    wave = (uint8_t)at >> 3 & 1;
    window(7, 152);
    sprites_begin();
    if (at < 480) {
        eater(SP_LADY, x = at, 69, 1, 0, (uint8_t)at >> 2);
        for (n = 0; n != 4; ++n)
            if (x > 40 + n * 20 && x - 40 - n * 20 < 320)
                sprite(x - 40 - n * 20, 69, SP_GHOST + (wave << 2), GROUP_GHOST + 3 - n, 0);
    } else {
        x = 960 - at;
        for (n = 0; n != 4; ++n)
            if (x > 160 - 20 * n && x - 160 + n * 20 < 320)
                sprite(x - 160 + n * 20, 69, SP_SCARED + wave, GROUP_SCARED, 0);
        if (x > 40 && x < 360)
            eater(SP_LADY, x - 40, 69, -1, 0, (uint8_t)at >> 2);
    }
    sprites_end();
    return 0;
}
