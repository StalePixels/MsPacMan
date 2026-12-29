/* The sound. The original has only the speaker: a tone is a number of cycles. The speaker
 * is on for 26 T-states for each unit of the period and 29 more, then off for as long and
 * 82 more. A short tone comes in each interrupt, the siren, and the longer sounds come
 * between the interrupts.
 *
 * Here they are two voices. Both become samples, one for each video line, and the copper
 * writes one to the DAC at each line. wave is a ring: sound_fill writes at wave_in, the
 * interrupt reads at wave_out.
 */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "copper/copper.h"
#include "game.h"

#define LINE_T     224                  /* T-states of the original in a line */
#define LINES      312                  /* of the copper's list */
#define REST       0x40
#define WAVE       1024
#define LOUD       60                   /* of one voice */

static uint8_t wave[WAVE];
static volatile uint16_t wave_in, wave_out;
static uint16_t frame_lines;
static uint8_t quiet;

typedef struct {
    uint16_t on, off;                   /* T-states of the two parts of a cycle */
    uint16_t left;                      /* of the part that goes on */
    uint16_t parts;                     /* to come, with this one. Odd: the speaker is off */
} voice_t;

static voice_t siren, effect;
static uint8_t wait_siren;              /* the tone of the pass is not in the samples yet */
static uint16_t siren_period;
static uint8_t siren_cycles;

/* ---- the long sounds: a list of tones for each ---- */

static uint8_t playing;                 /* FX_* */
static uint8_t tone_at;                 /* its tones so far */
static uint16_t notes_at;
static uint8_t notes_n;
static uint16_t period;                 /* the next tone */
static uint8_t cycles;
uint8_t death_step;

#define SIREN_LIST  0xC8D8              /* the tones of the siren are those of a ghost too */
#define SIREN_TONES 49

/* The next tone, in period and cycles. Returns 0 after the last. */
static uint8_t tone_next(void)
{
    uint8_t n = tone_at++;

    switch (playing) {
    case FX_DOT:
        period = n & 1 ? 0x40 : 0x80;
        cycles = n & 1 ? 5 : 3;
        return n != 4;
    case FX_POWER:
        period = n & 1 ? 0x20 : 0x30;
        cycles = 32;
        return n != 4;
    case FX_GHOST:
        period = orig8(SIREN_LIST + n * 2);
        cycles = 32;
        return n != SIREN_TONES;
    case FX_FRUIT:
        period = (uint16_t)(6 - n) << 8;
        cycles = 5;
        return n != 5;
    case FX_EXTRA:
        period = n & 1 ? 0x30 : 0x60;
        cycles = n & 1 ? 32 : 16;
        return n != 4;
    case FX_DEATH:                      /* 10 times 5 tones up, then 5 down */
        if (n == 100)
            return 0;
        if (!n) {
            period = 0x200;
            cycles = 1;
            return 1;
        }
        death_step = n / 5;
        n = (n - 1) % 10;
        if (n < 5) {
            period -= 0x64;
            ++cycles;
        } else {
            period += 0x6A;
            --cycles;
        }
        return 1;
    case FX_NOTES:
        period = orig8(notes_at + n * 2);
        cycles = orig8(notes_at + n * 2 + 1);
        return n != notes_n;
    case FX_TONE:
        return !n;
    }
    return 0;
}

static void begin(uint8_t what)
{
    playing = what;
    tone_at = 0;
    effect.parts = 0;
}

void sound_play(uint8_t fx)
{
    death_step = 0;
    begin(fx);
}

void sound_notes(uint16_t list, uint8_t n)
{
    notes_at = list;
    notes_n = n;
    begin(FX_NOTES);
}

void sound_tone(uint16_t p, uint8_t n)
{
    begin(FX_TONE);
    period = p;
    cycles = n;
}

uint8_t sound_busy(void) { return playing; }

void sound_siren(void)
{
    siren_period = tone_period;
    siren_cycles = tone_cycles;
    wait_siren = 1;
}

/* ---- the samples ---- */

static void voice_set(voice_t *v, uint16_t p, uint8_t n)
{
    v->on = p * 26 + 29;
    v->off = v->on + 53;
    v->left = v->on;
    v->parts = (uint16_t)n << 1;
}

/* What a voice adds to the lines of a frame. Its tones go on from frame to frame. */
static uint8_t frame_wave[LINES];

static void voice_add(voice_t *v, uint8_t is_effect)
{
    uint8_t *to = frame_wave, line_left = LINE_T, part;
    uint8_t *end = frame_wave + frame_lines;
    uint16_t t, whole;

    for (;;) {
        if (!v->parts) {
            if (!is_effect || !playing)
                return;
            if (!tone_next()) {
                playing = FX_NONE;
                return;
            }
            voice_set(v, period, cycles);
        }
        t = v->left;
        if (t >= line_left) {           /* to the end of this line, then whole lines */
            if (!(v->parts & 1))
                *to += (uint8_t)((uint16_t)line_left * LOUD >> 8);
            ++to;
            t -= line_left;
            line_left = LINE_T;
            whole = end - to;
            while (t >= LINE_T && whole) {
                if (!(v->parts & 1))
                    *to += LOUD * LINE_T / 256;
                ++to;
                t -= LINE_T;
                --whole;
            }
            if (!whole) {
                v->left = t;
                if (!t)
                    goto next;
                return;
            }
        }
        part = (uint8_t)t;
        if (!(v->parts & 1))
            *to += (uint8_t)((uint16_t)part * LOUD >> 8);
        line_left -= part;
next:
        --v->parts;
        v->left = v->parts & 1 ? v->off : v->on;
        if (to == end)
            return;
    }
}

/* One frame ahead of the interrupt, and never more than two. */
void sound_fill(void)
{
    uint16_t n;

    if (((wave_in - wave_out) & (WAVE - 1)) > frame_lines + (frame_lines >> 1))
        return;
    memset(frame_wave, REST, frame_lines);
    if (wait_siren) {
        wait_siren = 0;
        voice_set(&siren, siren_period, siren_cycles);
    }
    voice_add(&siren, 0);
    voice_add(&effect, 1);
    n = WAVE - wave_in;
    if (n >= frame_lines)
        memcpy(wave + wave_in, frame_wave, frame_lines);
    else {
        memcpy(wave + wave_in, frame_wave, n);
        memcpy(wave, frame_wave + n, frame_lines - n);
    }
    wave_in = (wave_in + frame_lines) & (WAVE - 1);
}

void sound_stop(void)
{
    playing = FX_NONE;
    effect.parts = siren.parts = 0;
    wait_siren = 0;
}

/* Writes n samples from `from` to the copper's list, from the low byte of the
 * address in its memory. A sample is the low byte of a MOVE, 4 bytes from the next
 * one. When send_still is not 0, all of them are the first. */
static const uint8_t *send_from;
static uint8_t send_n, send_at, send_still;
static const uint8_t rest = REST;

static void samples_send(void) __naked __preserves_regs(d,e,iyl,iyh)
{
__asm
    ld a,(_send_still)
    or a,a
    ld a,0x23                   ; inc hl
    jr z,samples_step
    xor a,a                     ; nop
samples_step:
    ld (samples_inc),a
    ld hl,(_send_from)
    ld a,(_send_n)
    ld b,a
    ld a,(_send_at)
    ld c,a
samples_loop:
    ld a,c
    nextreg 0x61,a
    add a,4
    ld c,a
    ld a,(hl)
samples_inc:
    inc hl
    nextreg 0x60,a
    djnz samples_loop
    ret
__endasm;
}
/* The same in C:
static void samples_send(void)
{
    const uint8_t *p = send_from;
    uint8_t n = send_n, at = send_at;

    do {
        ZXN_NEXTREGA(REG_COPPER_CONTROL_L, at);
        ZXN_NEXTREGA(REG_COPPER_DATA, *p);
        at += 4;
        if (!send_still)
            ++p;
    } while (--n);
}
 */

/* A frame of samples, from the line that the beam comes to next. */
void sound_frame(void)
{
    uint16_t have = (wave_in - wave_out) & (WAVE - 1), todo = frame_lines, line, n;

    if (!have) {
        if (quiet)
            return;
        quiet = 1;
    } else
        quiet = 0;
    line = ((uint16_t)(ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1) << 8 | ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L)) + 3;
    if (line >= frame_lines)
        line -= frame_lines;
    while (todo) {
        n = 64 - (line & 63);           /* to the end of 256 bytes */
        if (n > frame_lines - line)
            n = frame_lines - line;
        if (n > todo)
            n = todo;
        if (have) {
            if (n > have)
                n = have;
            if (n > WAVE - wave_out)
                n = WAVE - wave_out;
            send_still = 0;
            send_from = wave + wave_out;
            wave_out = (wave_out + n) & (WAVE - 1);
            have -= n;
        } else {
            send_still = 1;
            send_from = &rest;
        }
        ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(line >> 6));
        send_at = (uint8_t)(line << 2) + 3;
        send_n = (uint8_t)n;
        samples_send();
        todo -= n;
        line += n;
        if (line == frame_lines)
            line = 0;
    }
}

/* A line of the copper's list: wait, then write the DAC. */
static uint16_t line_code[2];

void sound_start(void)
{
    uint16_t n;

    frame_lines = hz60 ? 262 : LINES;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);     /* the DACs on */
    sp_copper_mode(SP_COPPER_STOP);
    line_code[1] = SP_COPPER_MOVE(0x2D, REST);
    for (n = 0; n != LINES; ++n) {
        line_code[0] = SP_COPPER_WAIT(n, 0);
        sp_copper_load(n * 2, line_code, 2);
    }
    line_code[0] = SP_COPPER_HALT;
    sp_copper_load(LINES * 2, line_code, 1);
    sp_copper_mode(SP_COPPER_FRAME);
}
