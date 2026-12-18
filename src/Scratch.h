#pragma once

#include <stdint.h>
#include "Board.h"


// Working memory shared by the generator (while a board is dealt) and the
// solver (while a hint is thought about during play). They never run at the
// same time, and RAM is short, so they take turns with one block of it.
// Dealing a board wipes whatever the solver had found.

namespace Scratch {

    constexpr int8_t Pad_X = 2, Pad_Y = 1;
    constexpr uint8_t Max_Groups = Board::Max_Width * Board::Max_Height / 2;

    struct Generate {
        Board checkpoint[2];
        // The board's colours as bits, with a border of empties (Generator.cpp).
        uint8_t bits[Board::Max_Width + 2 * Pad_X][Board::Max_Height + 2 * Pad_Y];
    };

    struct Solve {
        Board work;                                         // the board as a playout goes
        uint8_t path[Max_Groups];                           // its moves so far, x << 4 | y
        uint8_t label[Board::Max_Width][Board::Max_Height]; // each block's group
        uint8_t candidate[Max_Groups];                      // groups that may go, by label
        uint8_t size[Max_Groups];                           // their sizes
    };

    union Memory {
        Generate generate;
        Solve solve;
    };

    extern Memory memory;

}
