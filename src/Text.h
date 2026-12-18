#pragma once

#include <stdint.h>


// Text drawn from the font sheet (art/Font.png), and the menus' words and
// arrows (art/Word_*.png, art/Arrow_*.png). In both, the art's white is drawn
// in the colour asked for; its other colours (the black shadow) stay.

namespace Text {

    // How far below a line's y its capitals start (art/Font.png: the baseline
    // is row 11 of a cell, and the capitals are 6 high).
    constexpr int16_t Cap_Top = 5;

    // Draw s with its top-left corner at (x, y). Returns the x after it.
    int16_t draw(int16_t x, int16_t y, const char *s, uint8_t colour);

    // The width of s, for centring.
    int16_t width(const char *s);

    // Draw s centred across the screen.
    void centre(int16_t y, const char *s, uint8_t colour);

    // Draw a word (or any picture) with its white in colour.
    void picture(const uint8_t *sprite, int16_t x, int16_t y, uint8_t colour);
    void pictureCentred(const uint8_t *sprite, int16_t y, uint8_t colour);

}
