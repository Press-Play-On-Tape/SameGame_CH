#pragma once

#include <stdint.h>


// The game's own random numbers (xorshift32): the boards come from these,
// so a seed always deals the same board. fx::rnd() is left for sparkle.

class Random {

    public:

        uint32_t state = 0x1234567u;

        void seed(uint32_t s) {
            state = s ? s : 0x1234567u;
        }

        uint32_t next() {
            uint32_t x = state;
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            return state = x;
        }

        // 0 .. n - 1 (0 if n is 0).
        uint8_t below(uint16_t n) {
            return n ? (uint8_t)(next() % n) : 0;
        }

};
