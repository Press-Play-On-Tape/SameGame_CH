#pragma once

#include <CHGame.h>


// What is kept between games: the last choices on the title screen and the
// best score for each board size and number of colours. A save:: record in
// flash. saveCookie() only marks it changed: flush() writes it, between
// gfx_wait() and the flush (SameGame_CH.ino).

namespace Options {

    constexpr uint8_t Sizes = 3;            // Small, Medium, Large (Game.cpp, Sizes[])
    constexpr uint8_t Colours_Min = 3;
    constexpr uint8_t Colours_Max = 5;
    constexpr uint8_t Colour_Counts = Colours_Max - Colours_Min + 1;

}

class GameCookie {

    public:

        static constexpr uint32_t Magic = save::magic("SAME");
        static constexpr uint8_t Version = 1;

        uint8_t size = 1;
        uint8_t colours = 4;
        uint8_t sound = 1;
        uint8_t spare = 0;
        uint32_t best[Options::Sizes][Options::Colour_Counts] = {};
        uint16_t cleared[Options::Sizes][Options::Colour_Counts] = {};

    private:

        static bool dirty;

    public:

        void load() {

            GameCookie saved;

            if (save::load(Magic, Version, saved) && saved.size < Options::Sizes
                && saved.colours >= Options::Colours_Min && saved.colours <= Options::Colours_Max) {
                *this = saved;
                dirty = false;
            }
            else {
                *this = GameCookie();
                dirty = true;
            }

        }

        uint32_t &bestScore() {
            return best[size][colours - Options::Colours_Min];
        }

        uint16_t &clearedCount() {
            return cleared[size][colours - Options::Colours_Min];
        }

        void saveCookie() {
            dirty = true;
        }

        void flush() {
            if (dirty) {
                save::store(Magic, Version, *this);
                dirty = false;
            }
        }

};
