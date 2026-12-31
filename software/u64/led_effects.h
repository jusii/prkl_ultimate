/*
 * led_effects.h - reactive key effects for the C64 Ultimate keyboard lights
 *
 * Plain functions and data without hardware access, so the same code runs in the firmware
 * and in the test on a PC. GPL-3.0, like the firmware it is built into.
 */
#ifndef LED_EFFECTS_H
#define LED_EFFECTS_H

#include <stdint.h>
#include <string.h>

#define FX_LEDS        71   // 0-69 keys, 70 power LED
#define FX_KEYS        70
#ifndef FX_POWER_LED      // the emulator test uses one it can show
#define FX_POWER_LED   70
#endif
#define FX_SLOTS       16   // splashes that can run at the same time
#define FX_RADIUS_MIN  1
#define FX_RADIUS_MAX  17

// Codes of the keyboard controller
#define FX_CODE_RESTORE    0x40
#define FX_CODE_SHIFTLOCK  0x41
#define FX_CODE_ALL_UP     0x55

// Key code (column * 8 + row, as the keyboard sends it) -> LED, for codes 0x00 to 0x41.
static const uint8_t fx_code_led[66] = {
    68, 69, 37, 36,  0,  5, 38, 67, // 1 LEFT CTRL STOP SPACE CBM Q 2
    66, 39, 34,  6,  7, 33, 40, 65, // 3 W A LSH Z S E 4
    64, 41, 32,  8,  9, 31, 42, 63, // 5 R D X C F T 6
    62, 43, 30, 10, 11, 29, 44, 61, // 7 Y G V B H U 8
    60, 45, 28, 12, 13, 27, 46, 59, // 9 I J N M K O 0
    58, 47, 26, 14, 15, 25, 48, 57, // + P L , . : @ -
    56, 49, 24, 16, 17, 23, 50, 55, // POUND * ; / RSH = UP HOME
    54, 22, 19, 18, 53, 52, 21, 20, // DEL RET RIGHT DOWN F1 F3 F5 F7
    51, 35,                         // RESTORE, SHIFT LOCK
};

// Middle of each key in eighths of a key width, from the left edge of the <- key's column.
// The space bar has LEDs 0 to 4, right to left.
struct fx_pos { int16_t x, y; };
static const struct fx_pos fx_position[FX_KEYS] = {
    {  84, 32 }, {  69, 32 }, {  55, 32 }, {  41, 32 }, {  26, 32 },              // space bar
    {   0, 24 }, {  10, 24 }, {  20, 24 }, {  28, 24 }, {  36, 24 }, {  44, 24 }, // C= LSH Z X C V
    {  52, 24 }, {  60, 24 }, {  68, 24 }, {  76, 24 }, {  84, 24 }, {  92, 24 }, // B N M , . /
    { 102, 24 }, { 112, 24 }, { 120, 24 }, { 136, 24 },                           // RSH DOWN RIGHT F7
    { 136, 16 }, { 116, 16 }, { 104, 16 }, {  96, 16 }, {  88, 16 }, {  80, 16 }, // F5 RET = ; : L
    {  72, 16 }, {  64, 16 }, {  56, 16 }, {  48, 16 }, {  40, 16 }, {  32, 16 }, // K J H G F D
    {  24, 16 }, {  16, 16 }, {   8, 16 }, {   0, 16 },                           // S A LOCK STOP
    {   2,  8 }, {  12,  8 }, {  20,  8 }, {  28,  8 }, {  36,  8 }, {  44,  8 }, // CTRL Q W E R T
    {  52,  8 }, {  60,  8 }, {  68,  8 }, {  76,  8 }, {  84,  8 }, {  92,  8 }, // Y U I O P @
    { 100,  8 }, { 108,  8 }, { 118,  8 }, { 136,  8 },                           // * ^ RESTORE F3
    { 136,  0 }, { 120,  0 }, { 112,  0 }, { 104,  0 }, {  96,  0 }, {  88,  0 }, // F1 DEL HOME L - +
    {  80,  0 }, {  72,  0 }, {  64,  0 }, {  56,  0 }, {  48,  0 }, {  40,  0 }, // 0 9 8 7 6 5
    {  32,  0 }, {  24,  0 }, {  16,  0 }, {   8,  0 }, {   0,  0 },              // 4 3 2 1 <-
};

static inline uint32_t fx_isqrt(uint32_t v)
{
    uint32_t r = 0, bit = 1u << 14;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else { r >>= 1; }
        bit >>= 2;
    }
    return r;
}

// Distance between two LEDs in eighths of a key
static inline uint8_t fx_distance(int a, int b)
{
    int dx = fx_position[a].x - fx_position[b].x;
    int dy = fx_position[a].y - fx_position[b].y;
    return (uint8_t)fx_isqrt((uint32_t)(dx*dx + dy*dy));
}

#define FX_WAVE_SPEED   98   // the wave runs 12 keys a second (eighths of a key per 1024 ms)
#define FX_WAVE_AHEAD    8   // light starts one key before the wave ...
#define FX_WAVE_TAIL    28   // ... and is gone this far behind it, next to the key,
#define FX_WAVE_TAIL_EDGE 10 // and this far at the edge: the fade gets shorter on the way out
#define FX_GLOW_MS     900   // the pressed key fades this long after its release

// The two strongest wave fronts on an LED that started at different keys
struct fx_crest { uint8_t first, second, origin; };

class SplashEffect
{
    struct splash { bool active; uint16_t age; uint8_t radius, origin; uint8_t dist[FX_KEYS]; };
    struct splash slot[FX_SLOTS];
    uint16_t glow[66];  // ms left, per key code
    bool held[66];

    static void add_crest(struct fx_crest *c, uint8_t v, uint8_t origin)
    {
        if (v > c->first) {
            if (origin != c->origin) c->second = c->first;
            c->first = v;
            c->origin = origin;
        } else if ((v > c->second) && (origin != c->origin)) {
            c->second = v;
        }
    }

    // the space bar is one key with five LEDs
    static bool is_origin(int code, int led)
    {
        int first = fx_code_led[code];
        return (first == 0) ? (led < 5) : (led == first);
    }
public:
    SplashEffect() { clear(); }

    void clear(void)
    {
        memset(slot, 0, sizeof(slot));
        memset(glow, 0, sizeof(glow));
        memset(held, 0, sizeof(held));
    }

    // One byte from the keyboard; radius in keys. Unknown codes are ignored.
    // Without the wave the key itself still lights.
    void key(uint8_t code, int radius, bool wave = true)
    {
        if (code == FX_CODE_ALL_UP) {
            memset(held, 0, sizeof(held));
            return;
        }
        uint8_t k = code & 0x7F;
        if (k >= sizeof(fx_code_led)) return;
        if (code & 0x80) {
            held[k] = false;
            return;
        }
        held[k] = true;
        glow[k] = FX_GLOW_MS;
        if (wave) launch(fx_code_led[k], radius);
    }

    // SHIFT LOCK stays down for as long as it is locked, so it does not count here
    bool is_held(int code) const { return held[code] && (code != FX_CODE_SHIFTLOCK); }
    bool any_held(void) const
    {
        for (int k = 0; k < 66; k++) if (is_held(k)) return true;
        return false;
    }

    // A wave from this LED; 0 stands for the whole space bar
    void launch(int origin, int radius)
    {
        if (radius < FX_RADIUS_MIN) radius = FX_RADIUS_MIN;
        if (radius > FX_RADIUS_MAX) radius = FX_RADIUS_MAX;
        // a free place, or the oldest one
        int use = 0;
        for (int i = 0; i < FX_SLOTS; i++) {
            if (!slot[i].active) { use = i; break; }
            if (slot[i].age > slot[use].age) use = i;
        }
        struct splash *s = &slot[use];
        s->active = true;
        s->age = 0;
        s->radius = (uint8_t)(radius * 8);
        s->origin = (uint8_t)origin;
        for (int led = 0; led < FX_KEYS; led++) {
            int d = fx_distance(origin, led);
            for (int o = 1; (origin == 0) && (o < 5); o++) {
                int e = fx_distance(o, led);
                if (e < d) d = e;
            }
            s->dist[led] = (uint8_t)d;
        }
    }

    void advance(uint32_t ms)
    {
        if (ms > 1000) ms = 1000;
        for (int i = 0; i < FX_SLOTS; i++) {
            if (!slot[i].active) continue;
            slot[i].age += ms;
            int front = (int)((uint32_t)slot[i].age * FX_WAVE_SPEED) >> 10;
            if (front > slot[i].radius + FX_WAVE_TAIL) slot[i].active = false;
        }
        for (int k = 0; k < 66; k++) {
            if (held[k]) continue;
            glow[k] = (glow[k] > ms) ? (uint16_t)(glow[k] - ms) : 0;
        }
    }

    bool idle(void) const
    {
        for (int i = 0; i < FX_SLOTS; i++) if (slot[i].active) return false;
        for (int k = 0; k < 66; k++) if (glow[k]) return false;
        return true;
    }

    // Brightness 0-255 of each key's LED, and how far out in its splash it is: 0 at the key,
    // 170 at the edge. Where splashes meet, the brighter one shows.
    void render(uint8_t *level, uint8_t *out, struct fx_crest *crest = 0) const
    {
        // 256 / tail for the tails from the edge to the key, rounded up so that it ends dark
        static const uint8_t slope[FX_WAVE_TAIL - FX_WAVE_TAIL_EDGE + 1] = {
            26, 24, 22, 20, 19, 18, 16, 16, 15, 14, 13, 13, 12, 12, 11, 11, 10, 10, 10 };
        memset(level, 0, FX_KEYS);
        memset(out, 0, FX_KEYS);
        for (int i = 0; i < FX_SLOTS; i++) {
            const struct splash *s = &slot[i];
            if (!s->active) continue;
            int front = (int)((uint32_t)s->age * FX_WAVE_SPEED) >> 10;
            for (int led = 0; led < FX_KEYS; led++) {
                int d = s->dist[led];
                if (d > s->radius) continue;
                int behind = front - d;
                int far = (d * fx_falloff(s->radius)) >> 8;
                int shorter = (far * 27) >> 8; // 0 at the key, 17 at the edge
                int v;
                if (behind >= 0) v = 255 - behind * slope[FX_WAVE_TAIL - FX_WAVE_TAIL_EDGE - shorter];
                else             v = (-behind >= FX_WAVE_AHEAD) ? 0 : 255 + behind * (256 / FX_WAVE_AHEAD);
                if (v <= 0) continue;
                // weaker with the distance: full at the key, about a third at the edge
                v = (v * (256 - far)) >> 8;
                if (crest && (behind <= FX_WAVE_AHEAD)) add_crest(&crest[led], (uint8_t)v, s->origin);
                v = (v * v + 255) >> 8;  // even steps for the eye
                if (v > level[led]) {
                    level[led] = (uint8_t)v;
                    out[led] = (uint8_t)far;
                }
            }
        }
        for (int k = 0; k < 66; k++) {
            if (!glow[k]) continue;
            int v = (glow[k] * 290) >> 10;    // FX_GLOW_MS -> 254
            v = (v * v + 255) >> 8;
            for (int led = 0; led < FX_KEYS; led++) {
                if (is_origin(k, led) && v > level[led]) {
                    level[led] = (uint8_t)v;
                    out[led] = 0;
                }
            }
        }
    }

    // 170 * 256 / radius for a radius in eighths; the processor has no divider
    static int fx_falloff(int radius8)
    {
        static const uint16_t t[FX_RADIUS_MAX + 1] = { 0, 5440, 2720, 1813, 1360, 1088, 906, 777, 680,
                                                       604, 544, 494, 453, 418, 388, 362, 340, 320 };
        return t[radius8 >> 3];
    }
};

struct fx_rgb { uint8_t r, g, b; };

// under * (256 - a) + over * a, a = 0 to 256
static inline struct fx_rgb fx_mix(struct fx_rgb under, struct fx_rgb over, uint32_t a)
{
    struct fx_rgb c = { (uint8_t)((under.r * (256 - a) + over.r * a) >> 8), (uint8_t)((under.g * (256 - a) + over.g * a) >> 8),
                        (uint8_t)((under.b * (256 - a) + over.b * a) >> 8) };
    return c;
}

// black - red - yellow - white
static inline struct fx_rgb fx_heat(int v)
{
    int r = v * 3, g = v * 3 - 255, b = v * 3 - 510;
    struct fx_rgb c = { (uint8_t)(r > 255 ? 255 : r), (uint8_t)(g < 0 ? 0 : g > 255 ? 255 : g), (uint8_t)(b < 0 ? 0 : b) };
    return c;
}

// around the colour wheel: 0 red, 256 green, 512 blue, 767 nearly red again
static inline struct fx_rgb fx_hue(int h)
{
    int up = h & 255, part = h >> 8;
    struct fx_rgb c = { (uint8_t)(part == 0 ? 255 - up : part == 2 ? up : 0), (uint8_t)(part == 0 ? up : part == 1 ? 255 - up : 0),
                        (uint8_t)(part == 1 ? up : part == 2 ? 255 - up : 0) };
    int most = (c.r > c.g) ? c.r : c.g; // full brightness all the way round
    if (c.b > most) most = c.b;
    int more = 255 - most;
    if (c.r) c.r += more;
    if (c.g) c.g += more;
    if (c.b) c.b += more;
    return c;
}

// Colour of a metal surface that has this hue; light: 0 shadow to 255 highlight. Metal does not only
// get brighter: its shadows lean towards red or blue, its highlights towards yellow or cyan, then white.
static inline struct fx_rgb fx_metal(int hue, int light)
{
    const struct fx_rgb none = { 0, 0, 0 }, white = { 255, 255, 255 };
    bool up = (hue <= 160) || ((hue >= 256) && (hue < 384)) || (hue >= 640);
    int lean = ((light - 128) * 5) >> 3;
    hue += up ? lean : -lean;
    if (hue < 0) hue += 768;
    if (hue >= 768) hue -= 768;
    struct fx_rgb c = fx_hue(hue);
    if (light > 170) c = fx_mix(c, white, (uint32_t)((light - 170) * 2));
    return fx_mix(none, c, (uint32_t)(14 + ((light * 242) >> 8)));
}

// First those that react to the keys, from Ink on over a lit keyboard; then shows that just run.
// The numbers are stored in the settings: a new effect goes to the end, after Off.
enum { FX_KEY_SPLASH = 0, FX_KEY_NOVA, FX_KEY_WATER, FX_KEY_LIGHTNING, FX_KEY_PHOSPHOR, FX_KEY_SPEED,
       FX_KEY_INK, FX_KEY_WAVE, FX_KEY_SQUEEZE,
       FX_KEY_MATRIX, FX_KEY_BLOCKS, FX_KEY_FLIES, FX_KEY_PONG, FX_KEY_SNAKE, FX_KEY_OFF, FX_KEY_EFFECTS };
enum { FX_SID_SPLASHES = 0, FX_SID_LIGHTS, FX_SID_INK };
enum { FX_GLOW_MAIN = 0, FX_GLOW_THERMAL, FX_GLOW_PLASMA, FX_GLOW_SPECTRUM, FX_GLOW_RADAR };
enum { FX_IDLE_OFF = 0, FX_IDLE_MATRIX, FX_IDLE_FIRE, FX_IDLE_SNAKE, FX_IDLE_BLOCKS, FX_IDLE_STORM,
       FX_IDLE_RAIN, FX_IDLE_PONG, FX_IDLE_FLIES, FX_IDLE_SHOWS };
enum { FX_HEAD_1541 = 0, FX_HEAD_1571, FX_HEAD_1581 }; // as t_drive_type

struct fx_settings {
    uint8_t  key_effect, radius, idle_show, tracker; // tracker: bit 0 drive A, bit 1 drive B
    bool     sid, sharp;
    uint8_t  sid_style;
    bool     rainbow;         // ink: every drop another colour
    uint16_t hue, ink_hue;    // of the surface and of single coloured ink, 0 to 767
    uint16_t sid_hue[6];      // of the voices' ink
    struct fx_rgb metal[5];   // the surface from shadow to highlight
    uint32_t idle_ms;
    uint8_t  glow_type;
    uint16_t fade;            // of the phosphor: 1310720 / the ms until it is dark
    struct fx_rgb main;
    struct fx_rgb wheel[171]; // colour by the place in a splash, 0 at the key
    struct fx_rgb voice[6], head[2]; // voice 3 to 5: second SID
};

struct fx_input {
    uint8_t env[6];                                      // the SID voices' envelopes; 3 to 5: second SID
    struct { bool on; uint8_t type, pos, side; } drive[2]; // pos: half tracks, on a 1581 tracks
};

// Falling Blocks: ways to fill the four full rows with 16 pieces. One digit a key, from the left: the
// piece that lands there. Every piece can slide in from the right without passing through another.
struct fx_layout { uint64_t row[4]; char kind[17]; }; // kind: I O T S Z J L
static const struct fx_layout fx_layouts[] = {
        { { 0x1111446999bbbbffull, 0x0024466679aaddffull, 0x022355777aaccddeull, 0x02333558888cceeeull }, "5042342605301461" },
        { { 0x0033366888bbbbffull, 0x0223446678aaddffull, 0x022445777aaccddeull, 0x11115559999cceeeull }, "5012324650301461" },
        { { 0x000455577aaaaeefull, 0x02244577999cceefull, 0x11224668889bccffull, 0x113333668bbbddddull }, "6140324325064015" },
        { { 0x00336666999cceeeull, 0x002335579aaccddeull, 0x1222557778aaddffull, 0x1114444888bbbbffull }, "1524030266401351" },
        { { 0x11115558888cceeeull, 0x022445777aaccddeull, 0x0223446679aaddffull, 0x0033366999bbbbffull }, "6012423506401351" },
        { { 0x1133366999bbbbffull, 0x0113446679aaddffull, 0x000445777aaccddeull, 0x22225558888cceeeull }, "5402324605301461" },
};

// All layers of the mode "Effects": idle show, key effect, SID splashes, drive heads
class KeyEffects
{
    enum { STEP_MS = 20, GW = 35, GH = 9, FW = 18, FH = 5, BOLTS = 4, NOVAS = 10, FULL = 65280, HALO = 35, LONGEST = 12, DROPS = 14, RINGS = 16, GLINT = 512 };
    enum { USER = 0, SHOW = 1 }; // the effect of the real keys, and that of an idle show

    SplashEffect keys[2], voice[3], cyan; // cyan: every other raindrop
    struct { bool armed; uint8_t low, peak; uint16_t since; } note[6];
    uint8_t  flash[2][FX_KEYS];
    int16_t  water[2][GH][GW], speed[2][GH][GW];
    bool     water_moves[2];
    uint8_t  damp[2];
    struct   { uint16_t age; bool active; uint8_t level[FX_KEYS], out[FX_KEYS]; } bolt[2][BOLTS];
    int      last_led[2];
    struct   { uint16_t phase, level, halo; uint8_t charge; bool rising; } phos[2][66]; // per key code
    uint8_t  halo_part[HALO * HALO], halo_radius; // by the distance squared
    uint16_t typing;
    uint8_t  fire[FH][FW], flame[FH][FW], fire_wait;
    struct   { int16_t y, v; } drop[FW];
    struct   { int32_t pos; bool seen; uint8_t trail[FX_KEYS]; } head[2];
    struct   { uint8_t layout, piece, off, wait, end; } tetris;
    uint16_t next_press;
    uint8_t  burst;
    struct   { uint8_t state, code, reach; uint16_t age, charge; uint8_t dist[FX_KEYS]; } nova[NOVAS]; // state: 0 none, GATHER, BURST
    struct   { int8_t x[3], y[3], dx; int16_t at, slope; uint8_t wait; } pong; // the block and its trail
    struct   { int8_t x[LONGEST], y[LONGEST], exit; uint8_t length, dir, wait, hunger, food, rest; bool leaving; } snake;
    // the lit keyboard
    uint16_t glint;              // where the glint is, in steps
    struct   { bool active; uint8_t code, voice, age; uint16_t hue; int16_t size, reach; uint8_t dist[FX_KEYS]; } drop_of[DROPS]; // sizes in 1/16 of an eighth
    uint16_t ink[FX_KEYS], ink_hue[FX_KEYS], next_hue;
    struct   { bool active; uint8_t age, reach; uint8_t dist[FX_KEYS]; } ring[RINGS];
    uint16_t turn[FX_KEYS], turn_to[FX_KEYS]; // how far a key's hue has moved
    struct   { uint8_t code, least; int16_t deep, wide; uint8_t dist[FX_KEYS]; } dent[DROPS]; // deep: 4096 = all the way; wide: 1/16 of an eighth
    uint8_t  heard;              // notes since the last step
    // the music
    struct   { int16_t x, y, to_x, to_y; uint16_t rest; uint8_t level, last, still, kick; } light[6]; // places in 1/16 of an eighth
    uint16_t split, music_on;    // 0 to 256: how far two SIDs share the keyboard, and whether music plays
    uint8_t  fuel[FW], aim[FW];
    uint8_t  fly_color[66]; // 0 green to 255 yellow
    uint8_t  both, music, apart; // steps left; apart: how long the SIDs have played different things
    uint32_t quiet, seed;
    uint16_t show, wipe, acc;
    uint8_t  show_kind, wipe_led;
    bool     wiping;

    typedef const struct fx_settings *settings;
    typedef const struct fx_input *input;

    // A key effect. A function that is 0 is not needed. "on": this effect is the chosen one; the others
    // are stepped as well, so that they can clear what they keep. rgb is black before "under".
    struct effect {
        const char *name;                                        // in the menu; (R): responds to the keys
        void (KeyEffects::*press)(int code, settings s);         // a key goes down
        void (KeyEffects::*step)(bool on, input in, settings s); // every 20 ms
        void (KeyEffects::*draw)(struct fx_rgb *rgb, settings s);  // over the idle show
        void (KeyEffects::*under)(struct fx_rgb *rgb, settings s); // below the idle show
        uint8_t show;                                            // FX_IDLE_...: the show that this effect is
    };

    // By FX_KEY_...
    static const struct effect &effect_row(int n)
    {
        typedef KeyEffects K;
        static const struct effect t[] = {
            // name             press                step              draw                under              show
            { "Splash (R)",       &K::press_wave,      0,                &K::draw_splash,    0,                 FX_IDLE_OFF },
            { "Supernova (R)",    &K::press_nova,      0,                &K::draw_nova,      0,                 FX_IDLE_OFF }, // steps in advance()
            { "Water (R)",        &K::press_water,     &K::step_pool,    &K::draw_water,     0,                 FX_IDLE_OFF },
            { "Lightning (R)",    &K::press_lightning, 0,                &K::draw_lightning, 0,                 FX_IDLE_OFF },
            { "Phosphor (R)",     &K::press_phosphor,  &K::step_glow,    &K::draw_glow,      0,                 FX_IDLE_OFF },
            { "Typing Speed (R)", &K::press_wave,      0,                &K::draw_speed,     &K::under_flames,  FX_IDLE_OFF }, // steps in advance()
            { "Ink (R)",          &K::press_ink,       &K::step_ink,     0,                  &K::under_surface, FX_IDLE_OFF },
            { "Color Wave (R)",   &K::press_ring,      &K::step_wave,    0,                  &K::under_surface, FX_IDLE_OFF },
            { "Squeeze (R)",      &K::press_dent,      &K::step_squeeze, 0,                  &K::under_surface, FX_IDLE_OFF },
            { "Matrix Rain",      0,                   0,                0,                  0,                 FX_IDLE_MATRIX },
            { "Falling Blocks",   0,                   0,                0,                  0,                 FX_IDLE_BLOCKS },
            { "Fireflies",        0,                   0,                0,                  0,                 FX_IDLE_FLIES },
            { "Pong",             0,                   0,                0,                  0,                 FX_IDLE_PONG },
            { "Snake",            0,                   0,                0,                  0,                 FX_IDLE_SNAKE },
            { "Off",              0,                   0,                0,                  0,                 FX_IDLE_OFF },
        };
        static_assert(sizeof(t) / sizeof(t[0]) == FX_KEY_EFFECTS, "a row for every key effect");
        return t[((n >= 0) && (n < FX_KEY_EFFECTS)) ? n : (int)FX_KEY_OFF];
    }

    // An idle show. It gives a color for each key, or draws a scene of its own over black.
    struct idle_show {
        const char *name;
        void (KeyEffects::*start)(void);
        void (KeyEffects::*step)(settings s);                    // every 20 ms
        struct fx_rgb (KeyEffects::*color)(int led) const;
        void (KeyEffects::*draw)(struct fx_rgb *rgb, settings s);
    };

    // By FX_IDLE_...
    static const struct idle_show &show_row(int n)
    {
        typedef KeyEffects K;
        static const struct idle_show t[] = {
            // name             start            step             color             draw
            { "Off",             0,               0,               0,                0 },
            { "Matrix Rain",     0,               &K::step_matrix, &K::matrix_color, 0 },
            { "Fire",            0,               0,               &K::fire_color,   0 }, // steps in advance()
            { "Snake",           &K::start_snake, &K::step_snake,  &K::snake_color,  0 },
            { "Falling Blocks",  0,               &K::step_blocks, &K::block_color,  0 }, // starts in start_show()
            { "Lightning Storm", 0,               &K::step_storm,  0,                &K::draw_storm },
            { "Raindrops",       0,               &K::step_rain,   0,                &K::draw_rain },
            { "Pong",            &K::start_pong,  &K::step_pong,   &K::pong_color,   0 },
            { "Fireflies",       0,               &K::step_flies,  0,                &K::draw_flies },
        };
        static_assert(sizeof(t) / sizeof(t[0]) == FX_IDLE_SHOWS, "a row for every idle show");
        return t[((n >= 0) && (n < FX_IDLE_SHOWS)) ? n : (int)FX_IDLE_OFF];
    }

    uint32_t rnd(uint32_t n) // 0 to n - 1
    {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        return ((seed & 0xFFFF) * n) >> 16;
    }
    static int toward0(int v, int shift) { return (v >= 0) ? (v >> shift) : -((-v) >> shift); }
    static int absolute(int v) { return (v < 0) ? -v : v; }
    static uint8_t less(uint8_t v, int by) { return (v > by) ? (uint8_t)(v - by) : 0; }

    // Light left of a flash; phase 0 is the release, 65536 dark. Phosphor drops fast and has a long
    // tail, (1 - t) / (1 + 5 t); fireflies sink evenly.
    static uint16_t afterglow(uint32_t phase, bool soft)
    {
        static const uint16_t t[33] = { 65280, 54694, 46629, 40279, 35151, 30922, 27375, 24358, 21760, 19499, 17514, 15757,
            14191, 12787, 11520, 10372, 9326, 8369, 7491, 6682, 5935, 5241, 4597, 3997, 3436, 2911, 2418, 1954, 1518, 1106, 717, 349, 0 };
        if (phase >= 65535) return 0;
        if (soft) {
            uint32_t v = (65535 - phase) >> 1;
            return (uint16_t)(((v * v) >> 14) * 255 >> 8);
        }
        int i = phase >> 11;
        return (uint16_t)(t[i] - (((uint32_t)(t[i] - t[i + 1]) * (phase & 2047)) >> 11));
    }

    // Heat leaves more slowly: halfway between (1 - t) and its square
    static uint16_t cooling(uint32_t phase)
    {
        if (phase >= 65535) return 0;
        uint32_t v = (65535 - phase) >> 1;
        return (uint16_t)(((v + ((v * v) >> 15)) * 255) >> 8);
    }

    void excite(int layer, int k)
    {
        phos[layer][k].phase = 0;
        phos[layer][k].charge = 0;
        phos[layer][k].rising = true;
        if (layer == USER) phos[layer][k].level = FULL;
        else fly_color[k] = (uint8_t)rnd(256);
    }

    void step_phosphor(int layer, const struct fx_settings *s)
    {
        bool soft = (layer == SHOW); // fireflies swell, keys flash
        bool hot = !soft && (s->glow_type == FX_GLOW_THERMAL);
        const int slow = 1;          // ... in about 0.1 s, and are gone 1 s later, whatever the settings
        uint32_t fade = soft ? 1311 : s->fade;
        for (int k = 0; k < 66; k++) {
            uint16_t &level = phos[layer][k].level, &halo = phos[layer][k].halo, &phase = phos[layer][k].phase;
            uint8_t &charge = phos[layer][k].charge;
            if (phos[layer][k].rising) {
                level = soft ? (uint16_t)(level + ((FULL - level) >> slow)) : (uint16_t)FULL;
                if (keys[layer].is_held(k)) {
                    if (charge < 252) charge += 3;
                } else if (level > FULL - 2560) {
                    phos[layer][k].rising = false;
                }
            } else if (level) { // after 2 s down it lasts half as long again
                uint32_t p = phase + ((fade * (256u - ((charge * 85u) >> 8))) >> 8);
                phase = (uint16_t)((p > 65535) ? 65535 : p);
                uint16_t v = hot ? cooling(phase) : afterglow(phase, soft);
                if (v < level) level = v;
            }
            if (soft) halo = (uint16_t)(halo + (((int)level - (int)halo) >> (slow + 1))); // follows the key
            else if (hot) halo = level;
            else      halo = (uint16_t)(((uint32_t)level * level) >> 16);                 // is gone before it
        }
    }

    void step_glow(bool, input, settings s) { step_phosphor(USER, s); } // goes out by itself

    // How much of a key's light reaches this far. Radius 1: nothing; 4: 15 % beside the key and
    // 12 % diagonally; 17: 45 % beside it, four keys far.
    void fill_halo(int radius)
    {
        static const uint8_t near[3][5] = { { 0, 0, 0, 0, 0 }, { 22, 12, 12, 0, 0 }, { 30, 22, 22, 12, 12 } };
        static const uint8_t four[5] = { 38, 31, 31, 20, 20 };
        halo_radius = (uint8_t)radius;
        int reach = 16 + (((radius - 4) * 22) / 13), top = 38 + (radius - 4) * 6;
        for (int d = 1, i = 0; i < HALO * HALO; i++) {
            if (i > d * d) d++; // the distance, rounded up
            int v;
            if (radius <= 4) v = (d <= 8) ? ((radius == 4) ? four[0] : near[radius - 1][0]) : (d > 12) ? 0 : (radius == 4) ? four[d - 8] : near[radius - 1][d - 8];
            else             v = (d <= 8) ? top : (d >= reach) ? 0 : (top * (reach - d)) / (reach - 8);
            halo_part[i] = (uint8_t)v;
        }
    }

    // The colour while a glow fades. More distance is cooler: with Thermal and Plasma the keys
    // around a hot one are further down the scale. apart: 0 on the key itself
    static struct fx_rgb glow_color(uint32_t phase, int apart, const struct fx_settings *s)
    {
        static const struct fx_rgb scale[3][9] = {
            { { 255, 255, 255 }, { 255, 240, 140 }, { 255, 220,  40 }, { 255, 165,   0 }, { 255, 105,   0 }, { 255,  55,   0 }, { 255,  20,   0 }, { 255,   0,   0 }, { 255,   0,   0 } }, // Thermal
            { { 255, 255, 255 }, { 255, 190, 240 }, { 255, 110, 220 }, { 255,  50, 210 }, { 230,  20, 255 }, { 160,   0, 255 }, { 100,   0, 255 }, {  50,   0, 255 }, {  10,   0, 255 } }, // Plasma
            { { 255,   0,   0 }, { 255,  90,   0 }, { 255, 190,   0 }, { 150, 255,   0 }, {   0, 255,   0 }, {   0, 255, 170 }, {   0, 120, 255 }, {  30,   0, 255 }, { 150,   0, 255 } }, // Spectrum
        };
        static const struct fx_rgb radar[3] = { { 170, 200, 255 }, { 170, 255, 20 }, { 90, 255, 0 } }; // flash, soon after, end
        if (s->glow_type == FX_GLOW_RADAR) {
            if (phase < 8192) return fx_mix(radar[0], radar[1], phase >> 5);
            return fx_mix(radar[1], radar[2], ((phase - 8192) * 293) >> 16);
        }
        if ((s->glow_type < FX_GLOW_THERMAL) || (s->glow_type > FX_GLOW_SPECTRUM)) return s->main;
        // halfway between even in time and even in light, so most colours pass while it is bright
        int p = ((int)(phase >> 8) + 255 - (afterglow(phase, false) >> 8)) >> 1;
        if (apart && (s->glow_type != FX_GLOW_SPECTRUM)) p += ((255 - p) * apart) >> 9;
        const struct fx_rgb *c = scale[s->glow_type - FX_GLOW_THERMAL];
        return fx_mix(c[p >> 5], c[(p >> 5) + 1], (p & 31) << 3);
    }

    // Only the brightest light counts on each LED: nothing adds up, however fast one types.
    void draw_phosphor(int layer, struct fx_rgb *rgb, const struct fx_settings *s)
    {
        if ((layer == USER) && (halo_radius != s->radius)) fill_halo((s->radius < FX_RADIUS_MIN) ? FX_RADIUS_MIN : (s->radius > FX_RADIUS_MAX) ? FX_RADIUS_MAX : s->radius);
        bool hot = (layer == USER) && (s->glow_type == FX_GLOW_THERMAL);
        uint8_t best[FX_KEYS], from[FX_KEYS], apart[FX_KEYS];
        memset(best, 0, sizeof(best));
        for (int k = 0; k < 66; k++) {
            int own = phos[layer][k].level >> 8, halo = phos[layer][k].halo >> 8;
            if (own < 3) own = 0; // the last steps would only flicker
            if (!own && !halo) continue;
            // Thermal: the heat spreads while the key cools, so the keys around it keep their light
            // until they are deep red, but never come above 4/5 of the key's
            int gain = hot ? 256 + (int)(((uint32_t)phos[layer][k].phase * 384) >> 16) : 256;
            int first = fx_code_led[k], last = first ? first : 4;
            for (int j = 0; j < FX_KEYS; j++) {
                int v = own, part = 256;
                if (!is_origin(k, j)) {
                    int d2 = 9999;
                    for (int o = first; o <= last; o++) { // the nearest part of the space bar
                        int dx = fx_position[o].x - fx_position[j].x, dy = fx_position[o].y - fx_position[j].y;
                        if (dx * dx + dy * dy < d2) d2 = dx * dx + dy * dy;
                    }
                    if (layer == SHOW) part = (d2 <= 64) ? 46 : (d2 <= 100) ? 32 : 0; // fireflies stay small
                    else               part = (d2 < HALO * HALO) ? halo_part[d2] : 0;
                    int share = (part * gain) >> 8;
                    if (hot && (share > 205)) share = 205;
                    v = (halo * share) >> 8;
                    if (v < 2) v = 0;
                }
                if (v > best[j]) { best[j] = (uint8_t)v; from[j] = (uint8_t)k; apart[j] = (uint8_t)((part == 256) ? 0 : 256 - part); }
            }
        }
        const struct fx_rgb green = { 50, 255, 0 }, yellow = { 255, 190, 0 };
        for (int j = 0; j < FX_KEYS; j++) {
            if (!best[j]) continue;
            brighter(&rgb[j], (layer == SHOW) ? fx_mix(green, yellow, fly_color[from[j]]) : glow_color(phos[layer][from[j]].phase, apart[j], s), best[j]);
        }
    }

    static bool is_origin(int code, int led) { int first = fx_code_led[code]; return first ? (led == first) : (led < 5); }

    void drop_in(int layer, int led, int size)
    {
        int cx = fx_position[led].x >> 2, cy = fx_position[led].y >> 2;
        for (int y = cy - 1; y <= cy + 1; y++) {
            for (int x = cx - 1; x <= cx + 1; x++) {
                if ((x < 0) || (y < 0) || (x >= GW) || (y >= GH)) continue;
                int v = water[layer][y][x] + (size >> (absolute(x - cx) + absolute(y - cy)));
                water[layer][y][x] = (int16_t)((v > 16000) ? 16000 : v);
            }
        }
        water_moves[layer] = true;
    }

    // waves on a surface with half a key per cell; the edges throw them back. The radius sets how
    // often they lose a little: once a step at 4, more often below, less often above.
    void step_water(int layer, int radius)
    {
        static const uint8_t losses[FX_RADIUS_MAX + 1] = { 16, 160, 80, 36, 16, 14, 13, 12, 11, 10, 9, 9, 8, 8, 7, 7, 6, 6 }; // in 16ths
        if (!water_moves[layer]) return;
        int16_t (*water)[GW] = this->water[layer], (*speed)[GW] = this->speed[layer];
        int most = 0, times = 0;
        damp[layer] = (uint8_t)(damp[layer] + losses[(radius > FX_RADIUS_MAX) ? FX_RADIUS_MAX : radius]);
        while (damp[layer] >= 16) { damp[layer] -= 16; times++; }
        for (int y = 0; y < GH; y++) {
            for (int x = 0; x < GW; x++) {
                int h = water[y][x];
                int sum = water[y][x ? x - 1 : 0] + water[y][(x < GW - 1) ? x + 1 : x]
                        + water[y ? y - 1 : 0][x] + water[(y < GH - 1) ? y + 1 : y][x];
                int v = speed[y][x] + toward0((sum - 4 * h) * 59, 8);
                for (int i = 0; i < times; i++) v -= toward0(v, 6);
                speed[y][x] = (int16_t)((v > 32000) ? 32000 : (v < -32000) ? -32000 : v);
            }
        }
        for (int y = 0; y < GH; y++) {
            for (int x = 0; x < GW; x++) {
                int h = water[y][x] + speed[y][x];
                for (int i = 0; i < times; i++) h -= toward0(h, 5);
                water[y][x] = (int16_t)((h > 16000) ? 16000 : (h < -16000) ? -16000 : h);
                if (absolute(h) > most) most = absolute(h);
                if (absolute(speed[y][x]) > most) most = absolute(speed[y][x]);
            }
        }
        if (most < 64) calm(layer);
    }

    void step_pool(bool on, input, settings s) { if (on) step_water(USER, s->radius); }

    void calm(int layer)
    {
        memset(water[layer], 0, sizeof(water[layer]));
        memset(speed[layer], 0, sizeof(speed[layer]));
        water_moves[layer] = false;
    }

    // a jagged line of 33 points; every LED it passes lights
    void line(int layer, int which, int ax, int ay, int bx, int by, int rough, int bright, int out0)
    {
        int16_t px[33], py[33];
        px[0] = ax; py[0] = ay; px[32] = bx; py[32] = by;
        for (int half = 16; half; half >>= 1) {
            for (int i = half; i < 32; i += 2 * half) {
                px[i] = (px[i - half] + px[i + half]) / 2 + (int)rnd(rough + 1) - rough / 2;
                py[i] = (py[i - half] + py[i + half]) / 2 + (int)rnd(rough + 1) - rough / 2;
            }
            rough /= 2;
        }
        for (int i = 0; i <= 32; i++) {
            int best = 0, least = 1000;
            for (int led = 0; led < FX_KEYS; led++) {
                int d = absolute(fx_position[led].x - px[i]) + absolute(fx_position[led].y - py[i]);
                if (d < least) { least = d; best = led; }
            }
            if (bright > bolt[layer][which].level[best]) {
                bolt[layer][which].level[best] = (uint8_t)bright;
                int o = out0 + ((i * 85) >> 4);
                bolt[layer][which].out[best] = (uint8_t)((o > 170) ? 170 : o);
            }
        }
    }

    // Radius 4 and up: all the way from the last key, above 4 with more and longer branches;
    // below 4 only the last 2, 4 or 8 keys of the way.
    void strike(int layer, int to, int radius)
    {
        int from = last_led[layer], use = 0;
        if ((from < 0) || (from == to)) {
            do { from = 53 + rnd(17); } while (from == to); // out of the top row
        }
        for (int i = 0; i < BOLTS; i++) {
            if (!bolt[layer][i].active) { use = i; break; }
            if (bolt[layer][i].age > bolt[layer][use].age) use = i;
        }
        memset(&bolt[layer][use], 0, sizeof(bolt[layer][use]));
        bolt[layer][use].active = true;
        int ax = fx_position[from].x, ay = fx_position[from].y, bx = fx_position[to].x, by = fx_position[to].y;
        if (radius < 4) {
            int most = 8 << radius, far = fx_distance(from, to);
            if (far > most) {
                ax = bx + (ax - bx) * most / far;
                ay = by + (ay - by) * most / far;
            }
        }
        line(layer, use, ax, ay, bx, by, 20, 255, 0);
        if ((radius < 4) || (absolute(ax - bx) <= 24)) return;
        int branches = (radius <= 4) ? 1 : 1 + ((radius - 1) >> 2), wide = 24 + ((radius > 4) ? (radius - 4) * 3 : 0);
        for (int i = 1; i <= branches; i++) { // the first from the middle
            int at = (i == 1) ? 128 : 32 + (int)rnd(192);
            int mx = (i == 1) ? (ax + bx) / 2 : ax + (((bx - ax) * at) >> 8), my = (i == 1) ? (ay + by) / 2 : ay + (((by - ay) * at) >> 8);
            line(layer, use, mx, my, mx + (int)rnd(2 * wide + 1) - wide, (my > 16) ? 0 : 32, 8, 150, 85);
        }
    }

    // The idle show: every column is a flame of its own that grows and dies down
    void step_flames(void)
    {
        if (++fire_wait >= 3) {
            fire_wait = 0;
            for (int x = 0; x < FW; x++) {
                if (!rnd(10)) aim[x] = (uint8_t)(rnd(5) < 2 ? 70 + rnd(60) : 180 + rnd(76));
                fuel[x] = (uint8_t)(fuel[x] + (((int)aim[x] - (int)fuel[x]) >> 2));
            }
            for (int y = 0; y < FH - 1; y++) {
                for (int x = 0; x < FW; x++) {
                    int l = fire[y + 1][x ? x - 1 : 0], m = fire[y + 1][x], r = fire[y + 1][(x < FW - 1) ? x + 1 : x];
                    fire[y][x] = less((uint8_t)((l + 14 * m + r) >> 4), 18 + rnd(34));
                }
            }
            for (int x = 0; x < FW; x++) fire[FH - 1][x] = less(fuel[x], rnd(40));
        }
        for (int y = 0; y < FH; y++) {
            for (int x = 0; x < FW; x++) flame[y][x] = (uint8_t)((flame[y][x] + fire[y][x]) >> 1);
        }
    }

    void step_fire(bool lit)
    {
        if (++fire_wait >= 3) { // the flames move 17 times a second
            fire_wait = 0;
            for (int y = 0; y < FH - 1; y++) {
                for (int x = 0; x < FW; x++) {
                    int l = fire[y + 1][x ? x - 1 : 0], m = fire[y + 1][x], r = fire[y + 1][(x < FW - 1) ? x + 1 : x];
                    fire[y][x] = less((uint8_t)((l + 2 * m + r) >> 2), 10 + rnd(50));
                }
            }
            for (int x = 0; x < FW; x++) fire[FH - 1][x] = lit ? (uint8_t)(110 + rnd(146)) : 0;
        }
        for (int y = 0; y < FH; y++) {
            for (int x = 0; x < FW; x++) flame[y][x] = (uint8_t)((flame[y][x] * 3 + fire[y][x]) >> 2);
        }
    }

    void new_drop(int x) { drop[x].y = (int16_t)(-256 * (int)(8 + rnd(50))); drop[x].v = (int16_t)(120 + rnd(200)); }

    // What a key does in an effect besides the glow
    void press_wave(int code, settings s)      { keys[USER].launch(fx_code_led[code], s->radius); }
    void press_nova(int code, settings)        { gather(code); }
    void press_lightning(int code, settings s) { strike(USER, fx_code_led[code], s->radius); }
    void press_phosphor(int code, settings)    { excite(USER, code); }
    void press_ink(int code, settings s)       { add_drop(fx_code_led[code], code, 0xFF, 0, s->radius); }
    void press_ring(int code, settings s)      { add_ring(fx_code_led[code], s->radius); }
    void press_water(int code, settings)
    {
        int led = fx_code_led[code];
        if (led) drop_in(USER, led, 12000);
        else for (int i = 0; i < 5; i++) drop_in(USER, i, 6000);
    }

    // The shows that press keys: whether it is time for the next one
    bool next_due(void)
    {
        if (next_press > STEP_MS) { next_press -= STEP_MS; return false; }
        return true;
    }

    // Lightning comes in bursts with quiet between them
    void step_storm(settings s)
    {
        if (!next_due()) return;
        int code = rnd(66);
        if (!burst) burst = (uint8_t)(1 + rnd(3));
        next_press = (uint16_t)(--burst ? 120 + rnd(280) : 1200 + rnd(3800));
        if (rnd(4)) last_led[SHOW] = -1; // mostly out of the top row
        while (fx_position[fx_code_led[code]].y == 0) code = rnd(66);
        tap(&keys[SHOW], code, s, false);
        strike(SHOW, fx_code_led[code], s->radius);
        last_led[SHOW] = fx_code_led[code];
    }

    void step_rain(settings s)
    {
        if (!next_due()) return;
        int code = rnd(66);
        next_press = (uint16_t)(150 + rnd(650));
        tap(rnd(2) ? &cyan : &keys[SHOW], code, s, true);
    }

    void step_flies(settings s)
    {
        if (next_due()) {
            int code = rnd(66);
            next_press = (uint16_t)(150 + rnd(550));
            tap(&keys[SHOW], code, s, false);
            excite(SHOW, code);
        }
        step_phosphor(SHOW, s);
    }

    // presses a key and lets it go
    static void tap(SplashEffect *k, int code, settings s, bool wave)
    {
        k->key(code, s->radius, wave);
        k->key(code | 0x80, s->radius);
    }

    // Supernova: light rushes in while the key is down, for 0.2 s at least. When the key goes up, or
    // after 1.5 s, there is a moment of dark, a white flash and a thin ring that cools on its way out.
    enum { GATHER = 1, BURST, PULL_MS = 200, DARK_MS = 40, RING_MS = 70, EMBER_MS = 700, RING_SPEED = 196, RING_TAIL = 12 };

    void gather(int code)
    {
        int use = 0, oldest = -1;
        for (int i = 0; i < NOVAS; i++) {
            int a = !nova[i].state ? 1 << 20 : nova[i].age + ((nova[i].state == BURST) ? 10000 : 0);
            if (a > oldest) { oldest = a; use = i; }
        }
        nova[use].state = GATHER;
        nova[use].code = (uint8_t)code;
        nova[use].age = nova[use].charge = 0;
        measure(fx_code_led[code], nova[use].dist);
    }

    // distance of every LED from a key; 0 stands for the whole space bar with its five LEDs
    static void measure(int first, uint8_t *dist)
    {
        int last = first ? first : 4;
        for (int j = 0; j < FX_KEYS; j++) {
            int d = 255;
            for (int o = first; o <= last; o++) { int e = fx_distance(o, j); if (e < d) d = e; }
            dist[j] = (uint8_t)d;
        }
    }

    void step_nova(uint32_t ms, const struct fx_settings *s)
    {
        for (int i = 0; i < NOVAS; i++) {
            if (!nova[i].state) continue;
            if (s->key_effect != FX_KEY_NOVA) { nova[i].state = 0; continue; }
            nova[i].age += ms;
            if (nova[i].state == GATHER) {
                bool down = keys[USER].is_held(nova[i].code);
                if (down) {
                    uint32_t c = nova[i].charge + ms * 44; // full after 1.5 s
                    nova[i].charge = (uint16_t)((c > 65535) ? 65535 : c);
                }
                if ((nova[i].age >= PULL_MS) && (!down || (nova[i].charge == 65535))) {
                    int r = s->radius + ((s->radius * (nova[i].charge >> 8) + 128) >> 8); // up to twice as far
                    nova[i].reach = (uint8_t)((r < FX_RADIUS_MIN) ? FX_RADIUS_MIN : (r > FX_RADIUS_MAX) ? FX_RADIUS_MAX : r);
                    nova[i].state = BURST;
                    nova[i].age = 0;
                }
            } else if ((nova[i].age > EMBER_MS) && (ring_at(nova[i].age) > nova[i].reach * 8 + RING_TAIL)) {
                nova[i].state = 0;
            }
        }
    }

    static int ring_at(int age) { return ((age - RING_MS) * RING_SPEED) >> 10; }

    void draw_nova(struct fx_rgb *rgb, const struct fx_settings *s)
    {
        const struct fx_rgb white = { 255, 255, 255 };
        for (int i = 0; i < NOVAS; i++) {
            if (!nova[i].state) continue;
            int age = nova[i].age, charge = nova[i].charge >> 8;
            if (nova[i].state == GATHER) {
                // one ring after the other falls in, faster and brighter towards the key
                int from = ((s->radius < 6) ? (int)s->radius : 6) * 8 + 4;
                int t = ((age * 328) >> 8) & 255, fall = (t * t) >> 8;
                int p = from - ((from * fall) >> 8), top = 60 + ((fall * 150) >> 8);
                for (int j = 0; j < FX_KEYS; j++) {
                    int d = nova[i].dist[j], v;
                    if (!d) v = 70 + ((charge * 185) >> 8);
                    else if (d > from) continue;
                    else v = (d < p) ? top - (p - d) * 24 : top - (d - p) * 14;
                    if (v <= 0) continue;
                    int out = (d * SplashEffect::fx_falloff(from & ~7)) >> 8;
                    struct fx_rgb c = s->wheel[(out > 170) ? 170 : out];
                    if (!d) c = fx_mix(c, white, charge);
                    brighter(&rgb[j], c, (uint8_t)((v * v + 255) >> 8));
                }
                continue;
            }
            if (age < DARK_MS) continue;
            int reach = nova[i].reach * 8, front = ring_at(age), wide = 10 + (charge >> 4); // of the flash
            for (int j = 0; j < FX_KEYS; j++) {
                int d = nova[i].dist[j];
                if (age < DARK_MS + 80) { // the flash
                    int v = !d ? 255 : (d <= wide) ? 190 : 0;
                    if (v) brighter(&rgb[j], white, (uint8_t)v);
                }
                if (!d && (age < EMBER_MS)) { // the key cools down
                    int v = ((EMBER_MS - age) * 397) >> 10;
                    int a = ((age - DARK_MS) * 700) >> 10;
                    brighter(&rgb[j], fx_mix(white, s->wheel[0], (a > 256) ? 256 : a), (uint8_t)((v * v + 255) >> 8));
                }
                if (!d || (d > reach) || (front < -8)) continue;
                int behind = front - d, far = (d * SplashEffect::fx_falloff(reach)) >> 8;
                int v = (behind >= 0) ? 255 - behind * 21 : 255 + behind * 32;
                if (v <= 0) continue;
                v = (v * (256 - far)) >> 8;
                brighter(&rgb[j], fx_mix(white, s->wheel[far], (far > 85) ? 256 : far * 3), (uint8_t)((v * v + 255) >> 8));
            }
        }
    }

    // Pong: the block crosses the keyboard in 1.2 s. It leaves top and bottom at the angle it came,
    // the sides at a new one. x, y: columns and rows as in the falling blocks, the newest first
    void start_pong(void)
    {
        memset(&pong, 0, sizeof(pong));
        pong.dx = 1;
        pong.at = (int16_t)rnd(769);
        pong.slope = (int16_t)(100 + rnd(150));
        for (int i = 0; i < 3; i++) { pong.x[i] = 0; pong.y[i] = (int8_t)((pong.at + 128) >> 8); }
    }

    void step_pong(settings)
    {
        if (++pong.wait < 4) return;
        pong.wait = 0;
        for (int i = 2; i; i--) { pong.x[i] = pong.x[i - 1]; pong.y[i] = pong.y[i - 1]; }
        int at = pong.at + pong.slope;
        if (at < 0)   { at = -at;       pong.slope = (int16_t)-pong.slope; }
        if (at > 768) { at = 1536 - at; pong.slope = (int16_t)-pong.slope; }
        pong.at = (int16_t)at;
        pong.x[0] = (int8_t)(pong.x[0] + pong.dx);
        pong.y[0] = (int8_t)((at + 128) >> 8);
        if ((pong.x[0] <= 0) || (pong.x[0] >= 15)) {
            pong.dx = (int8_t)((pong.x[0] <= 0) ? 1 : -1);
            int slope = 60 + (int)rnd(196);
            pong.slope = (int16_t)(((pong.slope < 0) != !rnd(4)) ? -slope : slope);
        }
    }

    // Snake: crawls in from the side with 2 segments, eats red keys, leaves with 12
    void start_snake(void)
    {
        memset(&snake, 0, sizeof(snake));
        bool right = rnd(2);
        snake.y[0] = snake.y[1] = (int8_t)rnd(4);
        snake.x[0] = right ? 15 : 0;
        snake.x[1] = right ? 16 : -1;
        snake.dir = right ? 2 : 0;
        snake.length = 2;
        new_food();
    }

    bool on_snake(int x, int y, int parts) const
    {
        for (int i = 0; i < parts; i++) if ((snake.x[i] == x) && (snake.y[i] == y)) return true;
        return false;
    }

    void new_food(void)
    {
        do { snake.food = (uint8_t)rnd(64); } while (on_snake(snake.food & 15, snake.food >> 4, snake.length));
    }

    // how many keys the snake could still get to from here
    static int room(const uint16_t *taken, int x, int y)
    {
        uint16_t f[4] = { 0, 0, 0, 0 };
        f[y] = (uint16_t)(1u << x);
        for (bool more = true; more; ) {
            more = false;
            for (int r = 0; r < 4; r++) {
                uint32_t n = f[r] | ((uint32_t)f[r] << 1) | (f[r] >> 1) | (r ? f[r - 1] : 0) | ((r < 3) ? f[r + 1] : 0);
                n &= 0xFFFFu & ~(uint32_t)taken[r];
                if (n != f[r]) { f[r] = (uint16_t)n; more = true; }
            }
        }
        int n = 0;
        for (int r = 0; r < 4; r++) for (uint16_t b = f[r]; b; b &= (uint16_t)(b - 1)) n++;
        return n;
    }

    void step_snake(settings)
    {
        static const int8_t dx[4] = { 1, 0, -1, 0 }, dy[4] = { 0, 1, 0, -1 };
        if (++snake.wait < 7) return;
        snake.wait = 0;
        if (snake.rest) {
            if (!--snake.rest) start_snake();
            return;
        }
        int hx = snake.x[0], hy = snake.y[0], go = -1;
        if (snake.leaving && ((hx + ((snake.exit > 0) ? 1 : -1) == snake.exit) || (hx < 0) || (hx > 15))) {
            go = (snake.exit > 0) ? 0 : 2; // straight off the edge
        } else {
            uint16_t taken[4] = { 0, 0, 0, 0 };
            for (int i = 0; i < snake.length - 1; i++) { // the last segment moves away
                if ((snake.x[i] >= 0) && (snake.x[i] < 16)) taken[snake.y[i]] |= (uint16_t)(1u << snake.x[i]);
            }
            if (snake.hunger < 70) snake.hunger++;
            bool seek = snake.leaving || ((int)rnd(100) < 30 + snake.hunger); // else it wanders
            int best = -1;
            for (int pass = 0; (pass < 2) && (go < 0); pass++) { // pass 1: shut in, so over its own body
                for (int d = 0; d < 4; d++) {
                    int x = hx + dx[d], y = hy + dy[d];
                    if ((d == ((snake.dir + 2) & 3)) || (x < 0) || (x > 15) || (y < 0) || (y > 3)) continue;
                    if (!pass && (taken[y] & (1u << x))) continue;
                    int space = pass ? 0 : room(taken, x, y);
                    int score = (space >= snake.length) ? 1000 : space * 4; // not into a dead end
                    if (seek) {
                        int far = snake.leaving ? absolute(x - snake.exit) : absolute(x - (snake.food & 15)) + absolute(y - (snake.food >> 4));
                        score += 100 - 5 * far + (int)rnd(3);
                    } else {
                        score += ((d == snake.dir) ? 40 : 0) + (int)rnd(60);
                    }
                    if (score > best) { best = score; go = d; }
                }
            }
        }
        int x = hx + dx[go], y = hy + dy[go];
        bool eats = !snake.leaving && (y * 16 + x == snake.food);
        if (eats) snake.length++;
        for (int i = snake.length - 1; i; i--) { snake.x[i] = snake.x[i - 1]; snake.y[i] = snake.y[i - 1]; }
        snake.x[0] = (int8_t)x;
        snake.y[0] = (int8_t)y;
        snake.dir = (uint8_t)go;
        if (eats) {
            snake.hunger = 0;
            if (snake.length == LONGEST) {
                snake.leaving = true;
                snake.exit = (x < 8) ? -1 : 16;
            } else {
                new_food();
            }
        }
        int tail = snake.x[snake.length - 1];
        if (snake.leaving && ((tail < 0) || (tail > 15)) && ((x < 0) || (x > 15))) snake.rest = 7;
    }

    struct fx_rgb snake_color(int led) const
    {
        static const struct fx_rgb body[3] = { { 0, 255, 0 }, { 0, 255, 255 }, { 0, 0, 255 } }, head = { 255, 220, 0 }, food = { 255, 0, 0 };
        const struct fx_rgb none = { 0, 0, 0 };
        int row, col;
        if (!block_place(led, &row, &col) || snake.rest) return none;
        for (int i = 0, c = 2; i < snake.length; i++, c = (c == 2) ? 0 : c + 1) {
            if ((snake.x[i] == col) && (snake.y[i] == row)) return i ? body[c] : head;
        }
        return (!snake.leaving && (snake.food == row * 16 + col)) ? food : none;
    }

    // The lit keyboard: a metal surface with a glint that passes every 10 s

    static bool music_ink(const struct fx_settings *s) { return s->sid && (s->sid_style == FX_SID_INK); }

    // light of a key when nothing happens; the glint runs from the top left to the bottom right
    int rest_light(int led, int middle) const
    {
        int x = fx_position[led].x, at = x + 2 * fx_position[led].y;
        int sway = ((x * 3 + glint * 2) & 0xFF) - 128; // slow, wide and flat
        sway = 32 - (absolute(sway) >> 1);
        int off = absolute(at - (glint - 40)), shine = (off < 28) ? (28 - off) * 3 : 0;
        return middle + sway + shine; // enough to change the colour, not only the brightness
    }

    static struct fx_rgb metal(const struct fx_settings *s, int light)
    {
        if (light < 0) light = 0;
        if (light > 255) light = 255;
        return fx_mix(s->metal[light >> 6], s->metal[(light >> 6) + 1], (uint32_t)((light & 63) << 2));
    }

    // Ink. A drop soaks outwards, fast at first; a key held down or a loud note makes a bigger one.
    // hue is used for notes only. voice 0xFF: from a key
    void add_drop(int led, int code, int voice, int hue, int radius)
    {
        int use = 0, oldest = -1;
        for (int i = 0; i < DROPS; i++) {
            int a = drop_of[i].active ? drop_of[i].age : 1000;
            if (a > oldest) { oldest = a; use = i; }
        }
        drop_of[use].active = true;
        drop_of[use].code = (uint8_t)code;
        drop_of[use].voice = (uint8_t)voice;
        drop_of[use].age = 0;
        drop_of[use].size = 32;
        drop_of[use].reach = (int16_t)(radius * 128);
        drop_of[use].hue = (uint16_t)hue;
        if (voice == 0xFF) { // the next colour: 5/13 of the wheel further
            next_hue = (uint16_t)(next_hue + 295);
            if (next_hue >= 768) next_hue -= 768;
            drop_of[use].hue = 0xFFFF; // taken from the settings in the next step
        }
        measure(led, drop_of[use].dist);
    }

    void step_ink(bool on, const struct fx_input *in, const struct fx_settings *s)
    {
        if (!on && !music_ink(s)) {
            memset(ink, 0, sizeof(ink));
            memset(drop_of, 0, sizeof(drop_of));
            return;
        }
        for (int j = 0; j < FX_KEYS; j++) ink[j] = (ink[j] > s->fade) ? (uint16_t)(ink[j] - s->fade) : 0;
        for (int i = 0; i < DROPS; i++) {
            if (!drop_of[i].active) continue;
            if (drop_of[i].hue == 0xFFFF) drop_of[i].hue = s->rainbow ? next_hue : s->ink_hue;
            if (drop_of[i].age < 255) drop_of[i].age++;
            int full = s->radius * 128; // a tap; up to twice that after 1.5 s
            bool grows = false;
            if (drop_of[i].voice == 0xFF) {
                grows = keys[USER].is_held(drop_of[i].code) && (drop_of[i].reach < 2 * full);
                if (grows) drop_of[i].reach = (int16_t)(drop_of[i].reach + (full >> 6) + 1);
            } else if (drop_of[i].age <= 10) { // as loud as the note gets
                int r = 48 + ((full * in->env[drop_of[i].voice]) >> 8);
                if ((r > drop_of[i].reach) || (drop_of[i].age == 1)) drop_of[i].reach = (int16_t)r;
                grows = true;
            }
            int more = (drop_of[i].reach - drop_of[i].size) >> 3;
            if (more > 0) drop_of[i].size = (int16_t)(drop_of[i].size + more);
            else if (!grows) { drop_of[i].active = false; continue; }
            for (int j = 0; j < FX_KEYS; j++) {
                int in_it = (drop_of[i].size >> 4) + 7 - drop_of[i].dist[j]; // soft over 14 eighths
                if (in_it <= 0) continue;
                uint32_t w = (in_it >= 14) ? 65535u : (uint32_t)in_it * 4681u;
                if (ink[j] < 1024) {
                    ink_hue[j] = drop_of[i].hue;
                } else { // where drops meet, the colour moves over, the short way round the wheel
                    int d = (int)drop_of[i].hue - (int)ink_hue[j];
                    if (d > 384) d -= 768;
                    if (d < -384) d += 768;
                    int h = ink_hue[j] + toward0(d * (int)(w >> 8), 11);
                    ink_hue[j] = (uint16_t)((h < 0) ? h + 768 : (h >= 768) ? h - 768 : h);
                }
                if (w > ink[j]) { // soaks in, does not jump
                    uint32_t n = ink[j] + ((w - ink[j]) >> 1);
                    ink[j] = (uint16_t)n;
                }
            }
        }
    }

    // Colour Wave: every key a ring passes moves on by a twelfth of the wheel, for good
    void add_ring(int led, int radius)
    {
        int use = 0, oldest = -1;
        for (int i = 0; i < RINGS; i++) {
            int a = ring[i].active ? ring[i].age : 1000;
            if (a > oldest) { oldest = a; use = i; }
        }
        ring[use].active = true;
        ring[use].age = 0;
        ring[use].reach = (uint8_t)(radius * 8);
        measure(led, ring[use].dist);
    }

    static int ring_front(int age) { return ((age * STEP_MS * FX_WAVE_SPEED) >> 10); }

    void step_wave(bool on, input, settings)
    {
        if (!on) {
            memset(ring, 0, sizeof(ring));
            memset(turn, 0, sizeof(turn));
            memset(turn_to, 0, sizeof(turn_to));
            return;
        }
        for (int i = 0; i < RINGS; i++) {
            if (!ring[i].active) continue;
            int was = ring[i].age ? ring_front(ring[i].age) : -1, now = ring_front(++ring[i].age);
            for (int j = 0; j < FX_KEYS; j++) {
                int d = ring[i].dist[j];
                if ((d > was) && (d <= now) && (d <= ring[i].reach)) turn_to[j] = (uint16_t)(turn_to[j] + 64);
            }
            if (now > ring[i].reach + 16) ring[i].active = false;
        }
        for (int j = 0; j < FX_KEYS; j++) {
            int d = turn_to[j] - turn[j];
            if (d) turn[j] = (uint16_t)(turn[j] + ((d + 5) / 6)); // over in about 0.3 s
            if ((turn[j] >= 768) && (turn_to[j] >= 768)) { turn[j] -= 768; turn_to[j] -= 768; }
        }
    }

    // Squeeze: a sponge full of colour. The key squashes it and is left pale; the colour flows slowly
    // into the keys around it and stands there while the key is held. Let go, it soaks back in.
    void press_dent(int code, settings)
    {
        int led = fx_code_led[code];
        int use = 0, least = 1 << 20;
        for (int i = 0; i < DROPS; i++) { // the one this key left, or the flattest
            int a = !dent[i].deep ? -1 : dent[i].deep;
            if (dent[i].deep && (dent[i].code == code)) a = -2;
            if (a < least) { least = a; use = i; }
        }
        if (least != -2) {
            dent[use].deep = dent[use].wide = 1;
            measure(led, dent[use].dist);
        }
        dent[use].code = (uint8_t)code;
        dent[use].least = 22; // a tap pushes for 0.45 s
    }

    void step_squeeze(bool on, input, const struct fx_settings *s)
    {
        if (!on) { memset(dent, 0, sizeof(dent)); return; }
        for (int i = 0; i < DROPS; i++) {
            if (!dent[i].deep) continue;
            bool down = dent[i].least || keys[USER].is_held(dent[i].code);
            if (dent[i].least) dent[i].least--;
            int reach = s->radius * 128 + 64, deep = dent[i].deep, wide = dent[i].wide;
            if (down) {
                deep += (4096 - deep + 7) >> 3;    // sinks within 0.3 s
                wide += (reach - wide) / 22;       // half of the way in 0.3 s, then slower and slower
            } else {
                deep -= (deep >> 6) + 14;          // closes within 2.5 s
                wide -= (wide >> 7) + 2;
            }
            dent[i].deep = (int16_t)((deep < 0) ? 0 : deep);
            dent[i].wide = (int16_t)((wide < 1) ? 1 : wide);
        }
    }

    // How far the surface is moved at each LED: down to -256 in the dent, up to 200 on a ridge
    void syrup(int16_t *f) const
    {
        memset(f, 0, FX_KEYS * sizeof(f[0]));
        for (int i = 0; i < DROPS; i++) {
            int deep = dent[i].deep >> 4, r = dent[i].wide >> 4;
            if (!deep) continue;
            int hole = 9 + (r >> 1), edge = 10 + (r >> 2), per_hole = 65536 / hole, per_edge = 65536 / edge;
            for (int j = 0; j < FX_KEYS; j++) {
                int d = dent[i].dist[j], v = 0;
                if (d < hole) { int q = ((hole - d) * per_hole) >> 8; v -= (q * q) >> 8; }
                int off = absolute(d - r - 4);
                if (off < edge) { int q = 256 - ((off * per_edge) >> 8); v += (q * (512 - q) * 200) >> 16; }
                v = f[j] + ((v * deep) >> 8);
                f[j] = (int16_t)((v < -256) ? -256 : (v > 256) ? 256 : v);
            }
        }
    }

    void draw_surface(struct fx_rgb *rgb, const struct fx_settings *s)
    {
        static int16_t f[FX_KEYS];
        bool squeeze = (s->key_effect == FX_KEY_SQUEEZE);
        if (squeeze) syrup(f);
        for (int j = 0; j < FX_KEYS; j++) {
            int light = rest_light(j, 120);
            if (squeeze) light += (f[j] < 0) ? f[j] >> 2 : f[j] >> 3;
            for (int i = 0; i < RINGS; i++) { // the crest of a ring shines
                if (!ring[i].active || (ring[i].dist[j] > ring[i].reach)) continue;
                int off = absolute(ring_front(ring[i].age) - ring[i].dist[j]);
                if (off < 10) light += (10 - off) * 9;
            }
            for (int i = 0; i < DROPS; i++) { // and so does the wet edge of a drop
                if (!drop_of[i].active) continue;
                int off = absolute((drop_of[i].size >> 4) - drop_of[i].dist[j]);
                if (off < 8) light += (8 - off) * 7;
            }
            if (light > 255) light = 255;
            if (light < 0) light = 0;
            struct fx_rgb c = metal(s, light);
            if (squeeze && (f[j] > 0)) { // soaked: the hue moves on, up to a third of the wheel
                int h = s->hue + f[j], a = f[j] * 5;
                if (h >= 768) h -= 768;
                c = fx_mix(c, fx_metal(h, light), (a > 256) ? 256u : (uint32_t)a);
            } else if (squeeze && (f[j] < 0)) { // squeezed dry: most of the colour is gone
                int grey = (c.r + 2 * c.g + c.b) >> 2;
                struct fx_rgb pale = { (uint8_t)grey, (uint8_t)grey, (uint8_t)grey };
                c = fx_mix(c, pale, (uint32_t)((-f[j] * 7) >> 3));
            }
            if (turn[j]) {
                int h = s->hue + turn[j], from = (turn[j] < 384) ? turn[j] : 768 - turn[j];
                while (h >= 768) h -= 768;
                c = fx_mix(c, fx_metal(h, light), (from >= 64) ? 256u : (uint32_t)(from * 4));
            }
            if (ink[j]) { // thin ink has a hue between its own and the surface's, or it would look grey
                int w = ink[j] >> 7, d = (int)ink_hue[j] - (int)s->hue; // w: 0 to 511
                if (d > 384) d -= 768;
                if (d < -384) d += 768;
                int h = s->hue + ((d * ((w > 384) ? 384 : w)) / 384);
                h = (h < 0) ? h + 768 : (h >= 768) ? h - 768 : h;
                c = fx_mix(c, fx_metal(h, (light > 225) ? 255 : light + 30), (w > 127) ? 256u : (uint32_t)(w * 2));
            }
            rgb[j] = c;
        }
    }

    // The music. A second SID counts once it plays something else than the first; both at one
    // address play the same.
    void step_music(const struct fx_input *in, const struct fx_settings *s, uint8_t notes)
    {
        if (!s->sid || (s->sid_style == FX_SID_SPLASHES)) {
            memset(light, 0, sizeof(light));
            split = music_on = 0;
            both = music = apart = 0;
            return;
        }
        bool differ = false;
        for (int v = 0; v < 6; v++) {
            int e = in->env[v];
            if (e != light[v].last) { light[v].last = (uint8_t)e; light[v].still = 0; }
            else if (light[v].still < 250) light[v].still++;
            if (light[v].still >= 250) e = 0; // a note left on for 5 s is not music
            if ((v < 3) && (e > 10)) music = 100;
            if ((v >= 3) && (e > 10) && (absolute(e - in->env[v - 3]) > 24)) differ = true;
            int l = light[v].level;
            l = (e > l) ? l + ((e - l + 1) >> 1) : (l - 5 > e) ? l - 5 : e;
            light[v].level = (uint8_t)l;
            light[v].kick = less(light[v].kick, 9);
        }
        if (differ) { if (apart < 20) apart++; } else if (apart) apart--;
        if (apart >= 10) both = 250;
        if (both) { both--; music = 100; }
        if (music) music--;
        split = (uint16_t)(both ? ((split < 252) ? split + 4 : 256) : less16(split, 4));
        music_on = (uint16_t)(music ? ((music_on < 248) ? music_on + 8 : 256) : less16(music_on, 8));
        for (int v = 0; v < 6; v++) {
            if ((v >= 3) && !both) { notes &= (uint8_t)~(1 << v); }
            // each voice has its part of the keyboard: a third, or with two SIDs a sixth
            int third = 23 + 46 * ((v < 3) ? v : v - 3), sixth = 12 + 23 * v;
            int home = (third * (256 - (int)split) + sixth * (int)split) >> 8, wide = 20 - (split >> 5);
            bool note_now = (notes >> v) & 1;
            if (s->sid_style == FX_SID_INK) {
                if (!note_now) continue;
                int led, x;
                do { led = rnd(FX_KEYS); x = fx_position[led].x; } while (absolute(x - home) > wide + 6);
                add_drop((led < 5) ? 0 : led, 0, v, s->sid_hue[v], s->radius);
                continue;
            }
            // a light moves on with every note, and by itself every 2 s
            if (note_now) light[v].kick = 255;
            if (++light[v].rest > 100) note_now = true;
            if (note_now || (absolute((light[v].to_x >> 4) - home) > wide + 1)) {
                light[v].rest = 0;
                light[v].to_x = (int16_t)((home - wide + (int)rnd(2 * wide + 1)) * 16);
                light[v].to_y = (int16_t)(rnd(29) * 16);
                if (!light[v].x) { light[v].x = light[v].to_x; light[v].y = light[v].to_y; }
            }
            light[v].x = (int16_t)(light[v].x + ((light[v].to_x - light[v].x) >> 4));
            light[v].y = (int16_t)(light[v].y + ((light[v].to_y - light[v].y) >> 4));
        }
    }

    static int less16(int v, int by) { return (v > by) ? v - by : 0; }

    // Stage Lights: a soft pool of light per voice, wider and brighter the louder it is. Where they
    // overlap, their colours add up.
    void draw_lights(struct fx_rgb *rgb, const struct fx_settings *s) const
    {
        for (int v = 0; v < 6; v++) {
            int l = light[v].level;
            if (v >= 3) l = (l * split) >> 8;
            if (l < 3) continue;
            int wide = 17 + (l >> 4) + (light[v].kick >> 5) + ((256 - split) >> 5), per = 65536 / (wide * wide);
            int bright = ((l * 190) >> 8) + ((light[v].kick * l) >> 10);
            for (int j = 0; j < FX_KEYS; j++) {
                int dx = fx_position[j].x - (light[v].x >> 4), dy = fx_position[j].y - (light[v].y >> 4), d2 = dx * dx + dy * dy;
                if (d2 >= wide * wide) continue;
                int a = 256 - ((d2 * per) >> 8);
                a = (((a * a) >> 8) * bright) >> 8;
                int r = rgb[j].r + ((s->voice[v].r * a) >> 8), g = rgb[j].g + ((s->voice[v].g * a) >> 8), b = rgb[j].b + ((s->voice[v].b * a) >> 8);
                rgb[j].r = (uint8_t)((r > 255) ? 255 : r);
                rgb[j].g = (uint8_t)((g > 255) ? 255 : g);
                rgb[j].b = (uint8_t)((b > 255) ? 255 : b);
            }
        }
    }

    // A piece moves one key to the left every 100 ms
    void step_blocks(settings)
    {
        if (++tetris.wait < 5) return;
        tetris.wait = 0;
        if (tetris.piece < 16) {
            if (tetris.off) tetris.off--;
            else new_piece(tetris.piece + 1);
        } else if (++tetris.end >= FULL_STEPS + 16) { // all of them have left
            tetris.layout = (uint8_t)((tetris.layout + 2 + rnd(2 * LAYOUTS - 2)) % (2 * LAYOUTS));
            new_piece(0);
        }
    }

    enum { FULL_STEPS = 6, LAYOUTS = sizeof(fx_layouts) / sizeof(fx_layouts[0]) };

    // The row and column of a key in the game. DEL and F1 share the last place of the top row.
    static bool block_place(int led, int *row, int *col)
    {
        if (led < 5) return false; // not the space bar
        if (led < 21)      { *row = 3; *col = led - 5; }
        else if (led < 37) { *row = 2; *col = 36 - led; }
        else if (led < 53) { *row = 1; *col = led - 37; }
        else               { *row = 0; *col = (led == 53) ? 15 : 69 - led; }
        return true;
    }

    // each layout also upside down
    int block_at(int row, int col) const
    {
        uint64_t r = fx_layouts[tetris.layout >> 1].row[(tetris.layout & 1) ? 3 - row : row];
        return (int)(((col < 8) ? (uint32_t)(r >> 32) >> (28 - 4 * col) : (uint32_t)r >> (60 - 4 * col)) & 15);
    }

    void new_piece(int n)
    {
        tetris.piece = (uint8_t)n;
        tetris.wait = tetris.end = 0;
        int left = 16;
        for (int y = 0; y < 4; y++) for (int x = 0; x < 16; x++) if ((x < left) && (block_at(y, x) == n)) left = x;
        tetris.off = (uint8_t)(16 - left); // begins just off the right edge
    }

    struct fx_rgb block_color(int led) const
    {
        static const struct fx_rgb t[7] = { { 0, 220, 255 }, { 255, 200, 0 }, { 170, 0, 255 }, { 0, 255, 0 }, { 255, 0, 0 }, { 0, 30, 255 }, { 255, 90, 0 } };
        const struct fx_rgb none = { 0, 0, 0 };
        int row, col;
        if (!block_place(led, &row, &col)) return none;
        if (tetris.piece == 16) { // all rows full: they brighten within 0.3 s, then slide off to the left
            if (tetris.end > FULL_STEPS) col += tetris.end - FULL_STEPS;
            if (col > 15) return none;
            struct fx_rgb c = t[fx_layouts[tetris.layout >> 1].kind[block_at(row, col)] - '0'];
            return fx_mix(none, c, (tetris.end >= 3) ? 256 : 150 + tetris.end * 35);
        }
        int here = block_at(row, col), from = col - tetris.off;
        const char *kind = fx_layouts[tetris.layout >> 1].kind;
        if ((tetris.piece < 16) && (from >= 0) && (block_at(row, from) == tetris.piece)) return t[kind[tetris.piece] - '0'];
        if (here >= tetris.piece) return none;
        return fx_mix(none, t[kind[here] - '0'], 150); // landed pieces are dimmer
    }

    void start_show(uint8_t kind)
    {
        show_kind = kind;
        show = 0;
        keys[SHOW].clear();
        memset(phos[SHOW], 0, sizeof(phos[SHOW]));
        memset(bolt[SHOW], 0, sizeof(bolt[SHOW]));
        memset(flash[SHOW], 0, sizeof(flash[SHOW]));
        calm(SHOW);
        last_led[SHOW] = -1;
        next_press = 600;
        burst = 0;
        cyan.clear();
        for (int x = 0; x < FW; x++) { fuel[x] = 0; aim[x] = (uint8_t)((x & 1) ? 220 : 90); }
        if (kind == FX_IDLE_BLOCKS) tetris.layout = (uint8_t)rnd(2 * LAYOUTS); // not in the table: before the drops take their random numbers
        new_piece(0);
        for (int x = 0; x < FW; x++) new_drop(x);
        if (show_row(kind).start) (this->*show_row(kind).start)();
        memset(fire, 0, sizeof(fire));
        memset(flame, 0, sizeof(flame));
    }

    void step_matrix(settings)
    {
        for (int x = 0; x < FW; x++) {
            drop[x].y += drop[x].v;
            if (drop[x].y > 256 * 60) new_drop(x);
        }
    }

    struct fx_rgb matrix_color(int led) const
    {
        struct fx_rgb c = { 0, 0, 0 };
        int x = fx_position[led].x, y = fx_position[led].y;
        int col = (x + 4) >> 3, behind = (drop[(col < FW) ? col : FW - 1].y >> 8) - y;
        int v = (behind < 0) ? 255 + behind * 32 : 255 - behind * 10;
        if (v > 0) {
            v = (v * v) >> 8;
            c.g = (uint8_t)v;
            if ((behind > -5) && (behind < 5)) { c.r = (uint8_t)(v >> 2); c.b = (uint8_t)(v >> 4); } // a paler green head; more blue looks cyan
        }
        return c;
    }

    struct fx_rgb fire_color(int led) const { return fx_heat(flame[fx_position[led].y >> 3][fx_position[led].x >> 3]); }

    struct fx_rgb pong_color(int led) const
    {
        static const uint8_t trail[3] = { 255, 60, 20 };
        struct fx_rgb c = { 0, 0, 0 };
        int row, col;
        if (!block_place(led, &row, &col)) return c;
        for (int i = 0; i < 3; i++) {
            if ((pong.x[i] != col) || (pong.y[i] != row)) continue;
            c.r = c.g = c.b = trail[i];
            break;
        }
        return c;
    }

    // -> a note began
    bool hear(int v, uint8_t env, uint32_t ms)
    {
        if (note[v].since < 10000) note[v].since += ms;
        if (note[v].armed) {
            if (env < note[v].low) note[v].low = env;
            if ((env >= note[v].low + 24) && (note[v].since >= 60)) {
                note[v].armed = false;
                note[v].peak = env;
                note[v].since = 0;
                return true;
            }
        } else {
            if (env > note[v].peak) note[v].peak = env;
            if (env + 16 < note[v].peak) {
                note[v].armed = true;
                note[v].low = env;
            }
        }
        return false;
    }

    void step_head(int d, const struct fx_input *in, const struct fx_settings *s)
    {
        uint8_t *trail = head[d].trail;
        for (int i = 0; i < FX_KEYS; i++) trail[i] = less(trail[i], s->sharp ? 255 : (trail[i] >> 4) + 3);
        if (!in->drive[d].on || !(s->tracker & (1 << d))) {
            head[d].seen = false;
            return;
        }
        // the disk's tracks spread over the 16 keys from <- to DEL, in 1/256 of an eighth
        int32_t to = in->drive[d].pos * ((in->drive[d].type == FX_HEAD_1581) ? 389 : 452);
        if (to > 120 * 256) to = 120 * 256;
        if (!head[d].seen || s->sharp) {
            head[d].pos = to;
        } else {
            head[d].pos += toward0((to - head[d].pos) * 5, 4);
            if (absolute(to - head[d].pos) < 64) head[d].pos = to;
        }
        head[d].seen = true;
        int row = ((in->drive[d].type != FX_HEAD_1541) && in->drive[d].side) ? 8 : 0;
        int best = 0, least = 1 << 30;
        for (int i = 37; i < FX_KEYS; i++) {
            if ((fx_position[i].y != row) || (fx_position[i].x > 120)) continue;
            int dist = absolute(fx_position[i].x * 256 - head[d].pos);
            if (dist < least) { least = dist; best = i; }
            int v = 510 - (dist >> 2); // the nearest key is always full, and dark one key away
            if (s->sharp || (v <= 0)) continue;
            v = (v >= 255) ? 255 : (v * v + 255) >> 8;
            if (v > trail[i]) trail[i] = (uint8_t)v;
        }
        if (s->sharp) trail[best] = 255;
    }

    static void brighter(struct fx_rgb *c, struct fx_rgb o, uint8_t level)
    {
        uint32_t l = level ? level + 1 : 0;
        uint8_t r = (uint8_t)((o.r * l) >> 8), g = (uint8_t)((o.g * l) >> 8), b = (uint8_t)((o.b * l) >> 8);
        if (r > c->r) c->r = r;
        if (g > c->g) c->g = g;
        if (b > c->b) c->b = b;
    }

public:
    KeyEffects() : halo_radius(0), seed(0x2545F491) { clear(); }

    void clear(void)
    {
        for (int l = 0; l < 2; l++) { keys[l].clear(); calm(l); damp[l] = 0; last_led[l] = -1; }
        for (int v = 0; v < 3; v++) voice[v].clear();
        memset(note, 0, sizeof(note));
        for (int v = 0; v < 6; v++) note[v].armed = true;
        memset(flash, 0, sizeof(flash));
        memset(&tetris, 0, sizeof(tetris));
        memset(nova, 0, sizeof(nova));
        memset(&pong, 0, sizeof(pong));
        memset(&snake, 0, sizeof(snake));
        glint = 0;
        memset(drop_of, 0, sizeof(drop_of));
        memset(ink, 0, sizeof(ink));
        memset(ink_hue, 0, sizeof(ink_hue));
        next_hue = 0;
        memset(ring, 0, sizeof(ring));
        memset(turn, 0, sizeof(turn));
        memset(turn_to, 0, sizeof(turn_to));
        memset(dent, 0, sizeof(dent));
        heard = 0;
        memset(light, 0, sizeof(light));
        split = music_on = 0;
        both = music = apart = 0;
        memset(fly_color, 0, sizeof(fly_color));
        cyan.clear();
        memset(bolt, 0, sizeof(bolt));
        memset(phos, 0, sizeof(phos));
        memset(fire, 0, sizeof(fire));
        memset(flame, 0, sizeof(flame));
        memset(head, 0, sizeof(head));
        wiping = false;
        burst = 0;
        next_press = 0;
        typing = show = wipe = acc = 0;
        fire_wait = show_kind = wipe_led = 0;
        quiet = 0;
    }

    void key(uint8_t code, const struct fx_settings *s)
    {
        const struct effect &chosen = effect_row(s->key_effect);
        keys[USER].key(code, s->radius, false);
        if (code >= sizeof(fx_code_led)) return; // released or unknown
        int led = fx_code_led[code];
        quiet = 0;
        if (show && !wiping && (show_kind != chosen.show)) { // a show chosen as key effect stays
            wiping = true;
            wipe = 0;
            wipe_led = (uint8_t)led;
        }
        if (chosen.press) (this->*chosen.press)(code, s);
        last_led[USER] = led;
        typing = (typing > 65535 - 3600) ? 65535 : typing + 3600;
    }

    void advance(uint32_t ms, const struct fx_input *in, const struct fx_settings *s)
    {
        if (ms > 200) ms = 200;
        keys[USER].advance(ms);
        if (show) {
            keys[SHOW].advance(ms);
            cyan.advance(ms);
        }
        bool busy = keys[USER].any_held();
        for (int v = 0; v < 6; v++) {
            if (v < 3) voice[v].advance(ms);
            if (!s->sid || !hear(v, in->env[v], ms)) continue;
            heard |= (uint8_t)(1 << v);
            if ((v >= 3) || (s->sid_style != FX_SID_SPLASHES)) { busy |= (s->sid_style != FX_SID_SPLASHES); continue; }
            busy = true;
            int led; // each voice has its third of the keyboard
            do { led = rnd(FX_KEYS); } while ((fx_position[led].x < v * 46) || (fx_position[led].x >= v * 46 + 46));
            voice[v].launch(led ? led : 1, s->radius);
        }
        for (int d = 0; d < 2; d++) if (in->drive[d].on && (s->tracker & (1 << d))) busy = true;
        for (int i = 0; i < BOLTS; i++) {
            for (int l = 0; l < 2; l++) {
                if (bolt[l][i].active && ((bolt[l][i].age += ms) > 650)) bolt[l][i].active = false;
            }
        }
        quiet = busy ? 0 : (quiet < 0x7FFFFFFF) ? quiet + ms : quiet;
        if (wiping) {
            wipe += ms;
            if (wipe > 900) { wiping = false; show = 0; }
        }
        step_nova(ms, s); // not in the table: it counts in ms, not in steps of 20 ms
        for (acc += ms; acc >= STEP_MS; acc -= STEP_MS) {
            for (int i = 0; i < FX_KEYS; i++) {
                for (int l = 0; l < 2; l++) flash[l][i] = less(flash[l][i], 28);
            }
            typing -= (typing >> 6); // half gone in 0.9 s
            step_music(in, s, heard);
            heard = 0;
            for (int i = 0; i < FX_KEY_EFFECTS; i++) {
                const struct effect &e = effect_row(i);
                if (e.step) (this->*e.step)(i == s->key_effect, in, s);
            }
            if (++glint >= GLINT) glint = 0;
            int kind = (s->idle_show && (quiet >= s->idle_ms)) ? (int)s->idle_show : (int)effect_row(s->key_effect).show;
            bool wanted = kind && !wiping;
            if (wanted && !show) start_show((uint8_t)kind);
            if (wanted && (show_kind == kind)) { show = (show > 250) ? 256 : show + 5; }
            else if (show && !wiping) { show = (show > 10) ? show - 10 : 0; }
            if (show && show_row(show_kind).step) (this->*show_row(show_kind).step)(s);
            // Not in the tables: Typing Speed and the Fire show share one set of flames, and the show goes first
            bool burning = show && (show_kind == FX_IDLE_FIRE);
            if (burning) step_flames();
            else if (s->key_effect == FX_KEY_SPEED) step_fire(typing > 36000);
            for (int d = 0; d < 2; d++) step_head(d, in, s);
        }
    }

private:
    static uint8_t *levels(void) { static uint8_t t[FX_KEYS]; return t; }
    static uint8_t *outs(void)   { static uint8_t t[FX_KEYS]; return t; }

    // The storm has its own colours, pale blue to violet; the keys use the settings
    static struct fx_rgb place_color(int layer, int out, const struct fx_settings *s)
    {
        const struct fx_rgb near = { 120, 170, 255 }, far = { 70, 40, 255 };
        return (layer == SHOW) ? fx_mix(near, far, out + (out >> 1)) : s->wheel[out];
    }

    // Raindrops: blue ones and cyan ones, bright cyan where they meet
    void draw_rain(struct fx_rgb *rgb, settings)
    {
        static struct fx_crest crest[FX_KEYS];
        const struct fx_rgb color[2] = { { 0, 20, 255 }, { 0, 170, 255 } }, meet = { 0, 255, 255 };
        uint8_t *level = levels(), *out = outs();
        memset(crest, 0, sizeof(crest));
        for (int n = 0; n < 2; n++) {
            (n ? cyan : keys[SHOW]).render(level, out, crest);
            for (int i = 0; i < FX_KEYS; i++) brighter(&rgb[i], color[n], level[i]);
        }
        draw_flash(SHOW, rgb, crest, meet);
    }

    // The effects draw brighter light over what is there
    void draw_places(int layer, struct fx_rgb *rgb, const uint8_t *level, const uint8_t *out, settings s)
    {
        for (int i = 0; i < FX_KEYS; i++) brighter(&rgb[i], place_color(layer, out[i], s), level[i]);
    }

    void draw_splash(struct fx_rgb *rgb, settings s)
    {
        uint8_t *level = levels(), *out = outs();
        keys[USER].render(level, out);
        draw_places(USER, rgb, level, out, s);
    }

    void draw_water(struct fx_rgb *rgb, settings s)
    {
        uint8_t *level = levels(), *out = outs();
        keys[USER].render(level, out);
        for (int i = 0; i < FX_KEYS; i++) {
            int v = water[USER][fx_position[i].y >> 2][fx_position[i].x >> 2] / 6;
            if (v > 255) v = 255;
            if (v <= level[i]) continue;
            level[i] = (uint8_t)v;
            out[i] = (uint8_t)(((255 - v) * 170) >> 8);
        }
        draw_places(USER, rgb, level, out, s);
    }

    // Typing Speed: blue waves turn orange, all of them as one
    void draw_speed(struct fx_rgb *rgb, settings)
    {
        const struct fx_rgb calm = { 0, 50, 255 }, quick = { 255, 70, 0 };
        uint8_t *level = levels(), *out = outs();
        int t = typing >> 7; // 0 to 511
        struct fx_rgb speed_color = fx_mix(calm, quick, (t > 256) ? 256 : t);
        keys[USER].render(level, out);
        for (int i = 0; i < FX_KEYS; i++) brighter(&rgb[i], speed_color, level[i]);
    }

    void draw_bolts(int layer, struct fx_rgb *rgb, settings s)
    {
        const struct fx_rgb white = { 255, 255, 255 };
        uint8_t *level = levels(), *out = outs();
        keys[layer].render(level, out);
        draw_places(layer, rgb, level, out, s);
        for (int b = 0; b < BOLTS; b++) {
            if (!bolt[layer][b].active) continue;
            int t = bolt[layer][b].age, v;
            bool strike_on = (t < 50) || ((t >= 90) && (t < 150)); // it strikes twice, then glows
            if (strike_on)    v = 255;
            else if (t < 90)  v = 90;
            else { v = (650 - t) >> 1; v = (v * v) >> 8; }
            for (int i = 0; i < FX_KEYS; i++) {
                if (!bolt[layer][b].level[i]) continue;
                struct fx_rgb c = place_color(layer, bolt[layer][b].out[i], s);
                brighter(&rgb[i], strike_on ? fx_mix(c, white, 190) : c, (uint8_t)((v * bolt[layer][b].level[i]) >> 8));
            }
        }
    }

    void draw_lightning(struct fx_rgb *rgb, settings s) { draw_bolts(USER, rgb, s); }
    void draw_storm(struct fx_rgb *rgb, settings s)     { draw_bolts(SHOW, rgb, s); }
    void draw_glow(struct fx_rgb *rgb, settings s)      { draw_phosphor(USER, rgb, s); }
    void draw_flies(struct fx_rgb *rgb, settings s)     { draw_phosphor(SHOW, rgb, s); }

    // How much of a lit key effect and of a show is left while music plays, up to 256
    uint32_t dimmed(settings s) const
    {
        if (!s->sid) return 256;
        return (s->sid_style == FX_SID_LIGHTS) ? 256u - ((music_on * 3u) >> 2) : (s->sid_style == FX_SID_INK) ? 256u - music_on : 256;
    }

    void under_surface(struct fx_rgb *rgb, settings s)
    {
        const struct fx_rgb dark = { 0, 0, 0 };
        draw_surface(rgb, s);
        if (music_ink(s)) return; // the music's ink is on this surface too
        uint32_t dim = dimmed(s);
        for (int i = 0; i < FX_KEYS; i++) rgb[i] = fx_mix(dark, rgb[i], dim);
    }

    void under_flames(struct fx_rgb *rgb, settings)
    {
        for (int i = 0; i < FX_KEYS; i++) brighter(&rgb[i], fire_color(i), 255);
    }

    // a flash where waves meet
    void draw_flash(int layer, struct fx_rgb *rgb, const struct fx_crest *crest, struct fx_rgb color)
    {
        for (int i = 0; i < FX_KEYS; i++) {
            int f = crest[i].second * 2;
            if (f > 255) f = 255;
            if (f > flash[layer][i]) flash[layer][i] = (uint8_t)f;
            rgb[i] = fx_mix(rgb[i], color, flash[layer][i] ? flash[layer][i] + 1 : 0);
        }
    }

public:
    // scale: brightness of everything but the drive heads, which are always full; 256 = as is
    void render(struct fx_rgb *rgb, const struct fx_settings *s, uint32_t scale = 256)
    {
        static struct fx_rgb scene[FX_KEYS]; // of an idle show that draws one
        const struct fx_rgb dark = { 0, 0, 0 };
        const struct effect &chosen = effect_row(s->key_effect);
        const struct idle_show &idle = show_row(show ? show_kind : (int)FX_IDLE_OFF);
        uint8_t *level = levels(), *out = outs();
        if (idle.draw) {
            memset(scene, 0, sizeof(scene));
            (this->*idle.draw)(scene, s);
        }

        // The lit keyboard is below everything. A show makes way for music, a lit key effect dims under Stage Lights.
        memset(rgb, 0, FX_KEYS * sizeof(rgb[0]));
        // Not in the table: Music Ink is a style of the SID notes and brings its surface to any key effect, while music plays
        if (music_ink(s) && music_on && (chosen.under != &KeyEffects::under_surface)) {
            draw_surface(rgb, s);
            for (int i = 0; i < FX_KEYS; i++) rgb[i] = fx_mix(dark, rgb[i], music_on);
        }
        if (chosen.under) (this->*chosen.under)(rgb, s);
        uint32_t dim = dimmed(s);
        for (int i = 0; show && (i < FX_KEYS); i++) {
            if (wiping && (fx_distance(wipe_led, i) <= (wipe * 200) >> 10)) continue;
            rgb[i] = fx_mix(rgb[i], idle.draw ? scene[i] : idle.color ? (this->*idle.color)(i) : dark, (show * dim) >> 8);
        }
        if (chosen.draw) (this->*chosen.draw)(rgb, s);

        for (int v = 0; v < 3; v++) {
            if (!s->sid && voice[v].idle()) continue;
            voice[v].render(level, out);
            for (int i = 0; i < FX_KEYS; i++) brighter(&rgb[i], s->voice[v], level[i]);
        }
        if (s->sid && (s->sid_style == FX_SID_LIGHTS)) draw_lights(rgb, s);
        for (int i = 0; i < FX_KEYS; i++) {
            rgb[i].r = (uint8_t)((rgb[i].r * scale) >> 8);
            rgb[i].g = (uint8_t)((rgb[i].g * scale) >> 8);
            rgb[i].b = (uint8_t)((rgb[i].b * scale) >> 8);
            for (int d = 0; d < 2; d++) { // the head is seen above everything
                if (head[d].trail[i]) rgb[i] = fx_mix(rgb[i], s->head[d], head[d].trail[i] + 1);
            }
        }
    }

    // whether a drive head shows
    bool head_lit(void) const
    {
        for (int d = 0; d < 2; d++) for (int i = 0; i < FX_KEYS; i++) if (head[d].trail[i]) return true;
        return false;
    }

    // for the menu
    static const char *effect_name(int n) { return effect_row(n).name; }
    static const char *show_name(int n)   { return show_row(n).name; }

    // for the tests
    bool showing(void) const { return show != 0; }
};

#endif
