/* The intermissions: they meet, the chase, junior. Four actors, one step in each pass. */
#ifndef ACT_H
#define ACT_H

#include "rules.h"

typedef struct {
    uint8_t x, y;
    int8_t dx, dy;
    uint8_t period, count, going, on, part;
    uint16_t base;              /* its pictures in the original: O_* */
} actor_t;

#define O_PACMAN    0x9800
#define O_STORK     0x9A00
#define O_BUNDLE    0x9AC0
#define O_JUNIOR    0x9B40      /* the bundle on the ground, then he stands there */

extern actor_t actors[4];
extern uint16_t act_passes;
extern uint8_t act_kiss;        /* 0, or 1 to 5: the pictures of the kiss, and a heart */
extern uint8_t act_bump;        /* the two ghosts meet: 5 cycles of period 0x80 */
extern uint8_t act_junior;      /* he stands up */
extern uint16_t act_note;       /* the original's address of the note that starts in this
                                   pass, with its period and cycles. 0: none */

#define ACT_CLAP_1  25          /* the clapper moves in these passes, and closes in 28 */
#define ACT_CLAP_2  28
#define ACT_CLAP_3  30
#define ACT_CLAP_4  32
#define ACT_STAGE   80          /* the clapper and the name go */

void act_begin(uint8_t act);    /* 1 to 3 */
/* Returns 0 after the last pass. */
uint8_t act_pass(void);

#endif
