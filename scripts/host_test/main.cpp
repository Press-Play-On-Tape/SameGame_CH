// Plays SameGame on this computer (not the board), through the splash and
// title, then a board of every size and number of colours by following the
// hints to the end (each must clear), a game of random moves to "no more
// moves", undo from the game-over menu, hints after leaving the dealt
// solution (the solver: each board is wandered off with random moves, then
// its hints followed to the end) and the pause menu. It saves a frame of each screen to shots/*.ppm (run.sh) and
// stops at the first thing that goes wrong, or undefined behaviour (UBSan,
// trapping).
#include <math.h>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "CHGame.h"
#define private public                     // the harness looks at the game's state
#include "src/SameGame.h"
#undef private
#include "src/Palettes.h"
#include "src/Sounds.h"

HostChGame chgame;
uint8_t gfx_fb[GFX_FB_STRIDE * GFX_H];
int audio::sfxCount[16]; bool audio::on_ = true;
int save::stores = 0; uint8_t save::data[save::MAX_DATA]; bool save::have = false;
uint16_t pal::current[16];
uint32_t micros() {     // real time: the solver thinks for a slice of it each frame
    return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Game game;
GameCookie cookie;
static const char *const SizeNames[] = { "SMALL", "MEDIUM", "LARGE" };

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "FAILED: %s (line %d): ", #c, __LINE__); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); exit(1); } } while (0)

// --- the framebuffer --------------------------------------------------------------

static int clipX0 = 0, clipY0 = 0, clipX1 = GFX_W, clipY1 = GFX_H;

void gfx_setClip(int x, int y, int w, int h) {
    clipX0 = x < 0 ? 0 : x; clipY0 = y < 0 ? 0 : y;
    clipX1 = x + w > GFX_W ? GFX_W : x + w; clipY1 = y + h > GFX_H ? GFX_H : y + h;
}
void gfx_resetClip() { clipX0 = 0; clipY0 = 0; clipX1 = GFX_W; clipY1 = GFX_H; }

void gfx_pixel(int x, int y, uint8_t c) {
    if (c > 15) { fprintf(stderr, "bad colour %d\n", c); abort(); }
    if (x < clipX0 || y < clipY0 || x >= clipX1 || y >= clipY1) return;
    uint8_t &b = gfx_fb[y * GFX_FB_STRIDE + x / 2];
    b = (x & 1) ? (b & 0x0F) | (c << 4) : (b & 0xF0) | c;
}
static uint8_t px(int x, int y) { uint8_t b = gfx_fb[y * GFX_FB_STRIDE + x / 2]; return (x & 1) ? b >> 4 : b & 15; }
void gfx_clear(uint8_t c) { memset(gfx_fb, c | (c << 4), sizeof gfx_fb); }
void gfx_hline(int x, int y, int w, uint8_t c) { for (int i = 0; i < w; i++) gfx_pixel(x + i, y, c); }
void gfx_vline(int x, int y, int h, uint8_t c) { for (int i = 0; i < h; i++) gfx_pixel(x, y + i, c); }
void gfx_fillRect(int x, int y, int w, int h, uint8_t c) { for (int j = 0; j < h; j++) gfx_hline(x, y + j, w, c); }
void gfx_rect(int x, int y, int w, int h, uint8_t c) {
    gfx_hline(x, y, w, c); gfx_hline(x, y + h - 1, w, c); gfx_vline(x, y, h, c); gfx_vline(x + w - 1, y, h, c);
}

// As CHGfx: runs of (len - 1) << 4 | colour, 15 clear (before the remap);
// scaled nearest neighbour about the top left.
void gfx_sprite4(const uint8_t *spr, int x, int y, const uint8_t *remap, int scale) {
    if (scale <= 0) return;
    int w = spr[0], h = spr[1]; const uint8_t *p = spr + 2;
    for (int r = 0; r < h; r++) {
        int runs = *p++, col = 0;
        int r0 = y + ((r * scale) >> 8), r1 = y + (((r + 1) * scale) >> 8);
        for (int k = 0; k < runs; k++) {
            uint8_t b = *p++; int len = (b >> 4) + 1, c = b & 15;
            if (c != 15) {
                int a = x + ((col * scale) >> 8), e = x + (((col + len) * scale) >> 8);
                for (int yy = r0; yy < r1; yy++) for (int xx = a; xx < e; xx++) gfx_pixel(xx, yy, remap ? remap[c] & 15 : c);
            }
            col += len;
        }
        if (col > w) { fprintf(stderr, "sprite row %d is %d wide, not %d\n", r, col, w); abort(); }
    }
}

char *fmtInt(char *p, int32_t v) { return p + sprintf(p, "%d", (int)v); }
char *fmtStr(char *p, const char *s) { strcpy(p, s); return p + strlen(s); }
int fx::isin(int a) { return (int)lround(sin(a * 2 * M_PI / 256) * 256); }
int fx::rndRange(int lo, int hi) { return hi <= lo ? lo : lo + rand() % (hi - lo); }

static void shot(const std::string &name) {
    std::string path = "shots/" + name + ".ppm";
    FILE *f = fopen(path.c_str(), "wb"); fprintf(f, "P6 128 128 255\n");
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) {
        uint16_t c = pal::current[px(x, y)];
        fputc((c >> 8 & 15) * 17, f); fputc((c >> 4 & 15) * 17, f); fputc((c & 15) * 17, f);
    }
    fclose(f);
}

// --- driving it -------------------------------------------------------------------

static void frame(uint8_t buttons = 0) {
    chgame.step(buttons);
    game.loop();
    cookie.flush();
}
static void tap(uint8_t b) { frame(b); frame(0); }
static void settle() { for (int i = 0; i < 400 && game.motion != Motion::None; i++) frame(); CHECK(game.motion == Motion::None, "still moving"); }

// Walk the cursor to (x, y) with the D-pad.
static void walkTo(uint8_t x, uint8_t y) {
    for (int i = 0; i < 80 && (game.cursorX != x || game.cursorY != y); i++) {
        if (game.cursorX < x) tap(RIGHT_BUTTON);
        else if (game.cursorX > x) tap(LEFT_BUTTON);
        else if (game.cursorY < y) tap(UP_BUTTON);
        else tap(DOWN_BUTTON);
    }
    CHECK(game.cursorX == x && game.cursorY == y, "cursor at %d,%d, not %d,%d", game.cursorX, game.cursorY, x, y);
}

static void toTitle() {
    for (int i = 0; i < 3 && game.state != State::Title; i++) {
        if (game.state == State::Play) { settle(); tap(START_BUTTON); }
        while (game.state == State::Over && game.timer < 60) frame();      // its menu opens after a moment
        for (int k = 0; k < 8 && game.menuRow < game.menuCount - 1; k++) tap(DOWN_BUTTON);
        tap(A_BUTTON);
    }
    CHECK(game.state == State::Title, "not back at the title");
}

static void startGame(uint8_t size, uint8_t colours) {
    CHECK(game.state == State::Title, "not at the title");
    cookie.size = size; cookie.colours = colours;
    while (game.titleRow > 0) tap(UP_BUTTON);
    tap(A_BUTTON);
    for (int i = 0; i < 5 && game.state == State::Deal; i++) frame();
    CHECK(game.state == State::Play, "no board dealt");
    CHECK(game.board.width == Sizes[size].width && game.board.height == Sizes[size].height, "wrong size");
    settle();
}

static uint32_t expectedScore(const Board &b0, const Move *moves, uint8_t n) {
    Board b = b0; Bits m[Board::Max_Width]; uint32_t s = 0;
    for (uint8_t i = 0; i < n; i++) { s += Board::points(b.group(moves[i].x, moves[i].y, m)); b.remove(m); }
    return s + 1000;
}

int main() {

    system("mkdir -p shots");
    pal::init(Palettes::Splash);
    cookie.load();
    game.setup(&cookie);

    // Splash, title.
    for (int i = 0; i < 40; i++) frame();
    shot("Splash");
    tap(A_BUTTON);
    CHECK(game.state == State::Title, "no title");
    for (int i = 0; i < 100; i++) frame();
    tap(DOWN_BUTTON);
    shot("Title");
    tap(UP_BUTTON);

    // The kana stay put however long the title waits (a 16-bit drop once
    // overflowed after about 90 s and lifted them off the screen).
    auto kanaInk = [] { int n = 0; for (int y = 4; y < 41; y++) for (int x = 0; x < 128; x++) n += px(x, y) >= 5 && px(x, y) <= 14; return n; };
    const int ink = kanaInk();
    for (int i = 0; i < 6000; i++) frame();
    CHECK(game.state == State::Title && kanaInk() == ink, "the kana moved after a long wait on the title");

    // Every size and number of colours, by the hints.
    for (uint8_t size = 0; size < Options::Sizes; size++) {
        for (uint8_t colours = Options::Colours_Min; colours <= Options::Colours_Max; colours++) {

            startGame(size, colours);
            const uint32_t expect = expectedScore(game.dealt, game.solution, game.solutionCount);
            int moves = 0;

            while (game.state == State::Play) {
                tap(SELECT_BUTTON);
                CHECK(game.hintTimer > 0, "no hint at move %d", moves);
                CHECK(game.selectedCount >= 2, "the hint is a lone block");
                if (moves == 3 && colours == 4) shot(std::string("Hint_") + SizeNames[size]);
                tap(A_BUTTON);
                moves++;
                if (moves == 3 && colours == 4) { frame(); frame(); shot(std::string("Pop_") + SizeNames[size]); }
                if (moves == 3 && colours == 4) { for (int i = 0; i < 6; i++) frame(); shot(std::string("Fall_") + SizeNames[size]); }
                settle();
                if (moves == 8 && colours == 4) shot(std::string("Play_") + SizeNames[size]);
                CHECK(game.offTrack == 0, "left the solution's path following its hints");
            }

            CHECK(game.state == State::Over && game.cleared, "the hints did not clear %s/%d", SizeNames[size], colours);
            CHECK(moves == game.solutionCount, "%d moves, the solution has %d", moves, game.solutionCount);
            CHECK(game.score == expect, "score %u, expected %u", game.score, expect);
            CHECK(cookie.bestScore() >= game.score && cookie.clearedCount() >= 1, "best not kept");
            for (int i = 0; i < 70; i++) frame();
            if (size == 0 && colours == 3) shot("Cleared");
            printf("%-6s %d colours: cleared in %2d moves, score %5u\n", SizeNames[size], colours, moves, game.score);
            toTitle();

        }
    }

    // A game of random moves, walked to with the D-pad, until no moves are left.
    srand(7);
    startGame(1, 5);
    int moves = 0;
    while (game.state == State::Play) {
        // A random block of a group of two or more.
        uint8_t x, y; Bits m[Board::Max_Width];
        do { x = rand() % game.board.columns(); y = rand() % game.board.columnHeight(x); } while (game.board.group(x, y, m) < 2);
        walkTo(x, y);
        CHECK(game.selectedCount >= 2, "walked onto a lone block");
        uint16_t before = game.board.blocksLeft();
        uint8_t n = game.selectedCount;
        tap(A_BUTTON);
        settle();
        CHECK(game.board.blocksLeft() == before - n, "%d blocks went, not %d", before - game.board.blocksLeft(), n);
        moves++;
        if (moves == 2) { tap(START_BUTTON); CHECK(game.state == State::Pause, "no pause"); shot("Pause"); tap(B_BUTTON); CHECK(game.state == State::Play, "pause did not resume"); }
    }
    CHECK(game.state == State::Over, "random game did not end");
    for (int i = 0; i < 70; i++) frame();
    shot(game.cleared ? "Random_Cleared" : "NoMoves");
    printf("random game: %s after %d moves, %d blocks left, score %u\n", game.cleared ? "cleared" : "no moves", moves, game.board.blocksLeft(), game.score);

    if (!game.cleared) {
        // Undo from the game-over menu, then ask for a hint off the path.
        CHECK(game.menu[0] == Game::Item::Undo, "no undo on the game-over menu");
        uint16_t left = game.board.blocksLeft();
        tap(A_BUTTON);
        CHECK(game.state == State::Play && game.board.blocksLeft() > left, "undo did not undo");
        tap(SELECT_BUTTON);
        if (game.offTrack) {
            while (game.solver.status == Solver::Status::Working) frame();
            frame();
            if (game.messageTimer) { shot("OffTrack"); printf("hint after undo: \"%s\"\n", game.message); }
            else printf("hint after undo: found a clear\n");
        }
        // Undo all the way that the ring holds, and once more (refused).
        int undone = 0;
        while (game.undoCount) { tap(B_BUTTON); undone++; }
        tap(B_BUTTON);
        CHECK(undone <= 16, "undid %d", undone);
        printf("undid %d moves\n", undone);
    }

    // Hints from anywhere: wander off the dealt solution, then follow the hints.
    toTitle();
    srand(11);
    int solved = 0, boards = 0;
    for (uint8_t size = 0; size < Options::Sizes; size++) {
        for (uint8_t colours = Options::Colours_Min; colours <= Options::Colours_Max; colours++) {
            for (int rep = 0; rep < 3; rep++) {

                startGame(size, colours);
                const int wander = 3 + rand() % 12;
                for (int k = 0; k < wander && game.state == State::Play; k++) {
                    uint8_t x, y; Bits m[Board::Max_Width];
                    do { x = rand() % game.board.columns(); y = rand() % game.board.columnHeight(x); } while (game.board.group(x, y, m) < 2);
                    walkTo(x, y); tap(A_BUTTON); settle();
                }
                if (game.state != State::Play || game.offTrack == 0) { toTitle(); continue; }

                int runs = 0, thinking = 0, moves = 0;
                bool shotThinking = false;
                const char *why = nullptr;
                while (game.state == State::Play) {
                    frame(SELECT_BUTTON);           // a solver started now is still working
                    if (game.solver.status == Solver::Status::Working) runs++;
                    frame();
                    while (game.solver.status == Solver::Status::Working) {
                        if (!shotThinking && size == 2) { shot("Thinking"); shotThinking = true; }
                        frame(); thinking++;
                    }
                    if (!game.hintTimer) { why = game.message; break; }
                    CHECK(game.selectedCount >= 2, "the hint is a lone block");
                    tap(A_BUTTON); settle(); moves++;
                }
                boards++;
                if (game.state == State::Over) {
                    CHECK(game.cleared, "followed the hints into a dead end");
                    CHECK(runs == 1, "the solver ran %d times following its own path", runs);
                    solved++;
                }
                printf("%-6s %d colours, wandered %2d: %s (%d solver frames, %d playouts)\n", SizeNames[size], colours, wander,
                       game.state == State::Over ? "cleared by the hints" : why, thinking, game.solver.playouts);
                if (why && !game.messageTimer) CHECK(false, "no message when no hint");
                toTitle();

            }
        }
    }
    printf("hints from anywhere: %d of %d boards cleared\n", solved, boards);

    // The save.
    GameCookie loaded; loaded.load();
    CHECK(loaded.best[0][0] == cookie.best[0][0] && loaded.cleared[2][2] == cookie.cleared[2][2], "save not stored");
    printf("%d saves; effects: pop %d, land %d, nope %d, hint %d, cleared %d\n", save::stores,
           audio::sfxCount[(int)Sfx::Pop], audio::sfxCount[(int)Sfx::Land], audio::sfxCount[(int)Sfx::Nope],
           audio::sfxCount[(int)Sfx::Hint], audio::sfxCount[(int)Sfx::Cleared]);
    printf("all good\n");
    return 0;

}
