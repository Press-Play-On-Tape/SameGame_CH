#pragma once

#include <CHGame.h>


// The effects, in the order of Sounds::Effects (Sounds.cpp).

enum class Sfx : uint8_t {
    Move,       // the cursor steps
    Menu,       // a menu choice changes
    Start,      // a game starts
    Pop,        // a group goes (raised a semitone for each block past two)
    Nope,       // a lone block: nothing to remove
    Land,       // blocks come to rest
    Undo,
    Hint,
    Cleared,    // the board is empty
    NoMoves,    // nothing left to remove
    COUNT
};

namespace Sounds {

    extern const audio::Effect Effects[];

}
