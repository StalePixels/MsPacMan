/* The rules of the game. They change the state and never the screen.
 *
 * A pass is one interrupt of the original, 1/50 s. rules_pass moves everyone by one
 * pass, and rules_work does what the original's main loop does between two passes.
 *
 * The rules take their tables from the player's file, through orig8 and orig16, with
 * addresses of the original. docs/map.md has them all.
 */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* ---- the original's data ---- */

#ifdef HOST
extern uint8_t mem[65536];
#define ORIG(a)     (mem + (a))
extern uint8_t field[23 * 256];
extern uint8_t colour[24 * 32];
#else
#include "pages.h"
#endif
#define orig8(a)    (*ORIG(a))
#define orig16(a)   (*(uint16_t *)ORIG(a))

#define O_MAZES     0x8000      /* 4 of 0x600: 24 rows of 32 characters, then colours */
#define O_FONT      0x9E00      /* 8 bytes for each character */
#define O_FRUIT_1   0xAD00      /* 4 records, for the 4 ways in */
#define O_GHOST     0xA600      /* a ghost: left, right, up, down, scared. 8 of each */
#define O_GHOST_2   0xA580      /* less than that: it goes up and down in the house */
#define O_GHOST_3   0xA680      /* scared in the house */
#define O_LADY      0xA9C0
#define O_EYES      0xAC40
#define O_FRUIT_SCORE 0xB3C0    /* 7 words */
#define O_WAYS_IN   0xB3D1      /* the 2 rows of the ways in, for each maze */
#define O_DEMO_WAY  0xE0F2      /* 12 compares in the code: her place, and the key to press */
#define O_WHO       0xB510      /* 5 records: ghosts 1 to 4, then the player */

/* ---- who ---- */

#define FRUIT  0
#define GHOST1 1                /* Pinky, Sue, Inky, then Blinky, who starts outside */
#define GHOST4 4
#define LADY   5

/* flags, as in the original's records */
#define F_SCARED  0x01
#define F_HOUSE   0x02          /* in the ghosts' house */
#define F_EYES    0x04
#define F_UPDOWN  0x08          /* the last turn was up or down */
#define F_MOVED   0x10
#define F_FRUIT   0x40
#define F_LADY    0x80

typedef struct {
    uint8_t x, y;               /* the original's pixels */
    int8_t dx, dy;              /* for each move */
    uint8_t period, count;      /* passes from move to move */
    uint8_t going;              /* 0: stands still; 0xFF: goes; else moves left */
    uint8_t on;
    uint8_t flags;
    uint8_t shift, shift_was;   /* x & 7, when it went left or right */
    uint8_t row;                /* y & 7, when it went up or down */
    uint8_t step;               /* pixels for each move. 0: waits in the house */
    int8_t wx, wy;              /* the way it wants */
    uint8_t x_was, y_was;       /* where the original has it on the screen */
    uint16_t base;              /* its pictures in the original */
    uint16_t image, image_was;  /* the one now, and the one on the screen */
} who_t;

extern who_t who[6];

/* ---- the state ---- */

typedef struct {
    uint16_t score;             /* a tenth of what the panel shows */
    uint8_t lives, level;
    uint8_t dots;               /* eaten in this maze */
} player_t;

extern player_t players[2];
extern uint16_t high_score;
extern uint8_t turn;            /* 0 or 1: the player who plays */
extern uint8_t extra_given;     /* bit 1, bit 2: the player had the extra life */

extern uint8_t maze;            /* 0 to 3 */
extern uint8_t dots_all;        /* the count that ends the maze */
extern uint8_t dot_colour, power_colour, door_colour;
extern uint16_t passes;         /* since the maze began, less some resets */
extern uint16_t power_time, power_left_at;
extern uint8_t mode;            /* M_* */
#define M_SILENT  0x01
#define M_EYES    0x08
#define M_POWER   0x10
#define M_ENDING  0x20          /* the ghosts flash */
#define M_FLASH   0x40          /* they are white now */
extern uint8_t caught;          /* ghosts since the last energizer */
extern uint8_t touched;         /* T_* */
#define T_DOT     0x04
#define T_POWER   0x08
#define T_SOMEONE 0x10
extern uint8_t pellets_hidden;
extern uint8_t demo;

/* The cell that lost its dot in the last pass: its row, and its column. For an
 * energizer the first of its 2 columns. 0: none. */
extern uint8_t gone_row, gone_col, gone_power;

/* What rules_work found, bits */
#define E_DOT     0x0001
#define E_POWER   0x0002
#define E_GHOST   0x0004        /* event_who, with caught */
#define E_FRUIT   0x0008        /* event_points, a tenth */
#define E_EXTRA   0x0010
#define E_DEATH   0x0020
#define E_MAZE    0x0040        /* the last dot */
extern uint8_t event_who;
extern uint16_t event_points;

/* What the player holds, bits: the axis, and the way. The original looks at them in
 * this order, so right wins over left, and down over up. */
#define K_LEFT  0x01
#define K_RIGHT 0x02
#define K_UP    0x04
#define K_DOWN  0x08

/* The two parts of an interrupt of the original. */
void rules_pass(uint8_t keys);
/* `runs` runs of the main loop. Stops after a run that found something. */
uint16_t rules_work(uint8_t runs);

/* A new game, or the demo. */
void rules_new(uint8_t is_demo);
/* The settings of the maze of `level`, and `passes`. */
void rules_maze(uint8_t level);
/* The dots and colours of a whole maze. */
void rules_dots(void);
/* Everyone at the start. The first pass then only shows them. */
void rules_places(void);
/* After "ready": Blinky and the player may go. */
void rules_go(void);
/* A life is lost: what comes next, L_*. `two`: two players. */
uint8_t rules_lost(uint8_t two);
#define L_FINISHED 1            /* this player has no lives */
#define L_OTHER    2            /* turn is the other player now */
#define L_OVER     4            /* the game is over */
/* The maze is done. */
void rules_next(void);
/* Someone's record from the original, at an address of it. */
void who_load(uint8_t n, uint16_t at);
void rules_show_pellets(void);
/* The field and the colours of a player, while the other one plays. */
void dots_save(uint8_t player);
void dots_load(uint8_t player);
/* 7 bits, by chance. */
uint8_t rules_random(void);

/* The tone of this pass: half a cycle takes 26 * period T-states of the original, and
 * there are cycles of them, or none. */
extern uint8_t tone_period, tone_cycles;
void siren_reset(void);
void siren_pass(void);

#endif
