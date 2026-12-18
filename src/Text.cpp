#include <CHGame.h>
#include "Text.h"
#include "Palettes.h"
#include "images/Sprites.h"


namespace {

    // The art's white as colour; everything else as drawn.
    const uint8_t *whiteAs(uint8_t colour) {
        static uint8_t remap[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
        remap[Colour::White] = colour;
        return remap;
    }

    // The font's character for c (lower case as upper), or -1 for none.
    int8_t index(char c) {
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        int i = c - Images::Font_First;
        return (i >= 0 && i < Images::Font_Count) ? (int8_t)i : -1;
    }

}


namespace Text {

    int16_t draw(int16_t x, int16_t y, const char *s, uint8_t colour) {

        const uint8_t *remap = whiteAs(colour);

        for (; *s; s++) {
            const int8_t i = index(*s);
            if (i < 0) continue;
            if (Images::Font[i]) gfx_sprite4(Images::Font[i], x, y, remap);
            x += Images::Font_Width[i];
        }

        return x;

    }

    int16_t width(const char *s) {

        int16_t w = 0;
        for (; *s; s++) {
            const int8_t i = index(*s);
            if (i >= 0) w += Images::Font_Width[i];
        }
        return w;

    }

    void centre(int16_t y, const char *s, uint8_t colour) {
        draw((128 - width(s)) / 2, y, s, colour);
    }

    void picture(const uint8_t *sprite, int16_t x, int16_t y, uint8_t colour) {
        gfx_sprite4(sprite, x, y, whiteAs(colour));
    }

    void pictureCentred(const uint8_t *sprite, int16_t y, uint8_t colour) {
        picture(sprite, (128 - sprite[0]) / 2, y, colour);
    }

}
