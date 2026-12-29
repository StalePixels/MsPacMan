/* What the parts of the program share in main memory, and the calls into bank view.
 * The rules are in rules/rules.h, the pages in pages.h. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "spooge.h"
#include "bank.h"
#include "pages.h"
#include "rules/rules.h"
#include "rules/act.h"

#define VIEW          SP_BANK16(BANK_VIEW)
#define RULES         SP_BANK16(BANK_RULES)

/* --- main memory: sys.c ----------------------------------------------------*/

extern uint8_t art_bad;             /* the art could not be read */
void art_load(void);                /* from the NEX to PAGE_ART, once */
void sys_start(void);
extern volatile uint8_t ticks;      /* frame interrupts */
extern uint8_t hz60;
void tick_wait(void);               /* for the next frame, with the sound ahead */
/* Waits for a frame. Returns the passes of 1/50 s that are due: 1, or at 60 Hz 0 or 1,
 * or more after a slow picture. */
uint8_t passes_due(void);
extern uint8_t pass_part;           /* at 60 Hz: how much of a pass has gone since, in 1/256 */
void passes_wait(uint16_t n);       /* n fiftieths of a second */
void time_start(void);              /* the time so far does not count */

/* What the next interrupt sends: SPRITES sprites of 5 bytes. */
#define SPRITES       40
extern uint8_t sprite_bytes[SPRITES * 5];
extern volatile uint8_t picture_ready;
extern uint16_t pictures;           /* since the start, for the test of the speed */

extern uint8_t stream[ART_STREAM];  /* one packed stream */
void art_read(uint8_t page, uint16_t offset, uint8_t *to, uint16_t n);
void tape_read(uint16_t address, uint8_t *to, uint16_t n);

/* --- main memory: keys.c ---------------------------------------------------*/

enum { KEYS_QAOP, KEYS_CURSOR, KEYS_KEMPSTON, KEYS_SINCLAIR };
extern uint8_t control;             /* KEYS_* */
uint8_t keys_read(void);            /* K_* of rules.h */
uint8_t row_read(uint8_t high);     /* the keys of a half row that are down */
#define KEY_HOLD()    (row_read(0xBF) & 0x10)           /* H */
#define KEY_QUIT()    ((row_read(0x7F) & 1) && (row_read(0xFE) & 1))    /* CAPS SHIFT and SPACE */
#define KEY_START()   (row_read(0xFD) == 2)             /* S */

/* --- main memory: sound.c --------------------------------------------------*/

enum { FX_NONE, FX_DOT, FX_POWER, FX_GHOST, FX_FRUIT, FX_EXTRA, FX_DEATH, FX_NOTES, FX_TONE };
void sound_start(void);             /* the copper's list */
void sound_frame(void);             /* from the interrupt */
void sound_fill(void);              /* makes samples ahead */
void sound_stop(void);
void sound_siren(void);             /* the tone of this pass, from tone_period and tone_cycles */
void sound_play(uint8_t fx);        /* FX_* */
void sound_notes(uint16_t list, uint8_t n);         /* of the original's */
void sound_tone(uint16_t period, uint8_t cycles);
uint8_t sound_busy(void);           /* not for the siren */
extern uint8_t death_step;          /* how far the sound of FX_DEATH is: 0 to 20 */

/* --- bank rules: calls.c, with PAGE_FIELD in MMU2 ---------------------------*/

extern uint8_t two;                 /* two players. In main.c */
void *call_new(void *is_demo);
void *call_lost(void);              /* L_* */
void *call_next(void);
void *call_go(void);

/* --- bank view: draw.c, Layer 2 --------------------------------------------*/

void *draw_start(void);             /* once */
enum { SCENE_TITLE, SCENE_STAGE };
void *draw_scene(uint8_t n);        /* a whole screen of our own */
void *draw_maze(void);              /* the maze with its dots, from PAGE_FIELD */
void *draw_gone(void);              /* gone_row, gone_col: the dot is not there now */
void *draw_white(uint8_t white);    /* the walls of the maze flash */
void *draw_panel(void);             /* the texts of the top row */
void *draw_scores(void);            /* those that changed */
void *draw_up(void);                /* 1UP or 2UP, which goes on and off */
void *draw_title(void);             /* the logo and the menu */
void *draw_menu(void);              /* the bars */
void *draw_bulbs(void);             /* the light goes round */
enum { CLAPPER_OPEN, CLAPPER_HALF, CLAPPER_SHUT, CLAPPER_GONE };
void *draw_clapper(uint8_t n);
extern uint8_t act_number;          /* 1 to 3 */
extern uint8_t menu_players;        /* 1 or 2 */

/* A text of the original: fill text_* and call draw_text. Its colour is the byte after
 * its characters. text_board: the index behind it, or BOARD_NONE. */
#define BOARD_NONE    255
#define FLOOR         16
extern uint16_t text_at;
extern uint8_t text_n, text_row, text_col, text_board;
void *draw_text(void);
void *draw_blank(void);             /* the floor again in its place */

/* --- bank view: view.c, the sprites ----------------------------------------*/

void *view_start(void);             /* once */
void *view_play(void);              /* everyone in the maze */
void *view_none(void);
void *view_spin(uint8_t step);      /* she turns round and round */
void *view_act(void);
void *view_parade(void);            /* the title */
void *view_sign(void);              /* makes the sign of event_who and event_points */
extern uint8_t view_people;         /* 0: only the panel */
extern uint8_t view_signed;         /* the sign is there in place of the two */
extern uint8_t view_lives;          /* how many are at the bottom */

#endif
