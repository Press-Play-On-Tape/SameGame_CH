#pragma once

#include <stdint.h>
#include "Board.h"
#include "Generator.h"
#include "Random.h"


// Looks for a way to clear the board from wherever the player has got to: the
// hint once they have left the dealt solution.
//
// It plays the board out again and again from the start position until a
// playout clears it. Each move of a playout:
//
//   - is never one that leaves a colour with a single block, which could
//     then never go;
//   - is usually (9 times in 10) the best of up to 8 groups picked at random:
//     the one that leaves the fewest lone blocks (blocks with no neighbour of
//     their colour) in the columns it changes;
//   - otherwise is any of them, so that playouts differ.
//
// It runs in slices (step()), so the screen keeps moving while it thinks.
// Its working memory is Scratch::memory.solve, shared with the generator.
//
// It cannot prove that a board has no clear, except when some colour is
// already down to one block (dead()). Otherwise it gives up after a number
// of playouts.

class Solver {

    public:

        enum class Status : uint8_t { Idle, Working, Found, GaveUp };

        static constexpr uint16_t Max_Playouts = 2000;

        Status status = Status::Idle;
        uint16_t playouts;

        // Start on this board. It must not change while the solver works
        // (stop() first).
        void start(const Board *board, uint32_t seed);
        void stop() { status = Status::Idle; }

        // Think for about this long. Found: path() holds the clear.
        Status step(uint32_t microseconds);

        uint8_t pathCount() const { return count; }
        Move path(uint8_t i) const;

        // Some colour is down to one block: this board can never be cleared.
        static bool dead(const Board &board);

    private:

        const Board *root;
        Random rng;
        uint8_t counts[Board::Colours_Max + 1];     // blocks of each colour on the work board
        uint8_t count;                              // moves in this playout
        bool playing;                               // a playout is under way

        int8_t move();

};
