/* The rules of one pass: how everyone moves, and what they meet. */
#include "rules.h"

static uint8_t blink;               /* of the energizers */
static uint8_t axes;                /* the keys: 1 left or right, 2 up or down */
static uint8_t goal_x, goal_y;      /* where the fruit leaves */
static uint8_t runs_done;           /* of the main loop, to 100 */
static who_t *w;                    /* the one that moves */

/* ---- the field ---- */

static const uint8_t *cell_colour(uint8_t row, uint8_t col)
{
    return colour + (uint16_t)row * 32 + col;
}

/* x and d less than a cell: a pixel left of 8 comes back at the right edge. */
static uint8_t across(uint8_t x, int8_t d)
{
    x += d;
    if (x < 8)
        x += d < 0 ? -8 : 8;
    return x;
}

/* Tries to put w at x, y. A cell is free when its colour is bright. The door of the
 * house is free for eyes, and for a ghost on its way out. */
static uint8_t place(uint8_t x, uint8_t y)
{
    uint8_t col = x >> 3, n = x & 7 ? 3 : 2;
    const uint8_t *p = cell_colour(y >> 3, col);

    do {
        if (!(p[0] & 0x40)) {
            if (!(w->flags & (F_HOUSE | F_EYES)) || p[0] != door_colour)
                return 0;
        } else if ((y & 7) && !(p[32] & 0x40)) {
            if (!(w->flags & (F_HOUSE | F_EYES)) || p[32] != door_colour)
                return 0;
        }
        if (++col == 32) {
            col = 1;
            p -= 30;
        } else
            ++p;
    } while (--n);
    w->x = x;
    w->y = y;
    return 1;
}

/* The original's picture of someone. Eyes turn only where shift and row are 0, and she
 * meets a ghost only where the two pictures do. 3 bytes in a row for a step to the
 * left or right, 2 for one up or down, a column after the other. */
static void picture(uint8_t scared)
{
    uint8_t plain = w->flags & (F_EYES | F_FRUIT);
    uint16_t p = w->base;

    if (w->dx) {
        w->shift_was = w->shift;
        w->shift = w->x & 7;
        if (!plain)
            p += scared ? 0x280 : w->dx < 0 ? 0 : 0xC0;
        p += (uint16_t)w->shift * 24;
    } else {
        w->row = w->y & 7;
        if (!plain)
            p += (scared ? 0x340 : w->dy < 0 ? 0x180 : 0x200) + ((uint16_t)w->row << 4);
    }
    w->image = p;
}

static void straight(void)
{
    if (place(across(w->x, w->dx), w->y + w->dy)) {
        picture(w->flags & F_SCARED);
        return;
    }
    w->shift_was = w->shift;
    if (w->flags & F_LADY)
        return;
    /* A wall: the other axis, one way or the other. */
    if (w->flags & F_UPDOWN) {
        while (!place(w->x + w->wx, w->y))
            w->wx = -w->wx;
        w->dx = w->wx;
        w->dy = 0;
        w->flags &= ~F_UPDOWN;
    } else {
        while (!place(w->x, w->y + w->wy))
            w->wy = -w->wy;
        w->dy = w->wy;
        w->dx = 0;
        w->flags |= F_UPDOWN;
    }
    picture(w->flags & F_SCARED);
}

static void go_updown(int8_t d)
{
    w->wy = d;
    if (!place(w->x, w->y + d)) {
        straight();
        return;
    }
    w->dy = d;
    w->dx = 0;
    w->flags |= F_UPDOWN;
    picture(w->flags & F_SCARED);
}

static void go_across(int8_t d)
{
    w->wx = d;
    if (!place(across(w->x, d), w->y)) {
        straight();
        return;
    }
    w->dx = d;
    w->dy = 0;
    w->flags &= ~F_UPDOWN;
    picture(w->flags & F_SCARED);
}

#define UP()    go_updown(-(int8_t)w->step)
#define DOWN()  go_updown((int8_t)w->step)
#define LEFT()  go_across(-(int8_t)w->step)
#define RIGHT() go_across((int8_t)w->step)

static uint8_t above_door(void)
{
    return w->y == 0x48 && w->x >= 0x78 && w->x < 0x88;
}

/* ---- how each one thinks ---- */

/* Slow in the tunnels, in the first 3 levels. */
static void tunnel(void)
{
    if (players[turn].level >= 4)
        return;
    w->period = w->x < 0x19 || w->x >= 0xE0 ? 2 : 1;
}

static void in_house(void)
{
    uint8_t out;
    int8_t up = -(int8_t)w->step;

    w->wy = up;
    out = place(w->x, w->y + up);
    w->dx = w->wx;
    if (!out) {
        straight();
        return;
    }
    if (w->y == 0x48)
        w->flags &= ~F_HOUSE;
    w->dy = up;
    w->dx = 0;
    w->flags |= F_UPDOWN;
    picture(0);
}

static void eyes(uint8_t n)
{
    uint16_t home = O_WHO + (uint16_t)(n - 1) * 32;
    uint8_t x = orig8(home), y = orig8(home + 1);

    mode |= M_EYES;
    if (w->x == x && w->y == y) {
        siren_reset();
        mode &= ~M_EYES;
        who_load(n, home);
        w->step = 1;
        w->going = 0xFF;
        w->wx = n >= 3 ? -1 : 1;
        return;
    }
    if (w->flags & F_UPDOWN) {
        if (w->row)
            straight();
        else if (x < w->x)
            LEFT();
        else
            RIGHT();
    } else if (w->shift || (w->y == 0x48 && !above_door()))
        straight();
    else if (y < w->y)
        UP();
    else
        DOWN();
}

static void scared(void)
{
    if (above_door() || (rules_random() & 1))
        straight();
    else if (!(w->flags & F_UPDOWN)) {
        if (who[LADY].y >= w->y)
            UP();
        else
            DOWN();
    } else if (who[LADY].x >= w->x)
        LEFT();
    else
        RIGHT();
}

static uint8_t hunts(uint8_t n, uint8_t r)
{
    return !(r & (n == 1 ? 4 : n == 3 ? 2 : 1));
}

static void hunt(uint8_t n)
{
    uint16_t ways = O_WAYS_IN + maze * 2;
    uint8_t r;

    if (w->y == orig8(ways) || w->y == orig8(ways + 1))
        tunnel();
    if (above_door()) {
        straight();
        return;
    }
    r = rules_random();
    if (n == 2) {                       /* this one goes where chance says */
        if (w->flags & F_UPDOWN) {
            if (r & 1)
                RIGHT();
            else
                LEFT();
        } else if (r & 1)
            DOWN();
        else
            UP();
        return;
    }
    if (!hunts(n, r)) {
        straight();
        return;
    }
    if (!(w->flags & F_UPDOWN)) {
        if (who[LADY].y == w->y)
            straight();
        else if (who[LADY].y < w->y)
            UP();
        else
            DOWN();
    } else if (who[LADY].x == w->x)
        straight();
    else if (who[LADY].x < w->x)
        LEFT();
    else
        RIGHT();
}

static void fruit(void)
{
    if (w->x == goal_x && w->y == goal_y) {
        w->on = 0;
        passes = 0;
        return;
    }
    if (w->y == 0x48) {
        straight();
        return;
    }
    if (w->y != goal_y && (rules_random() & 1)) {
        straight();
        return;
    }
    if (!(w->flags & F_UPDOWN)) {
        if (w->y == goal_y)
            straight();
        else if (goal_y < w->y)
            UP();
        else
            DOWN();
    } else if (goal_x < w->x)
        LEFT();
    else
        RIGHT();
}

static void lady(void)
{
    if (w->wx != w->dx && w->wx && place(across(w->x, w->wx), w->y)) {
        w->dx = w->wx;
        w->dy = 0;
        w->wx = w->wy = 0;
        picture(0);
        return;
    }
    if (w->wy != w->dy && w->wy && place(w->x, w->y + w->wy)) {
        w->dy = w->wy;
        w->dx = 0;
        w->wx = w->wy = 0;
        picture(0);
        return;
    }
    if (axes == 1)
        w->wy = 0;
    else if (axes == 2)
        w->wx = 0;
    straight();
}

static void move(uint8_t n)
{
    w->x_was = w->x;
    w->y_was = w->y;
    w->image_was = w->image;
    if (--w->count)
        return;
    w->count = w->period;
    if (!w->going)
        return;
    if (w->going != 0xFF)
        --w->going;
    w->flags |= F_MOVED;
    if (w->flags & F_LADY)
        lady();
    else if (w->flags & F_FRUIT)
        fruit();
    else if (w->flags & F_HOUSE)
        in_house();
    else if (w->flags & F_SCARED) {
        if (w->flags & F_EYES)
            eyes(n);
        else
            scared();
    } else
        hunt(n);
}

/* ---- what she touches ---- */

/* The dots are pixels of `field`, and she takes them pixel by pixel, as in the
 * original. A dot that is 3 pixels wide counts twice. dots_all has that in it. */

static void take(uint8_t row, uint8_t col)
{
    uint8_t c = *cell_colour(row, col), n;
    uint8_t *p;

    if (c == power_colour) {
        touched |= T_POWER;
        gone_power = 1;
        col &= 0xFE;
        if (col != 2)
            col = (col & 0xFC) | 1;
        p = field + ((uint16_t)row << 8) + col;
        for (n = 8; n; --n) {
            p[0] = p[1] = 0;
            p += 32;
        }
    } else if (c == dot_colour) {
        touched |= T_DOT;
        gone_power = 0;
    } else
        return;
    who[LADY].going = 0;
    gone_row = row;
    gone_col = col;
}

/* 8 pixels of someone on the screen, from column col, in row y. */
static uint8_t seen_at(const who_t *g, uint8_t col, uint8_t y)
{
    uint8_t c = col - (g->x_was >> 3), r = y - g->y_was;

    if (r >= 8 || c >= (g->dx ? 3 : 2))
        return 0;
    return *ORIG(g->image_was + (c << 3) + r);
}

static void lady_touches(void)
{
    uint8_t col, n, y, bits, old, dots, any, seen, i, k, first, last, close;
    const uint8_t *p;
    uint8_t *f;

    w = who + LADY;
    if (!(w->flags & F_MOVED))
        return;
    w->flags &= ~F_MOVED;
    close = 0;
    for (k = FRUIT; k != LADY; ++k)
        if (who[k].on && (uint8_t)(who[k].y_was - w->y + 7) < 15 && (uint8_t)(who[k].x_was - w->x + 24) < 49)
            close = 1;
    col = w->x >> 3;
    p = ORIG(w->image);
    n = 2;
    first = 0;                              /* the rows where it looks for others */
    last = 8;
    if ((w->y_was & 7) != w->row) {
        if ((int8_t)(w->y - w->y_was) < 0)
            first = 1;
        else
            last = 7;
    } else {
        i = w->shift;
        if (i == 8 - w->step && !w->shift_was) {    /* the original leaves out a column */
            p += 8;
            if (++col == 32)
                col = 1;
        } else if (i > w->step)
            n = 3;
    }
    do {
        seen = 0;
        y = w->y;
        f = field + ((uint16_t)(y >> 3) << 8) + ((uint16_t)(y & 7) << 5) + col;
        for (i = 0; i != 8; ++i) {
            bits = *p++;
            dots = *f;
            if (bits & dots) {
                if (!seen) {
                    seen = 1;
                    take(y >> 3, col);
                    if (gone_power)
                        dots = 0;
                }
                *f &= ~bits;
            }
            if (i >= first && i < last) {
                any = dots & bits;
                old = 0;
                if (close) {
                    old = seen_at(w, col, y);
                    for (k = FRUIT; k != LADY; ++k)
                        if (who[k].on)
                            any |= seen_at(who + k, col, y) & (uint8_t)(~*f | bits);
                }
                if (any & ~old)
                    touched |= T_SOMEONE;
            }
            f += 32;
            ++y;
        }
        if (++col == 32)
            col = 1;
    } while (--n);
}

/* ---- the pass ---- */

/* The demo's way: at these places she takes this turn. */
/* They are 12 pieces of the original's code, 9 bytes each: x and y are in bytes 1 and 2,
 * and byte 7 is the low byte of the routine for the key. */
static uint8_t demo_keys(void)
{
    uint16_t at = O_DEMO_WAY;
    uint8_t n;

    for (n = 12; n; --n, at += 9) {
        if (who[LADY].x != orig8(at + 1) || who[LADY].y != orig8(at + 2))
            continue;
        switch (orig8(at + 7)) {
        case 0xBE: return K_LEFT;
        case 0xD1: return K_RIGHT;
        case 0xE2: return K_UP;
        default: return K_DOWN;
        }
    }
    return 0;
}

static void steer(uint8_t keys)
{
    int8_t s;

    w = who + LADY;
    s = (int8_t)w->step;
    if (demo)
        keys = demo_keys();
    axes = 0;
    if (keys & (K_LEFT | K_RIGHT)) {
        axes = 1;
        w->wx = keys & K_RIGHT ? s : -s;
    }
    if (keys & (K_UP | K_DOWN)) {
        axes |= 2;
        w->wy = keys & K_DOWN ? s : -s;
    }
}

/* A ghost that waits in the house has one picture and then the other. */
static void flash(uint16_t waits)
{
    static const uint8_t order[3] = { 1, 3, 2 };
    uint8_t n;

    if (mode & M_POWER)
        waits = O_GHOST_3;
    for (n = 0; n != 3; ++n)
        if (!who[order[n]].step)
            who[order[n]].base = waits;
    if (mode & M_ENDING)
        mode ^= M_FLASH;
}

void rules_pass(uint8_t keys)
{
    uint8_t n;

    gone_row = 0;
    if (who[LADY].on)
        lady_touches();
    for (n = 0; n != 6; ++n) {
        w = who + n;
        if (w->on)
            move(n);
    }
    ++blink;
    if (blink == 12) {
        pellets_hidden = 1;
        flash(O_GHOST_2);
    } else if (blink == 24) {
        rules_show_pellets();
        blink = 0;
    }
    ++passes;
    ++power_left_at;
    steer(keys);
}

void rules_show_pellets(void)
{
    pellets_hidden = 0;
    flash(O_GHOST);
}

/* ---- between two passes ---- */

static uint16_t points(uint16_t n)
{
    player_t *p = players + turn;

    if (demo)
        return 0;
    p->score += n;
    if (p->score > high_score)
        high_score = p->score;
    if (p->score >= 1000 && !(extra_given & (2 << turn))) {
        extra_given |= 2 << turn;
        ++p->lives;
        return E_EXTRA;
    }
    return 0;
}

static uint16_t one_more_dot(void)
{
    if (++players[turn].dots != dots_all)
        return 0;
    return E_MAZE;
}

static uint16_t work_dot(void)
{
    uint16_t e = points(1) | E_DOT;

    touched &= ~T_DOT;
    who[LADY].going = 0xFF;
    return e | one_more_dot();
}

static uint16_t work_power(void)
{
    uint16_t e = points(5) | E_POWER;
    uint8_t n;

    caught = 0;
    who[LADY].going = 0xFF;
    e |= one_more_dot();
    if (e & E_MAZE)
        return e;
    mode = M_POWER;
    touched &= ~T_POWER;
    for (n = GHOST1; n <= GHOST4; ++n) {
        w = who + n;
        w->flags |= F_SCARED;
        w->period = 2;
        if (!(w->flags & (F_HOUSE | F_EYES))) {
            w->dx = -w->dx;
            w->dy = -w->dy;
            w->wx = -w->wx;
            w->wy = -w->wy;
        }
    }
    power_left_at = 0;
    siren_reset();
    return e;
}

static uint8_t near(uint8_t a, uint8_t b, uint8_t d)
{
    a -= b;
    return a < d || (uint8_t)-a < d;
}

static uint16_t catch_ghost(uint8_t n)
{
    rules_show_pellets();
    siren_reset();
    w->flags |= F_EYES;
    w->step = 2;
    w->base = O_EYES;
    w->x &= 0xFE;
    w->y &= 0xFE;
    w->dx *= 2;
    w->dy *= 2;
    w->wx *= 2;
    w->wy *= 2;
    w->period = 1;
    w->shift = w->shift_was = w->x & 7;
    w->row = w->y & 7;
    w->x_was = w->x;
    w->y_was = w->y;
    w->image = w->image_was = O_EYES + (uint16_t)w->shift * 24;
    event_who = n;
    ++caught;
    event_points = caught * 20;
    mode |= M_EYES;
    return E_GHOST | points(event_points);
}

static uint16_t catch_fruit(void)
{
    uint8_t n = players[turn].level;

    w->on = 0;
    passes = 0;
    if (n > 7)
        n = 7;
    event_who = FRUIT;
    event_points = orig16(O_FRUIT_SCORE - 2 + n * 2);
    return E_FRUIT | points(event_points);
}

static uint16_t meet(void)
{
    uint8_t n;
    uint16_t e = 0;

    for (n = FRUIT; n != LADY; ++n) {
        w = who + n;
        if (!w->on || (w->flags & F_EYES) || !near(who[LADY].y, w->y, 5) || !near(who[LADY].x, w->x, 7))
            continue;
        touched &= ~T_SOMEONE;
        if (w->flags & F_FRUIT)
            e |= catch_fruit();
        else if (w->flags & F_SCARED)
            e |= catch_ghost(n);
        else {
            rules_show_pellets();
            return e | E_DEATH;
        }
    }
    return e;
}

static void power_runs_out(void)
{
    uint8_t n;

    if (power_left_at >= power_time) {
        mode = 0;
        caught = 0;
        for (n = GHOST1; n <= GHOST4; ++n)
            if (!(who[n].flags & F_EYES)) {
                who[n].flags &= ~F_SCARED;
                who[n].period = 1;
            }
        siren_reset();
    } else if (power_time - power_left_at < 0x80)
        mode |= M_ENDING;
}

static void way_in(uint8_t n, uint8_t *x, uint8_t *y)
{
    *x = n < 2 ? 0x08 : 0xF0;
    *y = orig8(O_WAYS_IN + maze * 2 + (n & 1));
}

static void fruit_comes(void)
{
    uint8_t r, n;

    if (passes <= 0x500 || who[FRUIT].on)
        return;
    r = rules_random();
    n = r & 8 ? (r & 2 ? 0 : 1) : (r & 2 ? 2 : 3);
    who_load(FRUIT, O_FRUIT_1 + n * 32);
    way_in(n, &w->x, &w->y);
    w->x_was = w->x;
    w->y_was = w->y;
    w->on = 1;
    way_in(3 - n, &goal_x, &goal_y);
}

static void turn_round(void)
{
    uint8_t n;

    if (++runs_done != 100)
        return;
    runs_done = 0;
    if ((uint8_t)passes != 0x40)
        return;
    for (n = GHOST1; n <= GHOST4; ++n)
        if (!(who[n].flags & F_SCARED)) {
            who[n].dx = -who[n].dx;
            who[n].dy = -who[n].dy;
        }
}

static void leave_house(uint8_t n, int8_t way)
{
    w = who + n;
    if (w->flags & F_HOUSE) {
        w->base = O_GHOST;
        w->step = 1;
        w->wx = way;
    }
}

uint16_t rules_work(uint8_t runs)
{
    uint16_t e = 0;
    uint8_t h;

    for (; runs; --runs) {
        if (touched & T_DOT)
            e |= work_dot();
        if (!(e & E_MAZE) && (touched & T_POWER))
            e |= work_power();
        if (e & E_MAZE) {
            rules_show_pellets();
            return e;
        }
        if (touched & T_SOMEONE)
            e |= meet();
        if (e & E_DEATH)
            return e;
        if (mode & M_POWER)
            power_runs_out();
        fruit_comes();
        turn_round();
        if (!(mode & M_POWER)) {
            h = passes >> 8;
            if (h >= 1)
                leave_house(1, 1);
            if (h >= 2)
                leave_house(3, -1);
            if (h >= 3)
                leave_house(2, 1);
        }
        if (e)
            break;
    }
    return e;
}

/* ---- the start of things ---- */

/* Someone's record in the original's file. */
void who_load(uint8_t n, uint16_t at)
{
    const uint8_t *p = ORIG(at);

    w = who + n;
    w->x = w->x_was = p[0];
    w->y = w->y_was = p[1];
    w->dx = p[2];
    w->dy = p[3];
    w->period = p[4];
    w->going = p[5];
    w->on = p[6];
    w->image = w->image_was = p[7] | p[8] << 8;
    w->base = p[26] | p[27] << 8;
    w->row = p[12];
    w->count = p[13];
    w->flags = p[23];
    w->shift = p[24];
    w->shift_was = p[25];
    w->step = p[28];
    w->wx = p[30];
    w->wy = p[31];
}

void rules_places(void)
{
    uint8_t n;

    for (n = GHOST1; n <= LADY; ++n)
        who_load(n, O_WHO + (uint16_t)(n - 1) * 32);
    who[FRUIT].on = 0;
    touched = 0;
    caught = 0;
    mode = M_SILENT;
    siren_reset();
}

void rules_go(void)
{
    mode = 0;
    who[GHOST4].going = 0xFF;
    who[LADY].going = 0xFF;
}

void rules_maze(uint8_t level)
{
    uint16_t at;

    /* Each maze has its numbers in the original's code, in the instructions that set them:
     * the count of its dots, and a routine with the count of passes at its start and the
     * colours of the door, a dot and an energizer. */
    if (level < 3) {
        maze = 0;
        at = 0xDFCB;
    } else if (level < 6) {
        maze = 1;
        at = 0xDFF6;
    } else if (level < 10) {
        maze = 2;
        at = 0xE021;
    } else {
        maze = 3;
        at = 0xE048;
    }
    passes = orig16(at + 6);
    door_colour = orig8(at + 12);
    dot_colour = orig8(at + 17);
    power_colour = orig8(at + 22);
    dots_all = orig8(maze == 3 ? 0xD019 : 0xCFFC + maze * 11);
    power_time = level < 12 ? 0x300 - (uint16_t)level * 0x40 : 0;
}

void rules_dots(void)
{
    uint16_t from = O_MAZES + maze * 0x600, n;
    uint8_t row, col, i, c;
    const uint8_t *g;
    uint8_t *f;

    for (n = 0; n != 24 * 32; ++n)
        colour[n] = orig8(from + 0x300 + n);
    for (row = 0; row != 23; ++row)
        for (col = 0; col != 32; ++col) {
            c = orig8(from);
            ++from;
            g = ORIG(O_FONT + (uint16_t)c * 8);
            f = field + ((uint16_t)row << 8) + col;
            for (i = 8; i; --i) {
                *f = *g++;
                f += 32;
            }
        }
}

/* The player lost a life, and the other one plays when there is one. A player who has
 * no point yet gets a whole maze. */
uint8_t rules_lost(uint8_t two)
{
    uint8_t other = turn ^ 1, result = 0;

    passes = 0x100;
    if (!--players[turn].lives)
        result = L_FINISHED;
    if (!two || !players[other].lives) {
        if (result)
            return L_FINISHED | L_OVER;
    } else {
        if (!result)
            dots_save(turn);
        turn = other;
        rules_maze(players[turn].level);
        if (turn && !players[1].score)
            rules_dots();
        else
            dots_load(turn);
        result |= L_OTHER;
    }
    rules_places();
    return result;
}

/* The next maze. */
void rules_next(void)
{
    players[turn].dots = 0;
    rules_maze(++players[turn].level);
    /* The fourth maze again: the original is a little later in its time then. */
    if (players[turn].level > 10)
        passes = 0x400;
    rules_dots();
    rules_places();
}

void rules_new(uint8_t is_demo)
{
    uint8_t n;

    demo = is_demo;
    for (n = 0; n != 2; ++n) {
        players[n].lives = is_demo ? 1 : 5;
        players[n].level = 1;
        players[n].dots = 0;
        if (!is_demo)
            players[n].score = 0;
    }
    turn = 0;
    extra_given = 0;
    blink = 0;
    pellets_hidden = 0;
    rules_maze(1);
    rules_dots();
    rules_places();
}
