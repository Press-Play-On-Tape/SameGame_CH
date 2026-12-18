#include "SameGame.h"
#include "Palettes.h"
#include "Sounds.h"
#include "Text.h"
#include "images/Sprites.h"


// ----------------------------------------------------------------------------
//  The title: さめがめ (art/Title_1 .. 4.png), a kana at a time dropping in,
//  then four rows: PLAY, the board's size, how many colours, and sound, and
//  the best score, with a line of blocks above and below the rows. UP and
//  DOWN pick a row, LEFT and RIGHT change it, A or START plays.
//

namespace {

    constexpr uint8_t Rows = 4;
    constexpr uint8_t Row_Play = 0, Row_Size = 1, Row_Colours = 2, Row_Sound = 3;
    constexpr int16_t Title_Base = 40, Title_Gap = 1;     // the kana stand on row 40 (が's dakuten reach higher)
    constexpr int16_t Upper_Blocks_Y = 44, Lower_Blocks_Y = 105;
    constexpr int16_t Play_Y = 57;                        // PLAY's picture
    constexpr int16_t Options_Y = 73, Option_Height = 10; // the other rows' capitals
    constexpr int16_t Best_Y = 118;                       // the best score's capitals

    const uint8_t *const Kana[] = { Images::Title_1, Images::Title_2, Images::Title_3, Images::Title_4 };
    const char *const Labels[] = { "PLAY", "SIZE", "COLOURS", "SOUND" };
    const uint8_t *const Blocks[] = { Images::Block_08_Red, Images::Block_08_Yellow, Images::Block_08_Green,
                                      Images::Block_08_Blue, Images::Block_08_Purple };

    // A line of blocks across the screen, the colours in turn from first.
    void drawBlocks(int16_t y, uint8_t first) {
        for (uint8_t i = 0; i < 16; i++) gfx_sprite4(Blocks[(first + i) % 5], i * 8, y);
    }

}


void Game::title() {

    if (timer == 1) titleRow = Row_Play;

    if (chgame.repeat(UP_BUTTON) && titleRow > 0)            { titleRow--; audio::sfx(Sfx::Menu); }
    if (chgame.repeat(DOWN_BUTTON) && titleRow < Rows - 1)   { titleRow++; audio::sfx(Sfx::Menu); }

    int8_t change = 0;
    if (chgame.repeat(LEFT_BUTTON)) change = -1;
    if (chgame.repeat(RIGHT_BUTTON)) change = 1;
    if (chgame.justPressed(A_BUTTON) && titleRow != Row_Play) change = 1;

    if (change) {

        switch (titleRow) {

            case Row_Size:
                cookie->size = (uint8_t)((cookie->size + Options::Sizes + change) % Options::Sizes);
                break;

            case Row_Colours:
                cookie->colours = (uint8_t)(cookie->colours + change);
                if (cookie->colours < Options::Colours_Min) cookie->colours = Options::Colours_Max;
                if (cookie->colours > Options::Colours_Max) cookie->colours = Options::Colours_Min;
                break;

            case Row_Sound:
                cookie->sound = !cookie->sound;
                audio::setOn(cookie->sound);
                break;

        }

        if (titleRow != Row_Play) {
            cookie->saveCookie();
            audio::sfx(Sfx::Menu);
        }

    }

    if (chgame.justPressed(START_BUTTON) || (chgame.justPressed(A_BUTTON) && titleRow == Row_Play)) {
        audio::sfx(Sfx::Start);
        changeState(State::Deal);
        return;
    }

    drawTitle();

}


void Game::drawTitle() {

    gfx_clear(Colour::Night);

    // さめがめ, centred, each kana dropping in a little after the one before.
    int16_t width = Title_Gap * 3;
    for (const uint8_t *k : Kana) width += k[0];

    int16_t x = (128 - width) / 2;
    for (uint8_t i = 0; i < 4; i++) {
        int32_t drop = ((int32_t)i * 8 + 10 - (int32_t)timer) * 6;     // (32 bits: a long wait overflows 16)
        if (drop < 0) drop = 0;
        gfx_sprite4(Kana[i], x, (int16_t)(Title_Base - Kana[i][1] - drop));
        x += Kana[i][0] + Title_Gap;
    }

    drawBlocks(Upper_Blocks_Y, 0);
    drawBlocks(Lower_Blocks_Y, 2);

    // PLAY across the middle, then the options: a label on the left, its
    // value on the right (with arrows on the chosen row).
    Text::pictureCentred(Images::Word_Play, Play_Y, titleRow == Row_Play ? Colour::Pulse : Colour::White);

    for (uint8_t row = Row_Size; row < Rows; row++) {

        const int16_t y = Options_Y + (row - Row_Size) * Option_Height;     // the capitals' top
        const bool on = row == titleRow;

        Text::draw(8, y - Text::Cap_Top, Labels[row], on ? Colour::Pulse : Colour::Grey);

        char number[4];
        const char *value;
        if (row == Row_Size) value = Sizes[cookie->size].name;
        else if (row == Row_Sound) value = cookie->sound ? "ON" : "OFF";
        else { fmtInt(number, cookie->colours); value = number; }

        const int16_t left = 112 - Text::width(value);
        Text::draw(left, y - Text::Cap_Top, value, on ? Colour::White : Colour::Grey);

        if (on) {
            // 4 clear columns each side, as in the menus. The value's last
            // character ends in its shadow and a blank column (Font_Width),
            // so its white stops 3 short of 112.
            Text::picture(Images::Arrow_Left, left - 4 - 3, y, Colour::Pulse);
            Text::picture(Images::Arrow_Right, 112 - 3 + 1 + 4, y, Colour::Pulse);
        }

    }

    // The best score for this size and number of colours.
    char line[20], *p = line;
    if (cookie->bestScore()) {
        p = fmtStr(p, "BEST ");
        fmtInt(p, (int32_t)cookie->bestScore());
    }
    else {
        fmtStr(p, "NO SCORE YET");
    }
    Text::centre(Best_Y - Text::Cap_Top, line, Colour::Grey);

}
