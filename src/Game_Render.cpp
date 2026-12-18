#include "SameGame.h"
#include "Palettes.h"
#include "Text.h"
#include "images/Sprites.h"


namespace {

    // A block drawn all white: a hint's flash, a group's first popping frame.
    const uint8_t White_Remap[16] = { 0, 1, 2, 3, 4, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 15 };

    const char *const Item_Names[] = { "RESUME", "UNDO", "START AGAIN", "NEW BOARD", "MAIN MENU" };

    constexpr int16_t Hud_Y = 0;
    constexpr int16_t Hud_Numbers_Y = Hud_Y - 1;     // the score and the blocks left, a pixel higher
    constexpr uint8_t Panel_Rim = Colour::Blue;     // not the well's Dusk: the two meet when a panel is open        // the font's cell: its capitals start Text::Cap_Top lower

}


int16_t Game::cellX(uint8_t x) const {
    return (int16_t)(left + x * size->cell + shiftX[x]);
}

int16_t Game::cellY(uint8_t y) const {
    return (int16_t)(bottom + 1 - (y + 1) * size->cell);
}


void Game::drawPlay() {

    gfx_clear(Colour::Night);
    drawHud();
    drawBoard();
    if (state != State::Over) drawSelection();
    drawParticles();

    if (floatTimer) {
        char text[8];
        text[0] = '+';
        fmtInt(text + 1, floatValue);
        Text::draw(floatX - Text::width(text) / 2, floatY - 8, text, Colour::White);
    }

    if (messageTimer) drawMessage();

}


// The score on the left, the blocks left on the right (by a block), and what
// the group under the cursor is worth between them.
void Game::drawHud() {

    char text[12];

    if (solver.status == Solver::Status::Working) {
        static const char *const Thinking[] = { "THINKING", "THINKING.", "THINKING..", "THINKING..." };
        Text::draw((128 - Text::width("THINKING...")) / 2, Hud_Y, Thinking[(thinkFrames >> 4) & 3], Colour::Pulse);
        return;
    }

    fmtInt(text, (int32_t)score);
    Text::draw(2, Hud_Numbers_Y, text, Colour::White);

    fmtInt(text, board.blocksLeft());
    const int16_t w = Text::width(text);
    Text::draw(126 - w, Hud_Numbers_Y, text, Colour::Grey);
    gfx_sprite4(size->blocks[0], 126 - w - size->cell - 1, Hud_Y + 2 + (10 - size->cell) / 2);

    if (state == State::Play && motion == Motion::None && Board::points(selectedCount)) {
        text[0] = '+';
        fmtInt(text + 1, Board::points(selectedCount));
        Text::centre(Hud_Y, text, Colour::Yellow);
    }

}


void Game::drawBoard() {

    const uint8_t cell = size->cell;
    const int16_t top = bottom + 1 - board.height * cell;
    const int16_t width = board.width * cell;

    // The well, and its rim.
    gfx_fillRect(left, top, width - 1, board.height * cell, Colour::Black);
    gfx_vline(left - 1, top - 1, bottom + 2 - top, Colour::Dusk);
    gfx_vline(left + width - 1, top - 1, bottom + 2 - top, Colour::Dusk);
    gfx_hline(left - 1, top - 1, width + 1, Colour::Dusk);
    gfx_hline(left - 1, bottom, width + 1, Colour::Dusk);       // the bottom row of cells is the blocks' gap

    // Blocks falling in from above stay in the well.
    gfx_setClip(left, top, width - 1, board.height * cell - 1);

    const bool flash = hintTimer && ((hintTimer >> 2) & 1);
    const int scale = motion == Motion::Pop ? 256 * (Pop_Frames - motionTimer) / Pop_Frames : 256;
    const int16_t inset = (int16_t)(((cell - 1) * (256 - scale)) >> 9);

    for (uint8_t x = 0; x < board.width; x++) {

        const int16_t px = cellX(x);

        for (uint8_t y = 0; y < board.height; y++) {

            const uint8_t c = board.cell[x][y];
            if (c == Board::Empty) break;

            const int16_t py = cellY(y) - dropY[x][y];
            const Bits bit = (Bits)(1u << y);

            if (motion == Motion::Pop && (popping[x] & bit)) {
                gfx_sprite4(size->blocks[c - 1], px + inset, py + inset, motionTimer < 2 ? White_Remap : nullptr, scale);
            }
            else {
                const bool white = flash && (selected[x] & bit);
                gfx_sprite4(size->blocks[c - 1], px, py, white ? White_Remap : nullptr);
            }

        }

    }

    gfx_resetClip();

}


// The group under the cursor, outlined: glowing if it can go, grey if not
// (a lone block). The cursor's corners mark its own block.
void Game::drawSelection() {

    if (motion != Motion::None || selectedCount == 0) return;

    const uint8_t cell = size->cell;
    const uint8_t ink = selectedCount >= 2 ? Colour::Pulse : Colour::Grey;

    for (uint8_t x = 0; x < board.width; x++) {

        if (!selected[x]) continue;
        const int16_t px = cellX(x);

        for (uint8_t y = 0; y < board.height; y++) {

            const Bits bit = (Bits)(1u << y);
            if (!(selected[x] & bit)) continue;

            const int16_t py = cellY(y);

            if (x == 0 || !(selected[x - 1] & bit))                        gfx_vline(px - 1, py - 1, cell + 1, ink);
            if (x + 1 >= board.width || !(selected[x + 1] & bit))          gfx_vline(px + cell - 1, py - 1, cell + 1, ink);
            if (y + 1 >= board.height || !(selected[x] & (Bits)(bit << 1))) gfx_hline(px - 1, py - 1, cell + 1, ink);
            if (y == 0 || !(selected[x] & (Bits)(bit >> 1)))               gfx_hline(px - 1, py + cell - 1, cell + 1, ink);

        }

    }

    // The cursor: art/Cursor_NN.png, over its block and the gap around it.
    gfx_sprite4(size->cursor, cellX(cursorX) - 1, cellY(cursorY) - 1);

}


void Game::drawParticles() {

    for (const Particle &p : particles) {
        if (!p.life) continue;
        const uint8_t s = p.life > 26 ? 3 : p.life > 10 ? 2 : 1;
        gfx_fillRect(p.x >> 4, p.y >> 4, s, s, p.colour);
    }

}


void Game::drawPanel(int16_t x, int16_t y, int16_t w, int16_t h) {

    gfx_fillRect(x, y, w, h, Colour::Night);
    gfx_rect(x, y, w, h, Panel_Rim);
    gfx_rect(x + 1, y + 1, w - 2, h - 2, Colour::Black);

}


// The pause and game-over menus: a heading, the score (game over), the items.
void Game::drawMenu(const uint8_t *heading) {

    constexpr int16_t Item_Height = 11;         // the panel's room for each item ..
    constexpr int16_t Item_Spacing = 10;        // .. and how far apart they are, a little closer
    const bool over = state == State::Over;
    const int16_t itemsAt = over ? 48 : 26;
    const int16_t h = itemsAt + menuCount * Item_Height + 2;
    const int16_t y0 = (128 - h) / 2;

    drawPanel(4, y0, 120, h);
    Text::pictureCentred(heading, y0 + 7, over && cleared ? Colour::Pulse : Colour::White);

    if (over) {

        char text[24], *p = text;
        p = fmtStr(p, "SCORE ");
        fmtInt(p, (int32_t)score);
        Text::centre(y0 + 21, text, Colour::White);

        if (newBest) {
            Text::centre(y0 + 32, "A NEW BEST!", Colour::Pulse);
        }
        else {
            p = fmtStr(text, "BEST ");
            fmtInt(p, (int32_t)cookie->bestScore());
            Text::centre(y0 + 32, text, Colour::Grey);
        }

    }

    for (uint8_t i = 0; i < menuCount; i++) {

        const char *name = Item_Names[(uint8_t)menu[i]];
        const int16_t x = (128 - Text::width(name)) / 2;
        const int16_t y = y0 + itemsAt + 1 + i * Item_Spacing - Text::Cap_Top;     // capitals from y0 + itemsAt + 1
        const bool on = i == menuRow;

        Text::draw(x, y, name, on ? Colour::Pulse : Colour::Grey);
        if (on) Text::picture(Images::Arrow_Right, x - 4 - 3, y + Text::Cap_Top, Colour::Pulse);

    }

}


// A message over the board (no hint): why, and what to do.
void Game::drawMessage() {

    drawPanel(8, 40, 112, 34);
    Text::centre(44, message, Colour::Pulse);
    Text::centre(58, messageLine2, Colour::White);

}
