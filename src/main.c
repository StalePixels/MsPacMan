/* Start-up, then the game: the order of its scenes. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "game.h"

/* The original waits with a loop, always for a number of the same delays: in 1/50 s. */
#define DELAY         24
#define DELAYS_3      73

#define PASSES_TO_DEMO 1410             /* the title with no key */

/* Texts of the original: address, characters, row and column. */
#define T_ONE         0xC9A8, 11, 9, 11
#define T_TWO         0xDF83, 11, 9, 11
#define T_READY       0xC44D, 6, 13, 14
#define T_OVER        0xDF6D, 9, 13, 12
#define JINGLE        0xC9EE            /* 13 notes, then 11 */

static void put_text(uint16_t at, uint8_t n, uint8_t row, uint8_t col)
{
    text_at = at;
    text_n = n;
    text_row = row;
    text_col = col;
    text_board = FLOOR;
    sp_far16(draw_text, VIEW);
}

static void put_blank(uint16_t at, uint8_t n, uint8_t row, uint8_t col)
{
    (void)at;
    text_n = n;
    text_row = row;
    text_col = col;
    sp_far16(draw_blank, VIEW);
}

static void show(void) { sp_far16(view_play, VIEW); }

/* ---- the rules, with their page in its window ---- */

uint8_t two;                            /* two players */

static void field_in(void) { ZXN_WRITE_MMU2(PAGE_FIELD); }

/* sp_far16 for a call that needs the dots. */
#define RULED(call)   (field_in(), sp_far16(call, RULES))

static void one_pass(uint8_t keys)
{
    field_in();
    sp_far16_u8((sp_far16_u8_fn_t)rules_pass, keys, RULES);
    sp_far16((sp_far16_fn_t)siren_pass, RULES);
    sound_siren();
}

static uint16_t work(uint8_t runs)
{
    field_in();
    return (uint16_t)sp_far16_u8((sp_far16_u8_fn_t)rules_work, runs, RULES);
}

/* ---- pauses ---- */

/* Everybody stands still for a sound, as the original's machine does. */
static void still_for(uint8_t fx)
{
    sound_play(fx);
    while (sound_busy())
        passes_due();
    time_start();
}

static void hold(void)
{
    while (KEY_HOLD())
        tick_wait();
    while (!KEY_HOLD())
        tick_wait();
    while (KEY_HOLD())
        tick_wait();
    time_start();
}

/* n fiftieths, or until SPACE when that is allowed. */
static void rest(uint8_t n, uint8_t space)
{
    time_start();
    for (; n; --n) {
        passes_wait(1);
        if (space && (row_read(0x7F) & 1))
            return;
    }
}

/* ---- the start of a try ---- */

/* Everyone is in place, and one pass shows them. */
static void places_show(void)
{
    one_pass(demo ? 0 : keys_read());
    view_people = 1;
    view_signed = 0;
    view_lives = players[turn].lives - 1;
    show();
}

static void ready(void)
{
    places_show();
    put_text(T_READY);
    rest(DELAYS_3, 0);
    put_blank(T_READY);
    RULED(call_go);
}

static void label(uint8_t who)
{
    if (who)
        put_text(T_TWO);
    else
        put_text(T_ONE);
}

static void start_show(void)
{
    view_people = 0;
    view_signed = 0;
    view_lives = demo ? 0 : 5;
    sp_far16(view_none, VIEW);
    sp_far16(draw_maze, VIEW);
    show();
    if (demo) {
        put_text(T_OVER);
        places_show();
        rest(DELAYS_3, 0);
        RULED(call_go);
        return;
    }
    label(0);
    put_text(T_READY);
    sound_notes(JINGLE, 13);
    while (sound_busy())
        passes_due();
    put_blank(T_ONE);
    places_show();
    sound_notes(JINGLE + 26, 11);
    while (sound_busy())
        passes_due();
    put_blank(T_READY);
    RULED(call_go);
}

/* ---- the ends ---- */

/* Returns 1 when the game is over. */
static uint8_t death(void)
{
    uint8_t r, step, shown = 0;

    show();
    rest(DELAY + 1, 0);
    sp_far16_u8((sp_far16_u8_fn_t)view_spin, 0, VIEW);
    rest(DELAY, 0);
    sound_play(FX_DEATH);
    while (sound_busy()) {
        passes_due();
        step = (death_step + 1) >> 1;
        if (step != shown) {
            shown = step;
            sp_far16_u8((sp_far16_u8_fn_t)view_spin, step, VIEW);
        }
    }
    rest(2 * DELAY + 1, 0);

    step = turn;
    r = (uint8_t)(uint16_t)RULED(call_lost);
    view_people = 0;
    if (r & L_FINISHED) {
        show();
        if (two)
            label(step);
        put_text(T_OVER);
        rest(2 * DELAYS_3, !two);
        if (r & L_OVER) {
            if (two)
                rest(2 * DELAYS_3, 1);
            return 1;
        }
    }
    if (r & L_OTHER) {
        sp_far16(view_none, VIEW);
        sp_far16(draw_maze, VIEW);
    }
    if (two) {
        view_lives = players[turn].lives - 1;
        show();
        label(turn);
        rest(DELAYS_3, 0);
        put_blank(T_ONE);
    }
    ready();
    return 0;
}

static void act_show(uint8_t n)
{
    uint8_t due;

    act_number = n;
    sp_far16(view_none, VIEW);
    sp_far16_u8((sp_far16_u8_fn_t)draw_scene, SCENE_STAGE, VIEW);
    sp_far16_u8((sp_far16_u8_fn_t)act_begin, n, RULES);
    sp_far16_u8((sp_far16_u8_fn_t)draw_clapper, CLAPPER_OPEN, VIEW);
    time_start();
    for (;;) {
        for (due = passes_due(); due; --due) {
            if (!(uint8_t)(uint16_t)sp_far16((sp_far16_fn_t)act_pass, RULES)) {
                rest(DELAYS_3, 0);
                return;
            }
            if (act_note)
                sound_tone(orig8(act_note), orig8(act_note + 1));
            else if (act_bump)
                sound_tone(0x80, 5);
            if (act_passes == ACT_CLAP_1 || act_passes == ACT_CLAP_3)
                sp_far16_u8((sp_far16_u8_fn_t)draw_clapper, CLAPPER_HALF, VIEW);
            else if (act_passes == ACT_CLAP_2)
                sp_far16_u8((sp_far16_u8_fn_t)draw_clapper, CLAPPER_SHUT, VIEW);
            else if (act_passes == ACT_CLAP_4)
                sp_far16_u8((sp_far16_u8_fn_t)draw_clapper, CLAPPER_OPEN, VIEW);
            else if (act_passes == ACT_STAGE)
                sp_far16_u8((sp_far16_u8_fn_t)draw_clapper, CLAPPER_GONE, VIEW);
        }
        sp_far16(view_act, VIEW);
    }
}

static void maze_done(void)
{
    uint8_t n, old = maze, slow = maze == 1 || maze == 2;

    show();
    rest(DELAYS_3, 0);
    view_people = 0;
    show();
    /* The original counts the pictures of mazes 2 and 3 before they flash. */
    rest(slow ? 91 : 18, 0);
    for (n = 6; n; --n) {
        sp_far16_u8((sp_far16_u8_fn_t)draw_white, !(n & 1), VIEW);
        rest(slow && !(n & 1) ? 18 : 19, 0);
    }
    RULED(call_next);
    if (maze != old)
        act_show(maze);
    sp_far16(view_none, VIEW);
    sp_far16(draw_maze, VIEW);
    ready();
}

/* ---- the game ---- */

#define RUNS          14                /* of the original's main loop in a pass */

/* What the rules found. Returns 1 when the game is over. */
static uint8_t events(uint16_t e)
{
    if (e & (E_POWER | E_MAZE)) {
        show();                         /* the energizer goes */
        sp_far16(draw_scores, VIEW);
    }
    if (e & E_DOT)
        sound_play(FX_DOT);
    if (e & E_EXTRA) {
        view_lives = players[turn].lives - 1;
        show();
        still_for(FX_EXTRA);
    }
    if (e & E_MAZE) {
        maze_done();
        return 0;
    }
    if (e & E_POWER)
        still_for(FX_POWER);
    if (e & (E_GHOST | E_FRUIT)) {
        sp_far16(view_sign, VIEW);
        view_signed = 1;
        show();
        sp_far16(draw_scores, VIEW);
        still_for(e & E_FRUIT ? FX_FRUIT : FX_GHOST);
        view_signed = 0;
    }
    if (e & E_DEATH)
        return death();
    return 0;
}

/* Returns 1 when S was pressed in the demo. */
static uint8_t play(uint8_t is_demo)
{
    uint8_t due, busy = 0, hidden = 0;
    uint16_t e;

    two = !is_demo && menu_players == 2;
    field_in();
    sp_far16_ptr(call_new, (void *)(uint16_t)is_demo, RULES);
    start_show();
    time_start();
    for (;;) {
        for (due = passes_due(); due; --due) {
            one_pass(demo ? 0 : keys_read());
            if (gone_row)
                sp_far16(draw_gone, VIEW);
            if (busy) {                 /* the main loop still plays the sound of a dot */
                --busy;
                continue;
            }
            e = work(RUNS);
            if (!e)
                continue;
            if (e & E_DOT)
                busy = 1;
            if (events(e)) {
                sound_stop();
                return 0;
            }
            if (e & (E_DEATH | E_MAZE | E_GHOST | E_FRUIT | E_EXTRA | E_POWER)) {
                time_start();
                break;
            }
        }
        show();
        if (hidden != pellets_hidden) {
            hidden = pellets_hidden;
            sp_far16(draw_up, VIEW);
        }
        sp_far16(draw_scores, VIEW);
        if (demo) {
            if (KEY_START())
                return 1;
        } else if (KEY_HOLD())
            hold();
        if (KEY_QUIT())
            return 0;
    }
}

/* Returns 1 to play, 0 for the demo. */
static uint8_t title(void)
{
    uint16_t passed = 0;
    uint8_t r, due, light = 0;

    sp_far16(view_none, VIEW);
    sp_far16_u8((sp_far16_u8_fn_t)draw_scene, SCENE_TITLE, VIEW);
    sp_far16(draw_title, VIEW);
    time_start();
    for (;;) {
        due = passes_due();
        passed += due;
        light += due;
        if (light >= 8) {
            light = 0;
            sp_far16(draw_bulbs, VIEW);
        }
        if (row_read(0xBF) & 4)
            control = KEYS_QAOP;        /* K */
        r = row_read(0xFE);
        if (r & 8)
            control = KEYS_CURSOR;      /* C */
        else if (r & 4)
            control = KEYS_KEMPSTON;    /* X */
        else if (r & 2)
            control = KEYS_SINCLAIR;    /* Z */
        if (row_read(0xDF) & 2)
            menu_players = 1;           /* O */
        if (row_read(0xFB) & 0x10)
            menu_players = 2;           /* T */
        sp_far16(draw_menu, VIEW);
        if (due)
            sp_far16(view_parade, VIEW);
        if (KEY_START())
            return 1;
        if (passed >= PASSES_TO_DEMO)
            return 0;
    }
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load_group(GROUP_TAPE);
    art_load();
    sp_far16(draw_start, VIEW);
    sp_far16(view_start, VIEW);
    sys_start();
    for (;;)
        if (title() || play(1))
            play(0);
}
