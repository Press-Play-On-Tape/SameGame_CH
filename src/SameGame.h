#pragma once

#include <CHGame.h>

#include "Board.h"
#include "Generator.h"
#include "Random.h"
#include "Solver.h"
#include "GameCookie.h"


// SameGame: clear the board by removing groups of two or more touching
// blocks of one colour. Blocks above fall into the gaps and empty columns
// close up to the left. A group of n scores (n - 2) squared; an empty board
// scores 1000 more. Every board is dealt so that it can be cleared
// (Generator.h). The hint follows the dealt solution while you are on it;
// once you leave it, the solver (Solver.h) looks for a new way from there.

enum class State : uint8_t {
    Splash,
    Title,
    Deal,       // a "shuffling" frame goes out, then the board is dealt
    Play,
    Pause,
    Over,       // cleared, or no moves left
};

// What the blocks are doing: nothing to wait for, a group shrinking away,
// blocks falling, columns sliding left.
enum class Motion : uint8_t { None, Pop, Fall, Slide };

struct Size {
    uint8_t width, height, cell;
    const uint8_t *const *blocks;       // a picture for each colour (art/Block_NN_*.png)
    const uint8_t *cursor;              // art/Cursor_NN.png
    const char *name;                   // on the title
};

extern const Size Sizes[Options::Sizes];        // Game_Play.cpp

struct Particle {
    int16_t x, y;           // 1/16 px
    int8_t dx, dy;          // 1/16 px a frame
    uint8_t colour;
    uint8_t life;           // frames left; 0: unused
};

class Game {

    public:

        void setup(GameCookie *cookie);
        void loop();

    private:

        static constexpr uint8_t Undo_Max = 16;
        static constexpr uint8_t Particle_Max = 64;
        static constexpr uint8_t Pop_Frames = 8;
        static constexpr uint8_t Menu_Max = 4;
        static constexpr uint8_t No_Path = 0xFF;
        static constexpr uint32_t Think_Us = 6000;      // solver time a frame
        static constexpr uint16_t Think_Frames = 600;   // .. and how long before it gives up

        // A board as it was before a move, a block in each half-byte.
        struct Undo {
            uint8_t cells[(Board::Max_Width * Board::Max_Height + 1) / 2];
            uint32_t score;
            uint8_t moves;
            uint8_t offTrack;
            uint8_t foundOff;
        };

        enum class Item : uint8_t { Resume, Undo, Retry, NewBoard, Title };

        GameCookie *cookie;
        Random rng;

        State state = State::Splash;
        uint16_t timer = 0;             // frames in this state

        // The board, and the board as dealt (Retry).
        Board board;
        Board dealt;
        const Size *size;
        uint8_t colours;
        int16_t left, bottom;           // the board's left edge and the bottom of its lowest row, in px

        // The way to clear it.
        Move solution[Generator::Max_Moves];
        uint8_t solutionCount;
        uint8_t moves;                  // groups removed
        uint8_t offTrack;               // 0: every move so far was the solution's; else the move that left it, + 1

        // A way the solver found from where the player had got to: its moves
        // are solver.path(), played from move foundFrom on.
        Solver solver;
        uint8_t foundFrom;              // No_Path: none
        uint8_t foundOff;               // as offTrack, for that path
        uint16_t thinkFrames;

        uint32_t score;
        bool newBest;
        bool cleared;

        // The cursor and the group under it.
        uint8_t cursorX, cursorY;
        Bits selected[Board::Max_Width];
        uint8_t selectedCount;
        uint8_t hintTimer;              // frames the hint's flash has left
        uint8_t messageTimer;
        const char *message;            // two lines, in a panel over the board
        char messageLine2[16];

        // Undo, a ring of the last Undo_Max boards.
        Undo undos[Undo_Max];
        uint8_t undoNext, undoCount;

        // Motion.
        Motion motion = Motion::None;
        uint8_t motionTimer;
        Bits popping[Board::Max_Width];
        uint8_t dropY[Board::Max_Width][Board::Max_Height];    // px above its place
        uint8_t shiftX[Board::Max_Width];                       // px right of its place
        uint8_t speed;
        Particle particles[Particle_Max];

        // A score floating up from the last group.
        int16_t floatX, floatY;
        uint16_t floatValue;
        uint8_t floatTimer;

        // Menus: the title's rows, the pause and game-over lists.
        uint8_t titleRow;
        Item menu[Menu_Max];
        uint8_t menuCount, menuRow;

        // Title decoration.
        uint8_t titleBlocks[16];

    private:

        // Game.cpp
        void changeState(State s);
        void pulse();

        // Game_Splash.cpp
        void splash();

        // Game_Title.cpp
        void title();
        void drawTitle();

        // Game_Play.cpp
        void deal();
        void startBoard(bool fresh);
        void play();
        void pause();
        void over();
        void openMenu(bool paused);
        void doMenu(Item item);
        void moveCursor(int8_t dx, int8_t dy);
        void settleCursor();
        void select();
        void removeGroup();
        void finishMove();
        void hint();
        void showHint(Move m);
        void think();
        void offTrackMessage(const char *why);
        bool sameGroup(Move m) const;
        void pushUndo();
        bool popUndo();
        void animate();
        void spawnParticles();

        // Game_Render.cpp
        void drawPlay();
        void drawHud();
        void drawBoard();
        void drawSelection();
        void drawParticles();
        void drawMenu(const uint8_t *heading);
        void drawPanel(int16_t x, int16_t y, int16_t w, int16_t h);
        void drawMessage();
        int16_t cellX(uint8_t x) const;
        int16_t cellY(uint8_t y) const;

};
