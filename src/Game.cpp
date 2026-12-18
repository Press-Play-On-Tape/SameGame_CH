#include "SameGame.h"
#include "Palettes.h"
#include "Sounds.h"
#include "images/Sprites.h"


bool GameCookie::dirty = false;


void Game::setup(GameCookie *cookie) {

    this->cookie = cookie;
    audio::begin(Sounds::Effects, (uint8_t)Sfx::COUNT, cookie->sound != 0);
    changeState(State::Splash);

}


void Game::changeState(State s) {

    state = s;
    timer = 0;
    chgame.clearButtonState();

}


// The selection's outline glows white to gold and back, about once a second.
void Game::pulse() {

    int t = fx::isin((int)(chgame.frameCount * 4)) + 256;      // 0 .. 512
    uint8_t g = (uint8_t)(15 - (t * 4 >> 9));                  // 15 .. 11
    uint8_t b = (uint8_t)(15 - (t * 13 >> 9));                 // 15 .. 2
    pal::setFx(Colour::Pulse, (uint16_t)(0xF00 | (g << 4) | b));

}


void Game::loop() {

    timer++;

    switch (state) {

        case State::Splash:
            splash();
            break;

        case State::Title:
            pulse();
            title();
            break;

        case State::Deal:
            deal();
            break;

        case State::Play:
            pulse();
            play();
            break;

        case State::Pause:
            pulse();
            pause();
            break;

        case State::Over:
            pulse();
            over();
            break;

    }

}
