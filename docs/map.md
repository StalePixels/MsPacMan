# The original's file

`MSPACMAN.TAP`, 47418 bytes, CRC32 05E8246D. It is Ms. Pac-Man for the 48K Spectrum, by Atarisoft, 1983. `tools/map/map.json` lists every item with its place, and `python3 tools/map/check.py` decodes them all to `build/map/items/`.

## The tape

Standard blocks of the ROM: a BASIC program, a loader, the screen and the game. The loader reads the screen (file offset 251, 6912 bytes) and then the game, which it moves up by 0x4E5. The game runs from 0x62C7 and starts at 0xDCDE.

    offset in the file = 7168 + (address - 0x62C7)

Nothing is packed or scrambled. The game makes no call to the ROM.

## The screen

The maze is 24 rows of 32 characters. Row 0 has the scores, rows 1 to 22 the maze, row 23 the lives and the fruit. Each maze is 768 character codes and then 768 attributes.

**The attributes are the map.** A cell with bit 6 (bright) is free, and all others are walls. The colour says what is in a cell: one colour for a dot, one for an energizer, and one for the door of the house.

| Maze | Levels | At | Dot | Energizer | Door | Dots | Rows of the tunnels |
|---|---|---|---|---|---|---|---|
| 1 | 1, 2 | 0x8000 | 0x44 | 0x45 | 0x04 | 198 | 0x40, 0x68 |
| 2 | 3 to 5 | 0x8600 | 0x47 | 0x46 | 0x06 | 222 | 0x10, 0x88 |
| 3 | 6 to 9 | 0x8C00 | 0x42 | 0x43 | 0x02 | 216 | 0x38, 0x38 |
| 4 | 10 and up | 0x9200 | 0x47 | 0x45 | 0x07 | 212 | 0x50, 0x60 |

"Dots" has the 4 energizers in it. These numbers are in instructions: the counts of dots at 0xCFFC, 0xD007, 0xD012 and 0xD019, and the colours in the routines at 0xDFCB, 0xDFF6, 0xE021 and 0xE048, each with the door at 12, the dot at 17 and the energizer at 22. Characters are 8 bytes each from 0x9E00. The logo of the title has a font of its own at 0x62C8.

A dot is 2 x 2 pixels, in lines 3 and 4 of a row. It is most often the last pixel of one cell and the first of the next. Some start one pixel to the side.

## The characters

Each has a record of 32 bytes. The records at 0xB300 are the fruit, ghosts 1 to 4, and the player. They start from 0xB510 at each try.

| Offset | What |
|---|---|
| 0, 1 | x, y in pixels |
| 2, 3 | dx, dy for each move |
| 4, 13 | passes from move to move, and those left |
| 5 | 0 stands still, 255 goes, another number: moves left |
| 6 | 0: not there |
| 7, 8 | its picture |
| 9 | its attribute |
| 12 | y and 7, set by a move up or down |
| 23 | flags: 1 scared, 2 in the house, 4 eyes, 8 the last turn was up or down, 16 it moved, 64 fruit, 128 player |
| 24, 25 | x and 7, set by a move left or right, and the one before |
| 26, 27 | its first picture |
| 28 | pixels for each move |
| 30, 31 | the dx and dy that it wants |

A picture is 16 pixels wide and 8 high, one column of 8 bytes after another. For a move left or right there are 8, each one pixel further to the right and 3 columns wide. For a move up or down there are 8 of 2 columns, for y and 7. From the first picture: left at 0, right at 0xC0, up at 0x180, down at 0x200, and for a ghost scared at 0x280 (left or right) and 0x340 (up or down).

## Time

The game does all of its work in the interrupt: it draws, moves everyone, reads the keys and plays one tone. That is a **pass**, and there are 50 in a second in every mode. Between two passes the main loop looks at what happened. It runs about 14 times in a pass. The sound of a dot is in the main loop, so for about one pass after a dot it does not run.

| | In 1/50 s |
|---|---|
| start of a game | 13 notes with "PLAYER ONE" and "READY!", then 11 notes with everyone in place |
| "READY!" at each other try | 73 |
| death | still 25, first picture 24, then 10 pictures with their sound, 90 in all, then 49 |
| end of a maze | still 73. Mazes 1 and 4: 18, then white 19 and coloured 19, three times. Mazes 2 and 3: 91 first, and white is 18 |
| "GAME OVER" | 146, or until SPACE |
| title to demo | 1410 |

Each energizer, ghost, fruit and extra life stops the game for the length of its sound.

## One pass

1. The player is drawn, and touches things (below).
2. The fruit, the ghosts 1 to 4 and the player move, in this order.
3. The energizers and "1UP" are there for 12 passes and away for 12. While the ghosts are at the end of their fear, they change colour at the same times.
4. The keys. Right wins over left and down over up.
5. The siren.

**A place is free** when the cells under the 16 x 8 pixels are: 2 columns, or 3 when x is not a multiple of 8, and 2 rows when y is not. The door is free for eyes and for a ghost in the house.

**The tunnels.** x goes from 8 to 255. A move that ends below 8 goes on at the other side: 8 is added when dx is positive, and taken away when it is negative. Column 32 is column 1.

**The player.** She moves 1 pixel in each pass. A key sets the wanted dx or dy, and it stays wanted. A turn happens as soon as the place is free, and then both wishes are cleared. If not, she goes straight on. A key for only one axis clears the wish for the other. At a dot she stands still until the main loop has seen it.

**Touching.** Her picture is compared with the dots, pixel by pixel, column by column from the left and each from the top. The first pixel in a column that meets something decides by the colour of its cell. Her pixels then take the dots away. A dot that is met twice counts twice, which does not happen on any way through a maze.

**Ghosts** move 1 pixel in a pass. In the rows of the tunnels, in levels 1 to 3, they move in every second pass when x is less than 0x19 or at least 0xE0. At y 0x48 and x from 0x78 to 0x87, above the door, they go straight on. Else each takes a random number r of 7 bits:

| Ghost | |
|---|---|
| 1, magenta | hunts when bit 2 of r is 0 |
| 2, amber | turns by bit 0 of r alone |
| 3, green | hunts when bit 1 of r is 0 |
| 4, red | hunts when bit 0 of r is 0 |

To hunt is to look at the axis on which it does not move: when the player is not on the same line, it tries to turn to her side. If the turn is not free it goes straight on. At a wall it tries the other axis, first the way it last wanted there and then the other way.

**The house.** Ghosts 1 to 3 start inside and wait. They may leave when the high byte of the count of passes is 1 for ghost 1, 2 for ghost 3 and 3 for ghost 2, and only while no energizer works. The count starts at 0, 0x100, 0x200 and 0x300 in the four mazes, at 0x400 when maze 4 comes again, and at 0x100 after a death. A ghost goes up when it can and else to its side, and is free at y 0x48.

**Scared.** An energizer turns all ghosts that are free round, and all move in every second pass. Half of the time, by bit 0 of r, a scared ghost goes straight on, and else it turns away from her. It lasts 0x300 - 0x40 x level passes, so nothing from level 12 on. In the last 128 passes the ghosts flash.

**Eyes** move 2 pixels in a pass. They turn only where x (or y) is a multiple of 8, towards the place in the ghost's first record. There the ghost starts again. When another energizer is eaten meanwhile, the eyes are slow too.

## The main loop

1. A dot: 1 point. An energizer: 5 points. The panel shows ten times the points.
2. When the count of dots is the count of the maze, the maze is done.
3. **Meeting:** after her picture met something that is not a wall, everyone with less than 5 pixels between their y and less than 7 between their x meets her. Eyes do not.
4. The end of the fear.
5. **Fruit:** when the count of passes is over 0x500 and there is no fruit, one comes in by one of the 4 ends of the tunnels, by bits 3 and 1 of r, and goes to another one. It goes at the pace of its record, turns by chance half of the time, and is gone at its goal. The count then starts at 0.
6. **Turning round:** every 100th run of the loop, if the low byte of the count is 0x40, the ghosts that are not scared turn round.

| Fruit | cherry | strawberry | orange | pretzel | apple | pear | banana |
|---|---|---|---|---|---|---|---|
| Level | 1 | 2 | 3 | 4 | 5 | 6 | 7 and up |
| Points | 100 | 200 | 500 | 700 | 1000 | 2000 | 5000 |

The player starts with 5 lives. An extra life comes once for each player, at 10000.

With two players, they take turns after each lost life, and each keeps the maze as it was. A player who has no point yet gets a whole maze.

**The demo** starts from the title when no key is pressed. It is maze 1 with one life. She turns at 12 places that are in the code from 0xE0F2, and the ghosts do as they like.

## Faults

- The signs over caught ghosts say 200, 400, 800 and 1600. The score gets 200, 400, 600 and 800.
- Eyes slow down when another energizer is eaten.
- From level 12 on, an energizer only turns the ghosts round.

## The sound

The speaker is the only sound. A tone has a period p and a number of cycles. In a cycle the speaker is on for 26p + 29 T-states and off for 26p + 82. A list has a byte for p and a byte for the cycles of each tone.

| Sound | When | Tones |
|---|---|---|
| siren | each pass | the first 8 of the list at 0xC8D8, again and again |
| energizer | each pass while it works | the 7 phrases of 7 tones of that list, each 3 times. The last goes on |
| eyes | while there are eyes | the last 5 of that list with 2 more cycles, in every second pass, with a rest |
| fruit | each 20th pass, in place of the siren | 0x70 x 3 |
| dot | | 0x80 x 3, 0x40 x 5, twice |
| energizer eaten | | 0x30 x 32, 0x20 x 32, twice |
| ghost | | the whole list, each with 32 cycles |
| fruit eaten | | 0x600 to 0x200 in 5 steps, 5 cycles each |
| extra life | | 0x60 x 16, 0x30 x 32, twice |
| death | | 10 times 5 tones up and 5 down: the period starts at 0x200 with 1 cycle, 5 times less 0x64 and a cycle more, then 5 times plus 0x6A and a cycle less |
| jingle | start | 24 notes at 0xC9EE |
| two ghosts bump | act 1 | 0x80 x 5 |

The tones of a pass and the longer sounds come at the same time: the interrupt plays the first, and the main loop the others.

## The intermissions

Act 1 comes before level 3, act 2 before level 6, act 3 before level 10. Each starts with a clapperboard, which moves in passes 25, 28, 30 and 32 and goes in pass 80, and has a list of notes. The actors have records like the others, from 0x9BC0, 0x9C40 and 0x9C80.

- **They meet**, 556 passes. Pac-Man with ghost 1 behind him goes right, and Ms. Pac-Man with ghost 4 goes left, in two rows. They come back towards each other in one row, the two go up, and the ghosts bump. A heart and a kiss.
- **The chase**, 1177 passes. The two run across 5 times, in turns one before the other. The last 2 times they are three times as fast.
- **Junior**, 661 passes. The stork flies to the left and lets the bundle go at x 0xA2. It falls to y 0xA8, jumps along the ground, and at x 0x50 it is Junior.

## Not used by this program

The BASIC program, the loader and the game's code. The white mazes at 0xE200 and 0xE800, because the walls flash by their colours here. The pictures of the characters, but for the pixels with which the player touches things. A line of text at 0x9D80 that the original never shows, and the remains of a machine code monitor at 0x6500.
