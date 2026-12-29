/* The intermissions, from the original's records and its lists of notes. */
#include "act.h"

static uint8_t act_now;
static uint8_t note_at;
static actor_t *a;

#define NEVER 0xFFFF

/* The passes where the notes of each list start: the original plays them between its
 * interrupts, with rests. */
static const uint16_t when_1[] = {
    32, 40, 47, 54, 69, 76, 84, 91, 114, 121, 130, 136,
    145, 153, 160, 168, 187, 195, 211, 239, 247, 255, 263, 278,
    293, 300, 309, 317, 325, 332, 340, 349, 373, 380, 389, 396,
    404, 412, 421, 428, 437, 446, 455, 463, 472, NEVER
};
static const uint16_t when_2[] = {
    32, 40, 47, 55, 69, 77, 92, 100, 108, 115, 130, 137,
    152, 159, 167, 174, 182, 190, 197, 205, 239, 246, 254, 262,
    270, 278, 287, 295, 304, 312, 321, 329, 346, 355, 363, 371,
    406, 435, 471, 478, 486, 493, 502, 510, 519, 527, 535, 544,
    552, 561, 569, 578, 586, 595, 627, 660, 668, 675, 682, 699,
    706, 714, 722, 730, 738, 747, 755, 764, 772, 781, 789, 806,
    814, 823, 831, 862, 894, 933, 940, 948, 957, 974, 982, 1006,
    1013, 1021, 1030, 1057, 1065, 1072, 1080, 1096, 1104, 1111, 1119, 1127,
    1134, 1151, NEVER
};
static const uint16_t when_3[] = {
    104, 115, 126, 145, 156, 167, 186, 197, 209, 220, 239, 250,
    269, 280, 291, 303, 322, 333, 362, 392, 421, 433, 445, NEVER
};
static const uint16_t *const whens[3] = { when_1, when_2, when_3 };
static const uint16_t notes[3] = { 0xDA36, 0xD953, 0xDB5E };
static const uint16_t casts[3] = { 0x9BC0, 0x9C40, 0x9C80 };
static const uint16_t ends[3] = { 556, 1177, 661 };

/* The chase has 5 runs. Each starts with the leader, in its row. */
typedef struct {
    uint16_t pass;
    uint16_t row;               /* where the original's code has its y */
    uint8_t lady_leads;
} run_t;
static const run_t chase[5] = {
    { 240, 0, 0 }, { 472, 0xD8C4, 1 }, { 700, 0xD8E7, 0 }, { 934, 0xD90A, 1 }, { 1007, 0xD935, 0 }
};

void act_begin(uint8_t act)
{
    uint8_t n;
    const uint8_t *p;

    act_now = act;
    act_passes = 0;
    act_kiss = act_junior = 0;
    note_at = 0;
    p = ORIG(casts[act - 1]);
    for (n = 0; n != 4; ++n, p += 32) {
        a = actors + n;
        a->on = 0;
        if (act == 2 && n > 1)
            continue;
        a->x = p[0];
        a->y = p[1];
        a->dx = p[2];
        a->dy = p[3];
        a->period = p[4];
        a->going = p[5];
        a->on = p[6];
        a->count = p[13];
        a->part = p[23];
        a->base = p[26] | p[27] << 8;
    }
}

static void step(void)
{
    a->x += a->dx;
    a->y += a->dy;
}

static void both_left(uint8_t n, int8_t dx)
{
    a->dx = dx;
    actors[n].dx = dx;
    a->on = 0;
    actors[n].y = a->y = 0x60;
    step();
}

/* Act 1: Pac-Man with a ghost behind him goes right, and Ms. Pac-Man with another goes
 * left. They come back in one row, the two of them go up, and the ghosts bump. */
static void meet_part(uint8_t n)
{
    uint8_t lady = n & 2;

    if (!(n & 1)) {                             /* one of the two, before a ghost */
        if (a->x == (lady ? 0xE8 : 0x10) || a->x == (lady ? 0x14 : 0xE8))
            actors[n + 1].on = 1;
        if (a->x == (lady ? 0x00 : 0xFE)) {
            if (lady ? a->dx < 0 : a->dx >= 0)
                return;
        } else if (a->x == (lady ? 0x70 : 0x80)) {
            if (a->y == 0x60) {
                a->dx = 0;
                a->dy = -2;
            } else if (a->y == 0x30) {
                if (!lady) {
                    a->period = 5;
                    actors[1].on = actors[3].on = 0;
                    if (++act_kiss == 6)
                        act_kiss = 1;
                }
                return;
            }
        }
        step();
        return;
    }
    if (a->x == (lady ? 0x00 : 0xFE)) {
        if (lady)
            actors[2].count = 10;
        both_left(n - 1, lady ? 2 : -2);
        return;
    }
    if (a->y == 0x60 && a->x == (lady ? 0x72 : 0x7E)) {
        a->dx = lady ? -1 : 1;
        a->period = 2;
        a->going = 8;
        if (lady)
            act_bump = 1;
    }
    step();
}

/* Act 2: the two of them run through, one behind the other. */
static void chase_part(uint8_t n)
{
    if (!n) {
        if (a->x == 0x32 || a->x == 0xCE)
            actors[1].on = 1;
        if (a->x == 0x02 ? a->dx < 0 : a->x == 0xFE && a->dx >= 0)
            return;
    } else if (a->x == 0xFE || (a->x == 0x00 && a->dx < 0)) {
        a->dx = -a->dx;
        actors[0].dx = a->dx;
        a->on = actors[0].on = 0;
    } else if (a->x == 0x02 && a->dx == 6) {
        a->on = 0;
        return;
    }
    step();
}

/* Act 3: the stork lets the bundle go, and junior comes out of it. */
static void junior_part(uint8_t n)
{
    if (n == 0) {
        if (a->x == 0xA2)
            actors[1].dy = 2;
        if (!a->x)
            return;
    } else if (n == 1) {
        if (a->y == 0xA8) {
            a->dy = 0;
            a->base = O_JUNIOR;
        }
        if (a->x == 0x50) {
            act_junior = 1;
            a->going = 0;
            return;
        }
    }
    step();
}

uint8_t act_pass(void)
{
    uint8_t n;
    const run_t *r;

    if (act_passes == ends[act_now - 1])
        return 0;
    ++act_passes;
    act_note = 0;
    act_bump = 0;
    if (whens[act_now - 1][note_at] <= act_passes)
        act_note = notes[act_now - 1] + (uint16_t)note_at++ * 2;

    if (act_now == 2)
        for (n = 0; n != 5; ++n) {
            r = chase + n;
            if (r->pass != act_passes)
                continue;
            actors[0].on = 1;
            if (n) {
                actors[0].y = actors[1].y = orig8(r->row);
                actors[0].base = r->lady_leads ? O_LADY : O_PACMAN;
                actors[1].base = r->lady_leads ? O_PACMAN : O_LADY;
            }
            if (n == 3)
                actors[0].dx = actors[1].dx = -6;
        }
    if (act_now == 3 && act_passes == 101)
        for (n = 0; n != 4; ++n)
            actors[n].on = 1;

    for (n = 0; n != 4; ++n) {
        a = actors + n;
        if (!a->on || --a->count)
            continue;
        a->count = a->period;
        if (!a->going)
            continue;
        if (a->going != 0xFF)
            --a->going;
        if (act_now == 1)
            meet_part(n);
        else if (act_now == 2)
            chase_part(n);
        else
            junior_part(n);
    }
    if (act_now == 1 && act_passes == ACT_STAGE)
        actors[0].on = actors[2].on = 1;
    return 1;
}
