#include "SameGame.h"
#include "Palettes.h"
#include "Sounds.h"
#include "Text.h"
#include "images/Sprites.h"


// ----------------------------------------------------------------------------
//  Play: D-pad moves the cursor, A removes the group under it, B undoes,
//  SELECT shows a hint, START pauses.
//

namespace {

    // Each size's blocks, in colour order: red, yellow, green, blue, purple.
    const uint8_t *const Blocks_12[] = { Images::Block_12_Red, Images::Block_12_Yellow, Images::Block_12_Green, Images::Block_12_Blue, Images::Block_12_Purple };
    const uint8_t *const Blocks_10[] = { Images::Block_10_Red, Images::Block_10_Yellow, Images::Block_10_Green, Images::Block_10_Blue, Images::Block_10_Purple };
    const uint8_t *const Blocks_08[] = { Images::Block_08_Red, Images::Block_08_Yellow, Images::Block_08_Green, Images::Block_08_Blue, Images::Block_08_Purple };

}

const Size Sizes[Options::Sizes] = {
    { 10,  9, 12, Blocks_12, Images::Cursor_12, "SMALL" },      // 120 x 108 px
    { 12, 11, 10, Blocks_10, Images::Cursor_10, "MEDIUM" },     // 120 x 110 px
    { 15, 14,  8, Blocks_08, Images::Cursor_08, "LARGE" },      // 120 x 112 px
};

namespace {

    constexpr uint16_t Clear_Bonus = 1000;
    constexpr uint8_t Fall_Max = 9;             // px a frame
    constexpr uint8_t Over_Delay = 50;          // frames before the game-over panel opens

}


// The "shuffling" frame goes out first; the next frame deals, which takes a
// moment on the larger boards.
void Game::deal() {

    if (timer == 1) {
        gfx_clear(Colour::Night);
        Text::pictureCentred(Images::Word_Shuffling, 57, Colour::White);
        return;
    }

    size = &Sizes[cookie->size];
    colours = cookie->colours;
    rng.seed(rng.state ^ micros());         // (never 0: xorshift would stick there)
    solver.stop();                  // the generator uses the solver's memory
    foundFrom = No_Path;

    solutionCount = Generator::generate(dealt, size->width, size->height, colours, rng, solution);
    if (solutionCount == 0) { timer = 0; return; }      // never seen: try again

    startBoard(true);
    changeState(State::Play);

}


// Put the dealt board out (again), raining in from above.
void Game::startBoard(bool fresh) {

    board = dealt;
    score = 0;
    moves = 0;
    offTrack = 0;
    solver.stop();
    foundFrom = No_Path;
    foundOff = 0;
    undoCount = 0;
    undoNext = 0;
    newBest = false;
    cleared = false;
    hintTimer = 0;
    messageTimer = 0;
    floatTimer = 0;
    memset(particles, 0, sizeof particles);

    const uint8_t cell = size->cell;
    left = (int16_t)((128 - size->width * cell + 1) / 2);
    bottom = 126;                   // the rim runs along this row: the blocks' gap row

    for (uint8_t x = 0; x < board.width; x++) {
        shiftX[x] = 0;
        for (uint8_t y = 0; y < board.height; y++) {
            dropY[x][y] = (uint8_t)(70 + x * 5 + y * 2);
        }
    }

    motion = Motion::Fall;
    speed = 0;

    cursorX = board.width / 2;
    cursorY = board.height - 1;
    settleCursor();
    select();

    if (!fresh) audio::sfx(Sfx::Start);

}


void Game::play() {

    animate();
    if (state == State::Play) think();

    if (hintTimer) hintTimer--;
    if (messageTimer) messageTimer--;
    if (floatTimer) { floatTimer--; if (floatTimer & 1) floatY--; }

    // (Game over runs this too, for the motion: the buttons are its menu's.)
    if (state == State::Play && chgame.justPressed(START_BUTTON)) {
        openMenu(true);
        changeState(State::Pause);
        drawPlay();
        return;
    }

    if (state == State::Play && motion == Motion::None) {

        if (chgame.repeat(LEFT_BUTTON, 12, 4))  moveCursor(-1, 0);
        if (chgame.repeat(RIGHT_BUTTON, 12, 4)) moveCursor(1, 0);
        if (chgame.repeat(UP_BUTTON, 12, 4))    moveCursor(0, 1);
        if (chgame.repeat(DOWN_BUTTON, 12, 4))  moveCursor(0, -1);

        if (chgame.justPressed(A_BUTTON)) {
            if (selectedCount >= 2) removeGroup();
            else audio::sfx(Sfx::Nope);
        }
        else if (chgame.justPressed(B_BUTTON)) {
            if (popUndo()) audio::sfx(Sfx::Undo);
            else audio::sfx(Sfx::Nope);
        }
        else if (chgame.justPressed(SELECT_BUTTON)) {
            hint();
        }

    }

    drawPlay();

}


void Game::moveCursor(int8_t dx, int8_t dy) {

    const uint8_t columns = board.columns();
    if (columns == 0) return;

    int8_t x = (int8_t)(cursorX + dx);
    int8_t y = (int8_t)(cursorY + dy);

    if (x < 0 || x >= columns) return;
    if (y < 0 || y >= board.columnHeight((uint8_t)x)) {
        if (dy) return;                              // top or bottom of the column
        y = (int8_t)(board.columnHeight((uint8_t)x) - 1);     // a lower column: onto its top
    }

    cursorX = (uint8_t)x;
    cursorY = (uint8_t)y;
    hintTimer = 0;
    select();
    audio::sfx(Sfx::Move);

}


// After the blocks move, keep the cursor on a block: down onto the top of its
// column, or left onto the last column.
void Game::settleCursor() {

    const uint8_t columns = board.columns();
    if (columns == 0) { cursorX = cursorY = 0; return; }

    if (cursorX >= columns) cursorX = columns - 1;
    uint8_t h = board.columnHeight(cursorX);
    if (cursorY >= h) cursorY = h - 1;

}


void Game::select() {

    selectedCount = board.group(cursorX, cursorY, selected);

}


void Game::removeGroup() {

    pushUndo();

    // Still on the solution's path?
    if (offTrack == 0 && (moves >= solutionCount || !sameGroup(solution[moves]))) {
        offTrack = moves + 1;
    }

    // .. or the one the solver found?
    if (foundFrom != No_Path && foundOff == 0 && moves >= foundFrom) {
        const uint8_t i = moves - foundFrom;
        if (i >= solver.pathCount() || !sameGroup(solver.path(i))) foundOff = moves + 1;
    }

    solver.stop();
    moves++;

    const uint16_t points = Board::points(selectedCount);
    score += points;

    // The points float up from the middle of the group.
    int32_t sx = 0, sy = 0;
    for (uint8_t x = 0; x < board.width; x++) {
        for (uint8_t y = 0; y < board.height; y++) {
            if (selected[x] & (1u << y)) { sx += cellX(x); sy += cellY(y); }
        }
    }
    floatX = (int16_t)(sx / selectedCount + size->cell / 2);
    floatY = (int16_t)(sy / selectedCount);
    floatValue = points;
    floatTimer = points ? 40 : 0;

    audio::sfx(Sfx::Pop, (uint8_t)(selectedCount - 2 > 12 ? 12 : selectedCount - 2));

    memcpy(popping, selected, sizeof popping);
    selectedCount = 0;
    memset(selected, 0, sizeof selected);
    hintTimer = 0;
    messageTimer = 0;

    spawnParticles();
    motion = Motion::Pop;
    motionTimer = 0;

}


// The group shrinks away; then the blocks above fall, then the columns close
// up. Each block remembers how far it has to go (dropY, shiftX) and they all
// move together, gathering speed.
void Game::animate() {

    for (Particle &p : particles) {
        if (!p.life) continue;
        p.life--;
        p.x += p.dx;
        p.y += p.dy;
        if (p.dy < 64) p.dy += 3;
    }

    switch (motion) {

        case Motion::None:
            break;

        case Motion::Pop: {

            if (++motionTimer < Pop_Frames) break;

            // Take the group out, noting how far each block falls and each
            // column slides.
            const uint8_t cell = size->cell;
            uint8_t to = 0;
            Board after;
            after.clear(board.width, board.height);
            memset(dropY, 0, sizeof dropY);
            memset(shiftX, 0, sizeof shiftX);

            for (uint8_t x = 0; x < board.width; x++) {
                uint8_t y2 = 0;
                for (uint8_t y = 0; y < board.height; y++) {
                    uint8_t c = board.cell[x][y];
                    if (c == Board::Empty || (popping[x] & (1u << y))) continue;
                    after.cell[to][y2] = c;
                    dropY[to][y2] = (uint8_t)((y - y2) * cell);
                    y2++;
                }
                if (y2) {
                    shiftX[to] = (uint8_t)((x - to) * cell);
                    to++;
                }
            }

            board = after;
            memset(popping, 0, sizeof popping);
            motion = Motion::Fall;
            speed = 0;
            break;

        }

        case Motion::Fall: {

            if (speed < Fall_Max) speed++;
            bool moving = false, landed = false;

            for (uint8_t x = 0; x < board.width; x++) {
                for (uint8_t y = 0; y < board.height; y++) {
                    uint8_t &d = dropY[x][y];
                    if (!d) continue;
                    d = d > speed ? d - speed : 0;
                    if (d) moving = true; else landed = true;
                }
            }

            if (landed) audio::sfx(Sfx::Land);
            if (!moving) { motion = Motion::Slide; speed = 0; }
            break;

        }

        case Motion::Slide: {

            if (speed < Fall_Max) speed++;
            bool moving = false;

            for (uint8_t x = 0; x < board.width; x++) {
                uint8_t &d = shiftX[x];
                if (!d) continue;
                d = d > speed ? d - speed : 0;
                if (d) moving = true;
            }

            if (!moving) finishMove();
            break;

        }

    }

}


void Game::finishMove() {

    motion = Motion::None;
    settleCursor();
    select();

    const bool empty = board.blocksLeft() == 0;
    if (!empty && board.hasMoves()) return;

    // The end: cleared, or nothing left to remove.

    cleared = empty;

    if (cleared) {
        score += Clear_Bonus;
        floatX = 64;
        floatY = 70;
        floatValue = Clear_Bonus;
        floatTimer = 60;
        cookie->clearedCount()++;
        audio::sfx(Sfx::Cleared);
        audio::led(audio::LED_PARTY);
    }
    else {
        audio::sfx(Sfx::NoMoves);
    }

    if (score > cookie->bestScore()) {
        cookie->bestScore() = score;
        newBest = true;
    }
    cookie->saveCookie();

    openMenu(false);
    changeState(State::Over);

}


// Whether the group under the cursor is the one with this block.
bool Game::sameGroup(Move m) const {

    Bits way[Board::Max_Width];
    return board.group(m.x, m.y, way) == selectedCount && memcmp(way, selected, sizeof way) == 0;

}


void Game::showHint(Move m) {

    cursorX = m.x;
    cursorY = m.y;
    select();
    hintTimer = 90;
    messageTimer = 0;
    audio::sfx(Sfx::Hint);

}


// The dealt solution while the player is on it; else the solver's, while
// they are on that; else ask the solver.
void Game::hint() {

    if (offTrack == 0 && moves < solutionCount) {
        showHint(solution[moves]);
        return;
    }

    if (foundFrom != No_Path && foundOff == 0 && moves >= foundFrom && moves - foundFrom < solver.pathCount()) {
        showHint(solver.path(moves - foundFrom));
        return;
    }

    if (solver.status == Solver::Status::Working) return;

    if (Solver::dead(board)) {
        offTrackMessage("NO CLEAR LEFT");
        return;
    }

    foundFrom = No_Path;            // the solver's memory is about to be reused
    solver.start(&board, micros() ^ chgame.frameCount);
    thinkFrames = 0;

}


// A slice of the solver's time each frame, while it looks.
void Game::think() {

    if (solver.status != Solver::Status::Working) return;

    if (++thinkFrames > Think_Frames) {
        solver.stop();
        offTrackMessage("NO HINT FOUND");
        return;
    }

    switch (solver.step(Think_Us)) {

        case Solver::Status::Found:
            foundFrom = moves;
            foundOff = 0;
            showHint(solver.path(0));
            break;

        case Solver::Status::GaveUp:
            solver.stop();
            offTrackMessage("NO HINT FOUND");
            break;

        default:
            break;

    }

}


// No hint from here: why, and how far to undo to get back onto the dealt
// solution.
void Game::offTrackMessage(const char *why) {

    const uint8_t back = moves - (offTrack - 1);

    if (offTrack && back <= undoCount) {
        char *p = fmtStr(messageLine2, "UNDO ");
        p = fmtInt(p, back);
        fmtStr(p, back == 1 ? " MOVE" : " MOVES");
    }
    else {
        fmtStr(messageLine2, "START AGAIN");
    }

    message = why;
    messageTimer = 150;
    audio::sfx(Sfx::Nope);

}


void Game::pushUndo() {

    Undo &u = undos[undoNext];
    memset(u.cells, 0, sizeof u.cells);

    uint16_t i = 0;
    for (uint8_t x = 0; x < board.width; x++) {
        for (uint8_t y = 0; y < board.height; y++, i++) {
            u.cells[i >> 1] |= (uint8_t)(board.cell[x][y] << ((i & 1) * 4));
        }
    }

    u.score = score;
    u.moves = moves;
    u.offTrack = offTrack;
    u.foundOff = foundOff;

    undoNext = (uint8_t)((undoNext + 1) % Undo_Max);
    if (undoCount < Undo_Max) undoCount++;

}


bool Game::popUndo() {

    if (undoCount == 0) return false;

    undoNext = (uint8_t)((undoNext + Undo_Max - 1) % Undo_Max);
    undoCount--;
    const Undo &u = undos[undoNext];

    uint16_t i = 0;
    for (uint8_t x = 0; x < board.width; x++) {
        for (uint8_t y = 0; y < board.height; y++, i++) {
            board.cell[x][y] = (uint8_t)((u.cells[i >> 1] >> ((i & 1) * 4)) & 0x0F);
        }
    }

    score = u.score;
    moves = u.moves;
    offTrack = u.offTrack;
    foundOff = u.foundOff;
    if (foundFrom != No_Path && moves < foundFrom) foundFrom = No_Path;     // back before the found path began
    solver.stop();

    memset(dropY, 0, sizeof dropY);
    memset(shiftX, 0, sizeof shiftX);
    motion = Motion::None;
    floatTimer = 0;
    hintTimer = 0;
    messageTimer = 0;

    settleCursor();
    select();
    return true;

}


// A few bits for each block of the group, flying up and out.
void Game::spawnParticles() {

    uint8_t slot = 0;
    const uint8_t half = size->cell / 2;

    for (uint8_t x = 0; x < board.width; x++) {
        for (uint8_t y = 0; y < board.height; y++) {

            if (!(popping[x] & (1u << y))) continue;

            for (uint8_t k = 0; k < 3; k++) {          // white, the colour, its shade

                while (slot < Particle_Max && particles[slot].life) slot++;
                if (slot == Particle_Max) return;

                Particle &p = particles[slot];
                p.x = (int16_t)((cellX(x) + half) * 16);
                p.y = (int16_t)((cellY(y) + half) * 16);
                p.dx = (int8_t)fx::rndRange(-56, 57);
                p.dy = (int8_t)fx::rndRange(-80, 9);
                p.colour = k == 0 ? Colour::White : (uint8_t)(Colour::body(board.cell[x][y]) + (k == 2));
                p.life = (uint8_t)fx::rndRange(22, 44);

            }

        }
    }

}


// ----------------------------------------------------------------------------
//  The pause and game-over menus.
//

void Game::openMenu(bool paused) {

    menuCount = 0;

    if (paused) {
        menu[menuCount++] = Item::Resume;
    }
    else if (!cleared && undoCount) {
        menu[menuCount++] = Item::Undo;
    }

    menu[menuCount++] = Item::NewBoard;
    menu[menuCount++] = Item::Retry;
    menu[menuCount++] = Item::Title;
    menuRow = 0;

}


void Game::doMenu(Item item) {

    switch (item) {

        case Item::Resume:
            changeState(State::Play);
            break;

        case Item::Undo:
            popUndo();
            audio::sfx(Sfx::Undo);
            changeState(State::Play);
            break;

        case Item::Retry:
            startBoard(false);
            changeState(State::Play);
            break;

        case Item::NewBoard:
            changeState(State::Deal);
            break;

        case Item::Title:
            changeState(State::Title);
            break;

    }

}


void Game::pause() {

    if (chgame.justPressed(START_BUTTON | B_BUTTON)) {
        changeState(State::Play);
        drawPlay();
        return;
    }

    if (chgame.repeat(UP_BUTTON) && menuRow > 0)               { menuRow--; audio::sfx(Sfx::Menu); }
    if (chgame.repeat(DOWN_BUTTON) && menuRow < menuCount - 1) { menuRow++; audio::sfx(Sfx::Menu); }

    if (chgame.justPressed(A_BUTTON)) {
        doMenu(menu[menuRow]);
        if (state != State::Pause) return;
    }

    drawPlay();
    drawMenu(Images::Word_Paused);

}


void Game::over() {

    play();         // the last blocks settle, the particles fly, the bonus floats

    if (timer < Over_Delay) return;

    if (chgame.repeat(UP_BUTTON) && menuRow > 0)               { menuRow--; audio::sfx(Sfx::Menu); }
    if (chgame.repeat(DOWN_BUTTON) && menuRow < menuCount - 1) { menuRow++; audio::sfx(Sfx::Menu); }

    if (chgame.justPressed(A_BUTTON)) {
        doMenu(menu[menuRow]);
        if (state != State::Over) return;
    }

    drawMenu(cleared ? Images::Word_Cleared : Images::Word_NoMoreMoves);

}

