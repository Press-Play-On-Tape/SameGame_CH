#pragma once

#include <stdint.h>


namespace Palettes {

    // The game's colours, RGB444. PAL in scripts/make_art.py is the same list
    // (with 15 as clear there: no picture uses 15; it is the selection's
    // glowing outline, drawn as lines and set each frame).

    static const uint16_t Game[16] = {
        0x000,      //  0 black
        0xFFF,      //  1 white
        0x112,      //  2 night: the background
        0x235,      //  3 dusk: panels, the board's edge
        0x77A,      //  4 grey: quiet text
        0xE33,      //  5 red
        0x812,      //  6 red, shade
        0xFC2,      //  7 yellow
        0xA51,      //  8 yellow, shade
        0x3C4,      //  9 green
        0x063,      // 10 green, shade
        0x39F,      // 11 blue
        0x13A,      // 12 blue, shade
        0xC5E,      // 13 purple
        0x627,      // 14 purple, shade
        0xFFF,      // 15 pulse: the selection's outline, set each frame
    };

    // The splash screen's own colours (Dark Trails', as in Scrambler).
    // SPLASH_PAL in scripts/make_art.py.
    static const uint16_t Splash[16] = {
        0x000,      //  0 black
        0xFFF,      //  1 white
        0x00F,      //  2 blue
        0x29F,      //  3 light blue
        0xF04,      //  4 red
        0xF91,      //  5 orange
        0xFF1,      //  6 yellow
        0x174,      //  7 dark green
        0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
        0xF0F,      // 15 clear: never drawn
    };

    namespace SplashColour {
        constexpr uint8_t White = 1;
    }

}

namespace Colour {

    constexpr uint8_t Black = 0;
    constexpr uint8_t White = 1;
    constexpr uint8_t Night = 2;
    constexpr uint8_t Dusk = 3;
    constexpr uint8_t Grey = 4;
    constexpr uint8_t Red = 5;
    constexpr uint8_t Yellow = 7;
    constexpr uint8_t Green = 9;
    constexpr uint8_t Blue = 11;
    constexpr uint8_t Purple = 13;
    constexpr uint8_t Pulse = 15;

    // Block colour k (1 .. 5) is palette Red + 2 (k - 1), its shade the next.
    constexpr uint8_t body(uint8_t k) { return (uint8_t)(Red + 2 * (k - 1)); }

}
