# SameGame for CHGame

Clear the board by removing groups of two or more touching blocks of the same colour. When a group goes, the blocks above it fall into the gap, and empty columns close up to the left. A group of *n* blocks scores (*n* − 2)², so big groups are worth far more than small ones, and an empty board scores 1000 more.

Every board is dealt so that it can be cleared, and the hint shows the way.

## Controls

| Button | Title | Playing | Menus |
|---|---|---|---|
| D-pad | UP / DOWN pick a row, LEFT / RIGHT change it | Move the cursor | UP / DOWN |
| A | Play (on PLAY), or change the row | Remove the group under the cursor | Choose |
| B | | Undo (up to 16 moves) | Back (pause) |
| SELECT | | Hint | |
| START | Play | Pause | Back (pause) |

Holding START for 3 s goes back to the CHGame menu, as in every CHGame game.

- **Title:** SIZE is SMALL (10 × 9), MEDIUM (12 × 11) or LARGE (15 × 14). COLOURS is 3, 4 or 5. Fewer colours make bigger groups, but they also make it harder to clear the board. The best score for each size and number of colours is kept, and the title shows the one for the chosen setting.
- **The cursor:** the group under it is outlined. A glowing outline means the group can go, and the HUD shows what it is worth. A grey outline means a lone block. White corners mark the cursor's own block.
- **Hint:** SELECT moves the cursor to a group to remove next and flashes it. While every move so far has followed the dealt solution, the hint is instant. Once you leave it, the HUD says THINKING while the solver looks for a new way to clear the board from where you are; you can keep playing meanwhile, and any move stops it. Once it finds one, the hints along that way are instant too. If it finds none, the message says how many moves to undo to get back onto the dealt solution. "NO CLEAR LEFT" means the board certainly can't be cleared now, because a colour is down to one block. "NO HINT FOUND" means the solver gave up, though a clear may still exist.
- **Game over:** comes when the board is empty or no two touching blocks share a colour. The menu offers UNDO (when no moves are left), NEW BOARD, START AGAIN (the same board) and MAIN MENU (back to the title). The pause menu has the same choices, plus RESUME.

## How a board is dealt

[src/Generator.cpp](src/Generator.cpp) plays the game backwards. Starting from an empty board, it puts groups back one at a time until the board is full. Each group it puts back is the exact undo of a legal move:

- it takes a colour that none of the blocks around it has, so removing it later takes just those blocks;
- it goes where removing it would leave everything else as it was: in a column, lifting the blocks above; in a row across neighbouring columns; or as a whole new column.

Playing those moves forwards, last first, clears the board. They are kept as the solution, which is what the hint follows.

The board is laid out across first, then grows from its lowest columns. It never makes a move that leaves room no mix of groups could fill exactly, such as a column one short between two full ones; with 3 colours on LARGE that cut the work about 5 times over. A board that reaches a dead end goes back to a checkpoint 90% of the way, then to one 70% of the way, and only after that starts again. Each deal is checked by replaying its solution before the board is shown.

The class this started from is kept in [original/SameGame.h](original/SameGame.h). It let a new group join blocks of its own colour, and filled the last gap with a single block, so about 1 board in 100 to 300 could not be cleared.

## How a hint is found off the solution

[src/Solver.cpp](src/Solver.cpp) plays the board out from where you are, again and again, until one playout clears it. Each move of a playout:

- is never a group whose removal leaves its colour with a single block, since that block could never go;
- is usually (9 times in 10) the best of up to 8 groups picked at random: the one that leaves the fewest lone blocks (blocks with no neighbour of their colour) in the columns it changes;
- is otherwise any group at all, so that playouts differ.

The first playout that clears the board becomes the hint's path. The solver runs for 6 ms of each frame. It gives up after 2000 playouts or 10 seconds, whichever comes first. Its working memory is shared with the generator ([src/Scratch.h](src/Scratch.h)), so it adds almost nothing to RAM. Dealing a new board clears whatever it found.

In tests on the Mac, from boards wandered 3–13 random moves off the dealt solution, it found a clear on every board tried (27 of 27 in the host test, about 40 of 40 per setting in longer runs). On 3- and 4-colour boards that usually takes 1–5 playouts, and on 5-colour boards from a few to a few hundred. It hasn't been timed on the device. A playout on a large board takes about 0.5 ms on the Mac, perhaps a few hundred times that on the CHGame, so hard positions on large 5-colour boards may run into the 10-second limit there.

## Art

Every image is a PNG in [art/](art/), at the size it is drawn. Edit them with any paint program, then rebuild the image data:

```
python3 scripts/make_art.py
```

This writes [src/images/Sprites.h](src/images/Sprites.h) and [Sprites.cpp](src/images/Sprites.cpp), plus `art/sheet.png` (every sprite at 4× size) so you can check the result.

Every picture is indexed to the game's palette (below). Anything the game draws from art:

- **Blocks:** `Block_08_*`, `Block_10_*` and `Block_12_*` are the board's blocks for LARGE, MEDIUM and SMALL, one file per colour (`_Red`, `_Yellow`, `_Green`, `_Blue`, `_Purple`). Leave the last row and column clear: that is the gap between blocks. The HUD's block icon is the red one.
- **Cursor:** `Cursor_08`, `Cursor_10` and `Cursor_12`, one per size, drawn one pixel up and left of the block, so they are 2 pixels bigger than a cell.
- **Title:** `Title_1` to `Title_4` are さ, め, が and め. A line of LARGE blocks (`Block_08_*`) runs under them and another above the best score. They drop in one after another, centred together and standing on one line, so they may be any width or height (が's dakuten reach above the others).
- **Words:** each `Word_*` is a big heading: PLAY on the title, PAUSED, CLEARED!, NO MORE MOVES and SHUFFLING. They are white, with a black shadow; the game draws them in white or yellow by swapping white (index 1) for that colour, so keep the letters in index 1. Any size works: they are centred.
- **Arrows:** `Arrow_Left` and `Arrow_Right` mark the chosen row on the title and in the menus. They are 6 high, like the font's capitals.
- **Font:** `Font.png` is everything else that is text: the title's options, the menu items, scores, BEST, THINKING, the hint messages and the floating points. It is a sheet of 16 × 4 cells, each 12 × 14, holding the characters from space to `_` in ASCII order (row 1: space to `/`, row 2: `0` to `?`, row 3: `@` to `O`, row 4: `P` to `_`). The letters are drawn by hand as pixels, 4 × 6 with 1 px strokes (I, T, V and Y are 3 wide; M and W are 5): capitals on rows 5 to 10 of each cell (the baseline is row 11), starting at the cell's left edge. A character is as wide as its pixels reach, shadow included, plus 1 blank column (`FONT_GAP` in make_art.py). Space is 3 wide. Lower case is drawn with the capitals. Draw in white (index 1), as with the words.

Still drawn in code: the board's well and rim, the group outline, the menu and message panels, the selection bar and the pop particles.

- **Transparency:** index 15, magenta (#FF00FF) and fully transparent pixels are all see-through.
- **Colours:** the game's 16 colours are `Palettes::Game` in [src/Palettes.h](src/Palettes.h) and `PAL` in `scripts/make_art.py`. Keep the two the same. They are black, white, night, dusk, grey, then each block colour followed by its shade (red, yellow, green, blue, purple), and last the pulse, which the game animates for the outline and so the art treats as clear. A pixel in any other colour becomes the nearest of these.
- **Splash screen:** the `Splash_*` images and the splash's animation come from Dark Trails (Buttons Trail for CHGame), as in Scrambler. They have their own palette, `SPLASH_PAL`.

## Sound

The effects are short sweeps and jingles for the buzzer, in [src/Sounds.cpp](src/Sounds.cpp). A group's pop rises a semitone for each block past two. There is no music. SOUND on the title turns everything off.

## Building

Open `SameGame_CH.ino` in the Arduino IDE with the CHGame board package, then choose board Rev0 or Rev1. Or, without the IDE:

```
sh scripts/build.sh            # both boards; or rev0 / rev1
```

This uses the board package's own compiler and settings, and writes `build/rev0/SameGame_CH.bin` and `build/rev1/SameGame_CH.bin`. A build uses about 26 KB of the 50.9 KB of flash, and 16.8 KB of the 18.4 KB of RAM (including the 2 KB stack and the 8 KB framebuffer).

To pack both into `build/SameGame_CH.chgame` for the SD card menu:

```
python3 scripts/make_chgame.py
```

The menu picture is [docs/cart.png](docs/cart.png), which `python3 scripts/make_cart.py` remakes from the host test's frames. If you add a LICENSE at the top of the sketch, `make_chgame.py` includes it in the package.

## Testing on a computer

```
sh scripts/host_test/run.sh
```

This plays the game on a Mac with stand-ins for the CHGame library. An autopilot does the following:

- goes through the splash and title;
- clears a board of every size and number of colours by following the hints, checking that each one clears and that the score matches a replay of the solution;
- plays a game of random moves, walking the cursor with the D-pad, until no moves are left;
- tries undo from the game-over menu, the pause menu and the save;
- deals boards of every size and number of colours, plays 3–14 random moves off the dealt solution, then follows the solver's hints to the end, checking that each board clears.

It saves a frame of each screen to `scripts/host_test/shots/`. It stops at the first check that fails, or at any undefined behaviour (UBSan, set to trap).
