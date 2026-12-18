#include <Arduino.h>
#line 1 "/Users/simonholmes/projects/SameGame/SameGame_CH.ino"
// SameGame, for CHGame.
//
// Clear the board by removing groups of two or more touching blocks of one
// colour; the blocks above fall and empty columns close up. Every board is
// dealt so that it can be cleared (src/Generator.h), and SELECT shows the
// way while you are still on it.
//
// The art is in art/*.png, at the size it is drawn: edit those, then run
// python3 scripts/make_art.py to rebuild src/images/Sprites.*.

// Arduino finds libraries from the sketch's own includes, so both are named here.
#include <CHGame.h>
#include <CHGfx.h>

#include "src/SameGame.h"
#include "src/GameCookie.h"
#include "src/Palettes.h"

Game game;
GameCookie cookie;

void setup() {

    chgame.boot();
    dbg::begin("SAME 1.0");
    gfx_begin(GFX_DIV2, GFX_12BPP);
    pal::init(Palettes::Splash);        // the splash's own colours; the game's come in after it
    pal::setCycling(false);             // 14 and 15 are block colours, not FX_A/FX_B
    chgame.setFrameRate(60);

    cookie.load();
    game.setup(&cookie);

}

void loop() {

    dbg::poll();
    if (!chgame.nextFrame()) return;
    chgame.pollButtons();

    pal::tick();
    audio::update();
    gfx_wait();                         // the last frame has gone: draw this one
    cookie.flush();                     // a changed save is written here, clear of the flush
    pal::commit();

    game.loop();

    gfx_flushAsync();

}
