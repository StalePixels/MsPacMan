/* Written by tools/art/build.py: what is in data/art.bin. */
#ifndef ART_H
#define ART_H

#define WALL_KINDS 47
#define SP_LADY 0
#define GROUP_LADY 0
#define SP_PACMAN 9
#define GROUP_PACMAN 0
#define SP_GHOST 18
#define GROUP_GHOST 1
#define SP_EYES 26
#define GROUP_EYES 1
#define SP_SCARED 30
#define GROUP_SCARED 5
#define SP_FRUIT 32
#define GROUP_FRUIT 7
#define SP_POWER 39
#define GROUP_POWER 8
#define SP_STORK 42
#define GROUP_STORK 9
#define SP_JUNIOR 48
#define GROUP_JUNIOR 0
#define SPRITES_DRAWN 50         /* then room for the signs */
#define TITLE_BOARD 39
#define ART_PALETTES 0              /* 4 mazes, the title, the stage, the sprites */
#define ART_KINDS 3584
#define CLAPPER_W 56
#define CLAPPER_H 44
#define ART_SCENES 6                 /* the page of the lengths, 2 scenes of 10 words, then the streams */
#define ART_PAGES 8
#define ART_SIZE 65477UL
#define ART_STREAM 1097    /* the longest */

#endif
