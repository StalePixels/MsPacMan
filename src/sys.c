/* The interrupt, the time, and what is in the pages. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "file/file.h"
#include "irq/irq.h"
#include "game.h"

volatile uint8_t ticks;
uint8_t hz60;
uint8_t sprite_bytes[SPRITES * 5];
volatile uint8_t picture_ready;
uint16_t pictures;
uint8_t art_bad;
uint8_t stream[ART_STREAM];
uint8_t pass_part;

uint16_t text_at;
uint8_t text_n, text_row, text_col, text_board = BOARD_NONE;
uint8_t menu_players = 1;
uint8_t act_number;
uint8_t view_people, view_signed, view_lives;

static uint8_t vectors[64];
static uint8_t last_tick;
static uint8_t sixths;              /* at 60 Hz: of a pass that is not complete */

uint8_t *tape_at(uint16_t address)
{
    address -= TAPE_FIRST;
    ZXN_WRITE_MMU3(PAGE_TAPE + (uint8_t)(address >> 13));
    return SP_PTR(WIN_B | (address & 0x1FFF));
}

void tape_read(uint16_t address, uint8_t *to, uint16_t n)
{
    for (; n; --n)
        *to++ = *tape_at(address++);
}

void art_read(uint8_t page, uint16_t offset, uint8_t *to, uint16_t n)
{
    uint16_t part;

    page += PAGE_ART + (uint8_t)(offset >> 13);
    offset &= 0x1FFF;
    while (n) {
        part = 0x2000 - offset;
        if (part > n)
            part = n;
        ZXN_WRITE_MMU3(page);
        memcpy(to, SP_PTR(WIN_B | offset), part);
        to += part;
        n -= part;
        offset = 0;
        ++page;
    }
}

/* The art is before the data of SPO/OGE in the NEX. The card is read with the pages of
 * NextZXOS in MMU2 and MMU3. */
void art_load(void)
{
    uint32_t left = ART_SIZE;
    uint16_t n, room = 0x2000;
    uint8_t page = PAGE_ART, *to = SP_PTR(WIN_B);

    art_bad = sp_nex_data_seek(0 - left);
    while (left && !art_bad) {
        n = sizeof stream;
        if (n > left)
            n = (uint16_t)left;
        if (n > room)
            n = room;
        art_bad = sp_nex_data_read(stream, n) != n;
        ZXN_WRITE_MMU3(page);
        memcpy(to, stream, n);
        ZXN_WRITE_MMU3(11);
        to += n;
        room -= n;
        left -= n;
        if (!room) {
            room = 0x2000;
            to = SP_PTR(WIN_B);
            ++page;
        }
    }
}

/* ---- by chance ---- */

uint16_t seed = 0xACE1;                 /* the test reads it */

uint8_t rules_random(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)(seed >> 4) & 0x7F;
}

/* ---- the dots of a player who waits ---- */

void dots_save(uint8_t player)
{
    ZXN_WRITE_MMU3(PAGE_KEPT + player);
    memcpy(SP_PTR(WIN_B), field, 23 * 256);
}

void dots_load(uint8_t player)
{
    ZXN_WRITE_MMU3(PAGE_KEPT + player);
    memcpy(field, SP_PTR(WIN_B), 23 * 256);
    tape_read(O_MAZES + maze * 0x600 + 0x300, colour, 24 * 32);
}

/* ---- the interrupt ---- */

static void sprites_send(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,0x303B
    xor a,a
    out (c),a
    ld hl,_sprite_bytes
    ld bc,0xC857                ; 200 bytes
    otir
    ret
__endasm;
}
/* The same in C:
static void sprites_send(void)
{
    uint8_t n;

    IO_SPRITE_SLOT = 0;
    for (n = 0; n != SPRITES * 5; ++n)
        IO_SPRITE_ATTRIBUTE = sprite_bytes[n];
}
 */

static void frame(void)
{
    if (picture_ready) {
        sprites_send();
        picture_ready = 0;
        ++pictures;
    }
    sound_frame();
    ++ticks;
}

void tick_wait(void)
{
    uint8_t t;

    sound_fill();
    t = ticks;
    while (t == ticks)
        intrinsic_halt();
    ++seed;
}

void time_start(void)
{
    last_tick = ticks;
    sixths = 0;
    pass_part = 0;
}

#define PASSES_MOST 4                   /* after a slow picture */

uint8_t passes_due(void)
{
    uint8_t n = 0;

    if (last_tick == ticks)
        tick_wait();
    for (; last_tick != ticks; ++last_tick) {
        if (!hz60) {
            ++n;
            continue;
        }
        sixths += 5;
        if (sixths >= 6) {
            sixths -= 6;
            ++n;
        }
    }
    pass_part = (sixths << 5) + (sixths << 3) + (sixths << 1);
    return n > PASSES_MOST ? PASSES_MOST : n;
}

void passes_wait(uint16_t n)
{
    uint8_t due;

    while (n) {
        due = passes_due();
        n -= due > n ? (uint8_t)n : due;
    }
}

void sys_start(void)
{
    uint8_t *table = vectors + (0x20 - ((uint8_t)(uint16_t)vectors & 0x1F));

    hz60 = sp_video_is_60hz();
    sound_start();
    sp_irq_im2_on(table, frame);
}
