#include "Sounds.h"


namespace {

    AUDIO_STEPS(MOVE)     = { AUDIO_STEP(2400, 0, 6) };
    AUDIO_STEPS(MENU)     = { AUDIO_STEP(1800, 0, 10) };
    AUDIO_STEPS(START)    = { AUDIO_STEP(1000, 2000, 60), AUDIO_STEP(2000, 0, 40) };
    AUDIO_STEPS(POP)      = { AUDIO_STEP(700, 1600, 36), AUDIO_STEP(2100, 0, 24) };
    AUDIO_STEPS(NOPE)     = { AUDIO_STEP(320, 220, 90) };
    AUDIO_STEPS(LAND)     = { AUDIO_STEP(260, 180, 14) };
    AUDIO_STEPS(UNDO)     = { AUDIO_STEP(1600, 800, 60) };
    AUDIO_STEPS(HINT)     = { AUDIO_STEP(1320, 0, 40), AUDIO_STEP(1760, 0, 40), AUDIO_STEP(2640, 0, 80) };
    AUDIO_STEPS(CLEARED)  = { AUDIO_STEP(1047, 0, 100), AUDIO_STEP(1319, 0, 100), AUDIO_STEP(1568, 0, 100),
                              AUDIO_STEP(2093, 0, 160), AUDIO_REST(60), AUDIO_STEP(1568, 0, 80), AUDIO_STEP(2093, 0, 300) };
    AUDIO_STEPS(NO_MOVES) = { AUDIO_STEP(880, 0, 140), AUDIO_STEP(784, 0, 140), AUDIO_STEP(660, 440, 360) };

}

namespace Sounds {

    // Priorities: the jingles over everything, the cursor under everything.
    const audio::Effect Effects[] = {
        AUDIO_EFFECT(MOVE, 0 | audio::SOFT),
        AUDIO_EFFECT(MENU, 1),
        AUDIO_EFFECT(START, 3),
        AUDIO_EFFECT(POP, 2),
        AUDIO_EFFECT(NOPE, 2),
        AUDIO_EFFECT(LAND, 1 | audio::SOFT),
        AUDIO_EFFECT(UNDO, 2),
        AUDIO_EFFECT(HINT, 2),
        AUDIO_EFFECT(CLEARED, 5),
        AUDIO_EFFECT(NO_MOVES, 5),
    };

    static_assert(sizeof(Effects) / sizeof(Effects[0]) == (uint8_t)Sfx::COUNT, "one effect for each Sfx");

}
