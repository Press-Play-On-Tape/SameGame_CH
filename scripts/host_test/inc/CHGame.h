#pragma once
// Host stand-ins for the parts of the CHGame library SameGame uses: enough to
// run its logic on a Mac and see its frames (run.sh). The drawing is plain
// pixel loops into a 4 bpp framebuffer, the same layout as the board's.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define A_BUTTON      (1u << 0)
#define B_BUTTON      (1u << 1)
#define UP_BUTTON     (1u << 2)
#define DOWN_BUTTON   (1u << 3)
#define LEFT_BUTTON   (1u << 4)
#define RIGHT_BUTTON  (1u << 5)
#define START_BUTTON  (1u << 6)
#define SELECT_BUTTON (1u << 7)

uint32_t micros();

struct HostChGame {
    uint32_t frameCount = 0;
    uint8_t now = 0, prev = 0;
    uint16_t held[8] = {};
    void step(uint8_t buttons) {            // the harness's pollButtons()
        prev = now; now = buttons; frameCount++;
        for (int i = 0; i < 8; i++) held[i] = (now >> i & 1) ? held[i] + 1 : 0;
    }
    bool pressed(uint8_t b) const { return (now & b) == b; }
    bool justPressed(uint8_t b) const { return (now & ~prev & b) != 0; }
    bool repeat(uint8_t b, uint8_t delay = 18, uint8_t rate = 5) const {
        if (justPressed(b)) return true;
        for (int i = 0; i < 8; i++) {
            if ((b >> i & 1) && held[i] > delay && (held[i] - delay) % rate == 0) return true;
        }
        return false;
    }
    void clearButtonState() { prev = now; }
};
extern HostChGame chgame;

#define GFX_W 128
#define GFX_H 128
#define GFX_FB_STRIDE (GFX_W / 2)
extern uint8_t gfx_fb[GFX_FB_STRIDE * GFX_H];
void gfx_clear(uint8_t c);
void gfx_pixel(int x, int y, uint8_t c);
void gfx_hline(int x, int y, int w, uint8_t c);
void gfx_vline(int x, int y, int h, uint8_t c);
void gfx_fillRect(int x, int y, int w, int h, uint8_t c);
void gfx_rect(int x, int y, int w, int h, uint8_t c);
void gfx_setClip(int x, int y, int w, int h);
void gfx_resetClip();
void gfx_sprite4(const uint8_t *spr, int x, int y, const uint8_t *remap = nullptr, int scale = 256);

char *fmtInt(char *p, int32_t v);
char *fmtStr(char *p, const char *s);

namespace fx {
    int isin(int a);
    int rndRange(int lo, int hi);
}

namespace audio {
    struct Step { uint8_t hz, endHz, ms; };
    struct Effect { const Step *steps; uint8_t n, flags; };
    enum : uint8_t { SOFT = 0x10, GLIDE = 0x20 };
    enum Led : uint8_t { LED_OFF, LED_BLINK, LED_TRIPLE, LED_PARTY };
    extern int sfxCount[16]; extern bool on_;
    inline void begin(const Effect *, uint8_t, bool on = true) { on_ = on; }
    inline void setOn(bool on) { on_ = on; }
    inline void sfx(uint8_t id, uint8_t = 0) { if (id < 16) sfxCount[id]++; }
    template <class E> inline void sfx(E e) { sfx((uint8_t)e); }
    template <class E> inline void sfx(E e, uint8_t s) { sfx((uint8_t)e, s); }
    inline void led(Led) {}
}
#define AUDIO_STEP(hz, end, ms) { (uint8_t)(((hz) + 10) / 20), (uint8_t)(((end) + 10) / 20), (uint8_t)(((ms) + 1) / 2) }
#define AUDIO_REST(ms) { 0, 0, (uint8_t)(((ms) + 1) / 2) }
#define AUDIO_STEPS(name) static const audio::Step name[]
#define AUDIO_EFFECT(steps, flags) { steps, (uint8_t)(sizeof(steps) / sizeof((steps)[0])), (uint8_t)(flags) }

namespace save {
    constexpr uint16_t MAX_DATA = 244;
    constexpr uint32_t magic(const char (&s)[5]) { return (uint32_t)s[0] | ((uint32_t)s[1] << 8) | ((uint32_t)s[2] << 16) | ((uint32_t)s[3] << 24); }
    extern int stores; extern uint8_t data[MAX_DATA]; extern bool have;
    template <class T> bool load(uint32_t, uint8_t, T &t) { static_assert(sizeof(T) <= MAX_DATA, "save"); if (!have) return false; memcpy((void *)&t, data, sizeof t); return true; }
    template <class T> bool store(uint32_t, uint8_t, const T &t) { stores++; memcpy(data, (const void *)&t, sizeof t); have = true; return true; }
}

namespace pal {
    extern uint16_t current[16];
    inline void init(const uint16_t *p) { memcpy(current, p, sizeof current); }
    inline void setCycling(bool) {}
    inline void setFx(uint8_t i, uint16_t c) { current[i & 15] = c; }
}
