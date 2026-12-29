/* The pages above 11, and the windows.
 *
 * 18 to 27     Layer 2, 320 x 256
 * 28, 29       SPO/OGE: where the files are on the card
 * 32, 33       bank rules (16)
 * 34, 35       bank view (17)
 * 40 to 42     SPO/OGE: pages boot and disk, and the index of the pictures
 * 44           the dots and the colours of the maze
 * 45, 46       the dots of each player, while the other one plays
 * 47           what is behind the clapperboard
 * 48 to 52     the original: DATA_TAPE, from address 0x62C7
 * 64 to 73     our own art, data/art.bin
 */
#ifndef PAGES_H
#define PAGES_H

#include <stdint.h>
#include <arch/zxn.h>

#include "art.h"

#define PAGE_L2       18
#define BANK_RULES    16
#define BANK_VIEW     17
#define PAGE_FIELD    44
#define PAGE_KEPT     45
#define PAGE_BEHIND   47
#define PAGE_TAPE     48
#define PAGE_ART      64

#define TAPE_FIRST    0x62C7        /* the address of its first byte */

/* MMU2 and MMU3 are windows. The rules have PAGE_FIELD in MMU2. Everything else maps
 * what it needs, and nothing expects to find a window as it was. */
#define WIN_A         0x4000        /* MMU2 */
#define WIN_B         0x6000        /* MMU3 */

#define field         ((uint8_t *)WIN_A)                /* 23 rows of cells, 256 bytes each */
#define colour        ((uint8_t *)(WIN_A + 23 * 256))   /* 24 rows of 32 */

/* A byte of the original by its address, through MMU3, to the end of its page. */
uint8_t *tape_at(uint16_t address);
#define ORIG(a)       tape_at(a)

#endif
