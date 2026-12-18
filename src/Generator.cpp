#include "Generator.h"
#include "Scratch.h"


Scratch::Memory Scratch::memory;


// Each step puts back one group, in one of four shapes:
//
//   Stack    2 or 3 blocks slipped into a column at any height (the blocks
//            above are lifted);
//   Row      2 or 3 blocks side by side, one in each of neighbouring
//            columns, all at one height;
//   Column   a new column of 2 or 3 blocks, slid in between two others;
//   Corner   a new column of 1 block, with a block beside it on the floor of
//            the column next to it.
//
// The group takes a colour that none of the blocks around it has. The step
// tries a few places at random; if none has a colour free, it looks at every
// place and picks one of those that has, or finds there is none.
//
// The board is laid out across first (every column, 2 or 3 high), then grows
// up from its lowest columns. A short column left between two full ones is
// hard to fill: whatever goes in touches every colour beside it.
//
// Once every column is there, no stack or row may leave room that no mix of
// stacks and rows could fill exactly, such as a column one short between two
// full ones: with 3 colours that cut the work about 5 times over.

namespace {

    constexpr uint8_t Attempts = 30;            // fresh starts before giving up
    constexpr uint8_t Slack = 1;                // grow columns at most this far above the lowest
    constexpr uint8_t Early_Fill = 7;           // checkpoints: how many tenths full ..
    constexpr uint8_t Late_Fill = 9;
    constexpr uint8_t Early_Tries = 4;          // .. and how often each is gone back to
    constexpr uint8_t Late_Tries = 4;
    constexpr uint8_t Quick_Tries = 30;         // places tried at random before looking at them all

    enum class Shape : uint8_t { Stack, Row, Column, Corner };

    struct Place {
        Shape shape;
        uint8_t x, y, size;     // Corner: x is the new column, y the neighbour's side (0 left, 1 right)
        uint8_t free;           // bit c: colour c is free here
    };

    // The board's colours as bits (bit c for colour c, 0 for empty), with a
    // border of empties, so a neighbour is one lookup with no bounds checks.
    // In the scratch memory: it is rebuilt for each step.

    using Scratch::Pad_X;
    using Scratch::Pad_Y;
    auto &bits = Scratch::memory.generate.bits;

    inline uint8_t nb(int8_t x, int8_t y) {
        return bits[x + Pad_X][y + Pad_Y];
    }

    // Where groups can go on this step, and the colours each place touches.

    class Scan {

        public:

            Random &rng;
            uint8_t allColours;     // bits 1 .. colours
            uint8_t w, h, columns, limit;
            uint8_t heights[Board::Max_Width];

            uint16_t seen = 0;      // places offered with a free colour
            Place chosen;

            Scan(const Board &b, Random &r, uint8_t colours) : rng(r), allColours((uint8_t)(((1u << colours) - 1) << 1)) {

                w = b.width;
                h = b.height;
                columns = b.columns();
                limit = h;

                memset(bits, 0, sizeof bits);
                for (uint8_t x = 0; x < w; x++) {
                    heights[x] = b.columnHeight(x);
                    for (uint8_t y = 0; y < heights[x]; y++) bits[x + Pad_X][y + Pad_Y] = (uint8_t)(1u << b.cell[x][y]);
                }

            }

            // Whether each place fits, and the colours around it if so.

            bool stack(uint8_t x, uint8_t y, uint8_t size, uint8_t &used) const {
                if (x >= columns || heights[x] > limit || heights[x] + size > h || y > heights[x]) return false;
                used = nb(x, y - 1) | nb(x, y);         // below, and the block lifted above
                for (uint8_t r = y; r < y + size; r++) used |= nb(x - 1, r) | nb(x + 1, r);
                return true;
            }

            bool row(uint8_t x0, uint8_t y, uint8_t size, uint8_t &used) const {
                if (x0 + size > columns) return false;
                uint8_t low = h;
                for (uint8_t x = x0; x < x0 + size; x++) {
                    if (heights[x] >= h) return false;
                    if (heights[x] < low) low = heights[x];
                }
                if (low > limit || y > low) return false;
                used = nb(x0 - 1, y) | nb(x0 + size, y);
                for (uint8_t x = x0; x < x0 + size; x++) used |= nb(x, y - 1) | nb(x, y);
                return true;
            }

            // A new column at p: old columns p - 1 and p are its neighbours.
            bool column(uint8_t p, uint8_t size, uint8_t &used) const {
                if (columns >= w || p > columns || size > h) return false;
                used = 0;
                for (uint8_t r = 0; r < size; r++) used |= nb(p - 1, r) | nb(p, r);
                return true;
            }

            // A new column at p, one block high, beside a floor block in old
            // column p - 1 (side 0) or p (side 1).
            bool corner(uint8_t p, uint8_t side, uint8_t &used) const {
                if (columns >= w || p > columns) return false;
                int8_t n = side ? p : p - 1;
                if (n < 0 || n >= columns || heights[n] >= h) return false;
                int8_t other = side ? p - 1 : p;        // the new block's other neighbour
                int8_t outer = side ? p + 1 : p - 2;    // beyond the floor block
                used = nb(other, 0) | nb(outer, 0) | nb(n, 0);
                return true;
            }

            // Every place, each kind in turn: one is chosen at random among
            // those with a free colour (reservoir sampling: one pass, no list).

            void everyColumn() {
                uint8_t used;
                for (uint8_t p = 0; p <= columns; p++) {
                    for (uint8_t size = 2; size <= 3; size++) {
                        if (column(p, size, used)) offer(Shape::Column, p, 0, size, used);
                    }
                    for (uint8_t side = 0; side <= 1; side++) {
                        if (corner(p, side, used)) offer(Shape::Corner, p, side, 2, used);
                    }
                }
            }

            void everyStackAndRow() {
                uint8_t used;
                for (uint8_t x = 0; x < columns; x++) {
                    for (uint8_t size = 2; size <= 3; size++) {
                        for (uint8_t y = 0; y <= heights[x]; y++) {
                            if (stack(x, y, size, used)) offer(Shape::Stack, x, y, size, used);
                            if (row(x, y, size, used)) offer(Shape::Row, x, y, size, used);
                        }
                    }
                }
            }

            // A few places picked at random: most steps find one this way,
            // far quicker than looking at them all.

            bool quickColumn() {
                uint8_t used;
                for (uint8_t t = 0; t < Quick_Tries; t++) {
                    uint8_t p = rng.below(columns + 1);
                    if (rng.below(3) == 0) {
                        uint8_t side = rng.below(2);
                        if (corner(p, side, used) && offer(Shape::Corner, p, side, 2, used)) return true;
                    }
                    else {
                        uint8_t size = 2 + rng.below(2);
                        if (column(p, size, used) && offer(Shape::Column, p, 0, size, used)) return true;
                    }
                }
                return false;
            }

            bool quickStackOrRow() {

                // The columns low enough to grow.
                uint8_t low[Board::Max_Width], n = 0;
                for (uint8_t x = 0; x < columns; x++) if (heights[x] <= limit && heights[x] < h) low[n++] = x;
                if (n == 0) return false;

                uint8_t used;
                for (uint8_t t = 0; t < Quick_Tries; t++) {
                    uint8_t size = 2 + rng.below(2);
                    uint8_t x = low[rng.below(n)];
                    uint8_t y = rng.below(heights[x] + 1);
                    if (rng.below(2)) {
                        if (stack(x, y, size, used) && offer(Shape::Stack, x, y, size, used)) return true;
                    }
                    else {
                        if (x > 0 && rng.below(2)) x--;         // the row may start left of it
                        if (row(x, y, size, used) && offer(Shape::Row, x, y, size, used)) return true;
                    }
                }
                return false;

            }

        private:

            // The room left in column x, after adding n blocks to x0 .. x1.
            int8_t room(int8_t x, uint8_t x0, uint8_t x1, uint8_t n) const {
                if (x < 0 || x >= columns) return 0;
                return (int8_t)(h - heights[x] - ((x >= x0 && x <= x1) ? n : 0));
            }

            // Whether the room left, after adding n blocks to each of columns
            // x0 .. x1, could still be filled exactly: by stacks (2 or more in
            // one column) and rows (1 in each of 2 or 3 neighbouring columns).
            // Before every column is there, any room will do.
            //
            // Only a column with room 1 needs a row, and rows stop at full
            // columns, so only the run of open columns around x0 .. x1 is
            // looked at. Across it, column by column: which (a, b) can come
            // in, a = rows ending in this column, b = rows running on to the
            // next. 3 of each is plenty (bit a * 4 + b of reach).
            bool fillable(uint8_t x0, uint8_t x1, uint8_t n) const {

                if (columns < w) return true;

                int8_t lo = x0, hi = x1;
                while (room(lo - 1, x0, x1, n) > 0) lo--;
                while (room(hi + 1, x0, x1, n) > 0) hi++;

                bool ones = false;
                for (int8_t x = lo; x <= hi; x++) if (room(x, x0, x1, n) == 1) ones = true;
                if (!ones) return true;

                uint16_t reach = 1;                 // nothing coming in
                for (int8_t x = lo; x <= hi; x++) {
                    const int8_t r = room(x, x0, x1, n);
                    uint16_t next = 0;
                    for (uint8_t in = 0; in < 16; in++) {
                        if (!(reach >> in & 1)) continue;
                        const uint8_t a = in >> 2, b = in & 3;
                        for (uint8_t two = 0; two <= 3; two++) {         // rows of 2 starting here
                            for (uint8_t three = 0; three <= 3; three++) {   // rows of 3
                                const int8_t stack = (int8_t)(r - a - b - two - three);
                                if (stack < 0 || stack == 1 || b + two > 3) continue;
                                next |= (uint16_t)(1u << ((b + two) * 4 + three));
                            }
                        }
                    }
                    reach = next;
                    if (!reach) return false;
                }
                return reach & 1;                   // no row left running past the end

            }

            bool offer(Shape shape, uint8_t x, uint8_t y, uint8_t size, uint8_t used) {
                uint8_t free = allColours & ~used;
                if (!free) return false;
                if (shape == Shape::Stack && !fillable(x, x, size)) return false;
                if (shape == Shape::Row && !fillable(x, (uint8_t)(x + size - 1), 1)) return false;
                seen++;
                if (rng.next() % seen == 0) chosen = { shape, x, y, size, free };
                return true;
            }

    };

    inline uint8_t bit(uint8_t colour) {
        return (uint8_t)(1u << colour);
    }

    // Lift column x from row y up by n, leaving n empty cells at y.
    void lift(Board &board, uint8_t x, uint8_t y, uint8_t n) {
        for (int8_t r = board.height - 1; r >= (int8_t)(y + n); r--) {
            board.cell[x][r] = board.cell[x][r - n];
        }
        for (uint8_t r = y; r < y + n; r++) board.cell[x][r] = Board::Empty;
    }

    // Slide columns p .. columns - 1 one to the right, leaving column p empty.
    void openColumn(Board &board, uint8_t p, uint8_t columns) {
        for (uint8_t x = columns; x > p; x--) {
            memcpy(board.cell[x], board.cell[x - 1], Board::Max_Height);
        }
        memset(board.cell[p], Board::Empty, Board::Max_Height);
    }

}


uint8_t Generator::generate(Board &board, uint8_t w, uint8_t h, uint8_t colours, Random &rng, Move solution[Max_Moves]) {

    if (w > Board::Max_Width) w = Board::Max_Width;
    if (h > Board::Max_Height) h = Board::Max_Height;
    if (h < 2) h = 2;
    if (colours > Board::Colours_Max) colours = Board::Colours_Max;
    if (colours < 2) colours = 2;

    const uint16_t total = (uint16_t)w * h;

    // Dead ends come late, so a board that cannot be finished goes back to a
    // checkpoint: the late one a few times, then the early one, and only then
    // starts afresh. The checkpoints are in the scratch memory: two boards is
    // a lot of stack.

    Board *checkpoint = Scratch::memory.generate.checkpoint;
    static const uint8_t Fill[2] = { Early_Fill, Late_Fill };       // tenths full
    static const uint8_t Tries[2] = { Early_Tries, Late_Tries };

    for (uint8_t attempt = 0; attempt < Attempts; attempt++) {

        board.clear(w, h);

        uint8_t count = 0;
        uint8_t savedCount[2];
        uint8_t retries[2] = { 0, 0 };
        bool saved[2] = { false, false };
        Move move;

        while (true) {

            while (count < Max_Moves && putBack(board, colours, rng, move)) {
                solution[Max_Moves - 1 - count] = move;        // put back in this order, so played in the reverse
                count++;
                for (uint8_t i = 0; i < 2; i++) {
                    if (!saved[i] && board.blocksLeft() * 10u >= total * Fill[i]) {
                        checkpoint[i] = board;
                        savedCount[i] = count;
                        saved[i] = true;
                    }
                }
            }

            if (board.blocksLeft() == total) break;

            uint8_t i = 2;
            if (saved[1] && retries[1] < Tries[1]) i = 1;
            else if (saved[0] && retries[0] < Tries[0]) i = 0;
            if (i == 2) break;

            board = checkpoint[i];
            count = savedCount[i];
            retries[i]++;
            if (i == 0) { saved[1] = false; retries[1] = 0; }        // a new late checkpoint on the way back

        }

        if (board.blocksLeft() == total) {

            // The moves were stored from the end of the array: bring them to the front.
            memmove(solution, solution + Max_Moves - count, count * sizeof(Move));

            if (check(board, solution, count)) return count;

        }

    }

    return 0;

}


// Put one group back where a legal move could have taken it from. False when
// the board is full, or no group fits anywhere.
bool Generator::putBack(Board &board, uint8_t colours, Random &rng, Move &move) {

    Scan scan(board, rng, colours);
    const uint8_t columns = scan.columns;

    // Every column first ..

    if (columns < scan.w) {
        if (!scan.quickColumn()) scan.everyColumn();
    }

    // .. then stacks and rows on the lowest columns, or anywhere if none fits there.

    if (!scan.seen) {

        uint8_t lowest = scan.h;
        for (uint8_t x = 0; x < columns; x++) if (scan.heights[x] < lowest) lowest = scan.heights[x];
        if (lowest >= scan.h) return false;         // full

        scan.limit = lowest + Slack;
        if (!scan.quickStackOrRow()) scan.everyStackAndRow();

        if (!scan.seen && scan.limit < scan.h) {
            scan.limit = scan.h;
            if (!scan.quickStackOrRow()) scan.everyStackAndRow();
        }

    }

    if (!scan.seen) return false;

    // Colour it with one of its free colours.

    const Place &p = scan.chosen;
    uint8_t free[Board::Colours_Max], n = 0;
    for (uint8_t c = 1; c <= colours; c++) {
        if (p.free & bit(c)) free[n++] = c;
    }
    const uint8_t colour = free[rng.below(n)];

    switch (p.shape) {

        case Shape::Stack:
            lift(board, p.x, p.y, p.size);
            for (uint8_t r = p.y; r < p.y + p.size; r++) board.cell[p.x][r] = colour;
            move = { p.x, p.y };
            break;

        case Shape::Row:
            for (uint8_t x = p.x; x < p.x + p.size; x++) {
                lift(board, x, p.y, 1);
                board.cell[x][p.y] = colour;
            }
            move = { p.x, p.y };
            break;

        case Shape::Column:
            openColumn(board, p.x, columns);
            for (uint8_t r = 0; r < p.size; r++) board.cell[p.x][r] = colour;
            move = { p.x, 0 };
            break;

        case Shape::Corner: {
            openColumn(board, p.x, columns);
            uint8_t n2 = p.y ? p.x + 1 : p.x - 1;      // the neighbour, after the slide
            lift(board, n2, 0, 1);
            board.cell[n2][0] = colour;
            board.cell[p.x][0] = colour;
            move = { p.x, 0 };
            break;
        }

    }

    // The group must be exactly what was put back (it is, by the choice of
    // colour: this guards the reasoning above).

    Bits mask[Board::Max_Width];
    return board.group(move.x, move.y, mask) == p.size;

}


bool Generator::check(const Board &board, const Move *moves, uint8_t count) {

    Board b = board;
    Bits mask[Board::Max_Width];

    for (uint8_t i = 0; i < count; i++) {
        if (b.group(moves[i].x, moves[i].y, mask) < 2) return false;
        b.remove(mask);
    }

    return b.blocksLeft() == 0;

}
