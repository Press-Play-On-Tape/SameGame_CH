#include "SameGame.h"
#include "Palettes.h"
#include "images/Sprites.h"


// ----------------------------------------------------------------------------
//  The Press Play On Tape splash: Dark Trails' (the CHGame Buttons Trail's)
//  pictures and animation, as in Scrambler, in its own palette
//  (Palettes::Splash, loaded in setup()). A, B or START goes on, and seeds
//  the boards from the moment it was pressed.
//
void Game::splash() {

    if (timer > 20 && chgame.justPressed(A_BUTTON | B_BUTTON | START_BUTTON)) {

        rng.seed(micros() ^ (chgame.frameCount << 16));
        pal::init(Palettes::Game);
        pal::setCycling(false);
        changeState(State::Title);
        return;

    }

    gfx_clear(0);

    constexpr int16_t CentreY = 32;

    gfx_sprite4(Images::Splash_PPOT, 32, CentreY + 17);

    uint8_t y = 17;

    switch (chgame.frameCount % 48) {

        case 12 ... 23:
            y = 30;
            /*-fallthrough*/

        case 0 ... 11:
            gfx_sprite4(Images::Splash_Arrow, 91, CentreY + 25);
            break;

        case 24 ... 35:
            y = 31;
            break;

        default: // 36 ... 47:
            y = 32;
            break;

    }

    // At y = 17 the dot sits on the tape's border, so it is not drawn.

    if (y != 17) gfx_pixel(52, CentreY + y, Palettes::SplashColour::White);

    if (y % 2 == 0) {
        gfx_sprite4(Images::Splash_Spindle, 45, CentreY + 28);
    }

}
