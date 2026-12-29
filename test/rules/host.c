/* The rules of the game on this computer. */
#include <string.h>
#include "../../src/rules/rules.c"

uint8_t mem[65536], field[23 * 256], colour[24 * 32];
uint8_t chance[1 << 20];
uint32_t chance_n;
static uint8_t kept[2][23 * 256];

uint8_t next_random(void);
extern uint8_t lfsr;
uint8_t rules_random(void) { return lfsr ? next_random() : chance[chance_n++ & 0xFFFFF]; }
void dots_save(uint8_t p) { memcpy(kept[p], field, sizeof field); }
void dots_load(uint8_t p)
{
    memcpy(field, kept[p], sizeof field);
    memcpy(colour, mem + O_MAZES + maze * 0x600 + 0x300, sizeof colour);
}
uint8_t runs_count(void) { return runs_done; }
void runs_set(int n) { runs_done = n; }
uint8_t blink_count(void) { return blink; }
void blink_set(int n) { blink = n; }
/* The random numbers of src/sys.c, when lfsr is on. */
uint8_t lfsr;
uint16_t seed;
uint8_t next_random(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)(seed >> 4) & 0x7F;
}
/* The state as the Next has it in memory, without gaps. */
uint16_t state_out(uint8_t *to)
{
    uint8_t *p = to, n;

    for (n = 0; n != 6; ++n) {
        memcpy(p, &who[n], 17);
        p += 17;
        *p++ = (uint8_t)who[n].base; *p++ = who[n].base >> 8;
        *p++ = (uint8_t)who[n].image; *p++ = who[n].image >> 8;
        *p++ = (uint8_t)who[n].image_was; *p++ = who[n].image_was >> 8;
    }
    for (n = 0; n != 2; ++n) {
        *p++ = (uint8_t)players[n].score; *p++ = players[n].score >> 8;
        *p++ = players[n].lives; *p++ = players[n].level; *p++ = players[n].dots;
    }
    return p - to;
}
