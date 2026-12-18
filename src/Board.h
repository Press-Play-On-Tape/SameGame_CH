#pragma once

#include <stdint.h>
#include <string.h>


// The board: columns of blocks standing on the floor, packed to the left.
//
// cell[x][y] holds a colour, 1 .. Colours_Max, or Empty; y = 0 is the BOTTOM
// row. A column never has a gap under a block, and no empty column stands
// left of a full one: removing a group lets the blocks above fall, then
// closes up the empty columns (remove()).
//
// Groups are found with a bit per row: mask[x] has bit y set for each cell
// of column x in the group. A flood fill is then a few ORs and ANDs per
// column, repeated until the group stops growing.

using Bits = uint16_t;

class Board {

    public:

        static constexpr uint8_t Max_Width = 15;
        static constexpr uint8_t Max_Height = 15;
        static constexpr uint8_t Colours_Max = 5;
        static constexpr uint8_t Empty = 0;

        uint8_t cell[Max_Width][Max_Height];
        uint8_t width;
        uint8_t height;

    public:

        void clear(uint8_t w, uint8_t h) {
            width = w;
            height = h;
            memset(cell, Empty, sizeof cell);
        }

        uint8_t at(int8_t x, int8_t y) const {
            if (x < 0 || y < 0 || x >= width || y >= height) return Empty;
            return cell[x][y];
        }

        uint8_t columnHeight(uint8_t x) const {
            uint8_t h = 0;
            while (h < height && cell[x][h] != Empty) h++;
            return h;
        }

        uint8_t columns() const {
            uint8_t n = 0;
            while (n < width && cell[n][0] != Empty) n++;
            return n;
        }

        uint16_t blocksLeft() const {
            uint16_t n = 0;
            for (uint8_t x = 0; x < width; x++) n += columnHeight(x);
            return n;
        }

        // The group of same-coloured blocks joined to (x, y), into mask[0 ..
        // width - 1]. Returns its size: 0 for an empty cell.
        uint8_t group(uint8_t x, uint8_t y, Bits mask[Max_Width]) const {

            memset(mask, 0, sizeof(Bits) * Max_Width);
            uint8_t colour = at(x, y);
            if (colour == Empty) return 0;

            Bits same[Max_Width];
            for (uint8_t c = 0; c < width; c++) same[c] = colourMask(c, colour);

            mask[x] = (Bits)(1u << y);

            bool grew = true;
            while (grew) {
                grew = false;
                for (uint8_t c = 0; c < width; c++) {
                    Bits m = mask[c] | (Bits)(mask[c] << 1) | (Bits)(mask[c] >> 1);
                    if (c > 0) m |= mask[c - 1];
                    if (c + 1 < width) m |= mask[c + 1];
                    m &= same[c];
                    if (m != mask[c]) { mask[c] = m; grew = true; }
                }
            }

            uint8_t n = 0;
            for (uint8_t c = 0; c < width; c++) n += popCount(mask[c]);
            return n;

        }

        // Take out the blocks in mask: those above fall, then empty columns
        // close up to the left.
        void remove(const Bits mask[Max_Width]) {

            uint8_t to = 0;

            for (uint8_t x = 0; x < width; x++) {

                uint8_t y2 = 0;
                for (uint8_t y = 0; y < height; y++) {
                    uint8_t c = cell[x][y];
                    if (c != Empty && !(mask[x] & (1u << y))) cell[x][y2++] = c;
                }
                while (y2 < height) cell[x][y2++] = Empty;

                if (cell[x][0] != Empty) {
                    if (to != x) memcpy(cell[to], cell[x], Max_Height);
                    to++;
                }

            }

            for (uint8_t x = to; x < width; x++) memset(cell[x], Empty, Max_Height);

        }

        // Whether any two touching blocks share a colour.
        bool hasMoves() const {
            for (uint8_t x = 0; x < width; x++) {
                for (uint8_t y = 0; y < height; y++) {
                    uint8_t c = cell[x][y];
                    if (c == Empty) break;
                    if (y + 1 < height && cell[x][y + 1] == c) return true;
                    if (x + 1 < width && cell[x + 1][y] == c) return true;
                }
            }
            return false;
        }

        static uint8_t popCount(Bits m) {
            uint8_t n = 0;
            while (m) { m &= (Bits)(m - 1); n++; }
            return n;
        }

        // SameGame's usual score for a group of n: (n - 2) squared.
        static uint16_t points(uint8_t n) {
            return n < 2 ? 0 : (uint16_t)(n - 2) * (n - 2);
        }

    private:

        Bits colourMask(uint8_t x, uint8_t colour) const {
            Bits m = 0;
            for (uint8_t y = 0; y < height; y++) {
                if (cell[x][y] == colour) m |= (Bits)(1u << y);
            }
            return m;
        }

};
