#pragma once

#include <stdint.h>
#include "Board.h"
#include "Random.h"


// Deals a board that can always be cleared.
//
// It plays SameGame backwards: from an empty board it puts groups back, one
// at a time, until the board is full. Each group put back is the exact undo
// of a legal move: it must not touch a block of its own colour (or removing
// it would take that block too), and it goes where removing it would leave
// everything else as it was (blocks above it lifted, or a whole new column
// slid in). Playing those moves forwards, last first, clears the board, and
// they are kept as the solution, for hints.
//
// This replaces original/SameGame.h, which let a new group join others of
// its colour and filled a last gap with a single block: about 1 board in
// 100 to 300 could not be cleared.

struct Move {
    uint8_t x;      // a block of the group to remove ..
    uint8_t y;      // .. on the board as it is at that move
};

class Generator {

    public:

        static constexpr uint8_t Max_Moves = Board::Max_Width * Board::Max_Height / 2;

        // Fills board (w x h, colours 1 .. colours) and writes the moves that
        // clear it, in the order they are played, to solution. Returns the
        // number of moves (0 only if every attempt failed, which the host
        // tests have never seen).
        static uint8_t generate(Board &board, uint8_t w, uint8_t h, uint8_t colours, Random &rng, Move solution[Max_Moves]);

        // Whether playing moves[0 .. count - 1] on board clears it.
        static bool check(const Board &board, const Move *moves, uint8_t count);

    private:

        static bool putBack(Board &board, uint8_t colours, Random &rng, Move &move);

};
