#include <Arduino.h>
#include "Solver.h"
#include "Scratch.h"


namespace {

    constexpr uint8_t Sample = 8;               // groups looked at closely each move
    constexpr uint8_t Wander = 10;              // percent of moves picked at random
    constexpr uint8_t None = 0xFF;

    auto &S = Scratch::memory.solve;

    void countColours(const Board &b, uint8_t counts[Board::Colours_Max + 1]) {
        memset(counts, 0, Board::Colours_Max + 1);
        for (uint8_t x = 0; x < b.width; x++) {
            for (uint8_t y = 0; y < b.height; y++) {
                uint8_t c = b.cell[x][y];
                if (c == Board::Empty) break;
                counts[c]++;
            }
        }
    }

    // Label every block with its group (S.label), and list the groups that
    // may go: two or more blocks, not leaving their colour with one block.
    // Returns how many; a group's first block (bottom of its leftmost column)
    // is found from its label by firstOf().
    uint8_t findGroups(const Board &b, const uint8_t counts[]) {

        uint8_t stack[Board::Max_Width * Board::Max_Height];     // a block is pushed once
        const uint8_t columns = b.columns();
        uint8_t groups = 0, candidates = 0;

        memset(S.label, None, sizeof S.label);

        for (uint8_t x = 0; x < columns; x++) {
            for (uint8_t y = 0; y < b.height; y++) {

                const uint8_t c = b.cell[x][y];
                if (c == Board::Empty) break;
                if (S.label[x][y] != None) continue;

                const uint8_t id = groups++;
                uint8_t n = 0, sp = 0;
                S.label[x][y] = id;
                stack[sp++] = (uint8_t)(x << 4 | y);

                while (sp) {
                    const uint8_t p = stack[--sp];
                    const uint8_t cx = p >> 4, cy = p & 15;
                    n++;
                    if (cx > 0 && b.cell[cx - 1][cy] == c && S.label[cx - 1][cy] == None)          { S.label[cx - 1][cy] = id; stack[sp++] = (uint8_t)((cx - 1) << 4 | cy); }
                    if (cx + 1 < columns && b.cell[cx + 1][cy] == c && S.label[cx + 1][cy] == None) { S.label[cx + 1][cy] = id; stack[sp++] = (uint8_t)((cx + 1) << 4 | cy); }
                    if (cy > 0 && b.cell[cx][cy - 1] == c && S.label[cx][cy - 1] == None)          { S.label[cx][cy - 1] = id; stack[sp++] = (uint8_t)(cx << 4 | (cy - 1)); }
                    if (cy + 1 < b.height && b.cell[cx][cy + 1] == c && S.label[cx][cy + 1] == None) { S.label[cx][cy + 1] = id; stack[sp++] = (uint8_t)(cx << 4 | (cy + 1)); }
                }

                if (n >= 2 && counts[c] - n != 1 && candidates < Scratch::Max_Groups) {
                    S.candidate[candidates] = id;
                    S.size[candidates] = n;
                    candidates++;
                }

            }
        }

        return candidates;

    }

    // The group with this label as a mask, and the columns it spans.
    void maskOf(const Board &b, uint8_t id, Bits mask[Board::Max_Width], uint8_t &x0, uint8_t &x1, uint8_t &first) {
        memset(mask, 0, sizeof(Bits) * Board::Max_Width);
        bool seen = false;
        for (uint8_t x = 0; x < b.width; x++) {
            for (uint8_t y = 0; y < b.height; y++) {
                if (S.label[x][y] != id) continue;
                if (!seen) { x0 = x; first = (uint8_t)(x << 4 | y); seen = true; }
                x1 = x;
                mask[x] |= (Bits)(1u << y);
            }
        }
    }

    // Blocks in columns x0 .. x1 with no neighbour of their colour.
    int lonely(const Board &b, int x0, int x1) {
        const int columns = b.columns();
        if (x0 < 0) x0 = 0;
        if (x1 >= columns) x1 = columns - 1;
        int n = 0;
        for (int x = x0; x <= x1; x++) {
            for (int y = 0; y < b.height; y++) {
                const uint8_t c = b.cell[x][y];
                if (c == Board::Empty) break;
                if (y + 1 < b.height && b.cell[x][y + 1] == c) continue;
                if (y > 0 && b.cell[x][y - 1] == c) continue;
                if (x > 0 && b.cell[x - 1][y] == c) continue;
                if (x + 1 < columns && b.cell[x + 1][y] == c) continue;
                n++;
            }
        }
        return n;
    }

}


bool Solver::dead(const Board &board) {

    uint8_t counts[Board::Colours_Max + 1];
    countColours(board, counts);
    for (uint8_t c = 1; c <= Board::Colours_Max; c++) {
        if (counts[c] == 1) return true;
    }
    return false;

}


void Solver::start(const Board *board, uint32_t seed) {

    root = board;
    rng.seed(seed);
    playouts = 0;
    count = 0;
    playing = false;
    status = dead(*board) ? Status::GaveUp : Status::Working;

}


Move Solver::path(uint8_t i) const {
    return { (uint8_t)(S.path[i] >> 4), (uint8_t)(S.path[i] & 15) };
}


Solver::Status Solver::step(uint32_t microseconds) {

    const uint32_t from = micros();

    while (status == Status::Working) {

        if (!playing) {
            if (playouts >= Max_Playouts) { status = Status::GaveUp; break; }
            S.work = *root;
            countColours(S.work, counts);
            count = 0;
            playing = true;
            playouts++;
        }

        const int8_t r = move();
        if (r > 0) status = Status::Found;
        else if (r < 0) playing = false;

        if ((uint32_t)(micros() - from) >= microseconds) break;

    }

    return status;

}


// One move of the playout: 1 if the board is then clear, -1 if it is stuck,
// 0 to go on.
int8_t Solver::move() {

    Board &b = S.work;
    if (b.columns() == 0) return 1;

    const uint8_t n = findGroups(b, counts);
    if (n == 0) return -1;

    Bits mask[Board::Max_Width];
    uint8_t x0, x1, first;
    uint8_t pick = rng.below(n);

    if (n > 1 && rng.below(100) >= Wander) {

        // Up to Sample of them, shuffled to the front, and the one that
        // leaves the fewest lone blocks around it (random among equals).
        const uint8_t take = n < Sample ? n : Sample;
        for (uint8_t k = 0; k < take; k++) {
            uint8_t j = (uint8_t)(k + rng.below(n - k));
            uint8_t t = S.candidate[k]; S.candidate[k] = S.candidate[j]; S.candidate[j] = t;
            t = S.size[k]; S.size[k] = S.size[j]; S.size[j] = t;
        }

        int best = 0x7FFF;
        uint8_t ties = 0;

        for (uint8_t k = 0; k < take; k++) {

            maskOf(b, S.candidate[k], mask, x0, x1, first);

            uint8_t emptied = 0;
            for (uint8_t x = x0; x <= x1; x++) {
                if (Board::popCount(mask[x]) == b.columnHeight(x)) emptied++;
            }

            const int before = lonely(b, x0 - 1, x1 + 1);
            Board after = b;
            after.remove(mask);
            const int score = lonely(after, x0 - 1, x1 + 1 - emptied) - before;

            if (score < best) { best = score; ties = 1; pick = k; }
            else if (score == best && rng.next() % ++ties == 0) pick = k;

        }

    }

    maskOf(b, S.candidate[pick], mask, x0, x1, first);
    counts[b.cell[first >> 4][first & 15]] -= S.size[pick];
    b.remove(mask);
    S.path[count++] = first;

    return b.columns() == 0 ? 1 : 0;

}
