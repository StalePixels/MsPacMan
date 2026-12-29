/* The four ways to play, as the original has them. */
#include <stdint.h>
#include <z80.h>

#include "game.h"

uint8_t control;

uint8_t row_read(uint8_t high) { return (uint8_t)~z80_inp((uint16_t)high << 8 | 0xFE) & 0x1F; }

uint8_t keys_read(void)
{
    uint8_t k = 0, r;

    switch (control) {
    case KEYS_QAOP:
        r = row_read(0xDF);
        if (r & 2)
            k |= K_LEFT;                /* O */
        if (r & 1)
            k |= K_RIGHT;               /* P */
        if (row_read(0xFB) & 1)
            k |= K_UP;                  /* Q */
        if (row_read(0xFD) & 1)
            k |= K_DOWN;                /* A */
        return k;
    case KEYS_CURSOR:
        if (row_read(0xF7) & 0x10)
            k |= K_LEFT;                /* 5 */
        r = row_read(0xEF);
        if (r & 0x10)
            k |= K_DOWN;                /* 6 */
        if (r & 8)
            k |= K_UP;                  /* 7 */
        if (r & 4)
            k |= K_RIGHT;               /* 8 */
        return k;
    case KEYS_KEMPSTON:
        r = z80_inp(0x1F);
        if (r & 1)
            k |= K_RIGHT;
        if (r & 2)
            k |= K_LEFT;
        if (r & 4)
            k |= K_DOWN;
        if (r & 8)
            k |= K_UP;
        return k;
    }
    r = row_read(0xEF);
    if (r & 0x10)
        k |= K_LEFT;                    /* 6 */
    if (r & 8)
        k |= K_RIGHT;                   /* 7 */
    if (r & 4)
        k |= K_DOWN;                    /* 8 */
    if (r & 2)
        k |= K_UP;                      /* 9 */
    return k;
}
