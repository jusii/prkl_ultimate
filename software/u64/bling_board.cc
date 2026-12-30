/*
 * bling_board.cc
 *
 *  Created on: Jul 26, 2025
 *      Author: gideon
 *
 * This is basically a copy of led_strip.h/.cc, but with some different mappings and functions.
 */

#include "bling_board.h"
#include "product.h"
#include "init_function.h"
#include "FreeRTOS.h"
#include "FreeRTOSConfig.h"
#include "task.h"
#include "itu.h"
#include "u64.h"
#include "u64_config.h"
#include "c1541.h"
#include <stdio.h>
#include <math.h>
#include <stdint.h>

#define SID_TIMEOUT_VALUE 600

// globally static
BlingBoard *blingy = NULL;
static void init(void *_a, void *_b)
{
    // Only a Commodore board can have the light board
    if (isCommodoreBoard()) {
        blingy = new BlingBoard();
    }
}
InitFunction bling_init_func("Bling Board", init, NULL, NULL, 62);

extern const char *fixed_colors[];
extern const char *color_tints[];

static const char *modes[] = {"Off", "Fixed Color", "SID Music", "Rainbow", "Rainbow Sparkle", "Default", "Programmatic", "Splash" };
static const char *patterns[] = { "Single Color", "Left to Right", "Right to Left", "Outward", "Circular"  };
static const char *sidsel[] = { "UltiSID1-A", "UltiSID1-B", "UltiSID1-C", "UltiSID1-D",
                                "UltiSID2-A", "UltiSID2-B", "UltiSID2-C", "UltiSID2-D" };

static const char *splash_colors[] = { "Single", "Rainbow" };
static const char *fx_keys[] = { "Splash (R)", "Supernova (R)", "Water (R)", "Lightning (R)", "Phosphor (R)", "Typing Speed (R)",
                                 "Ink (R)", "Color Wave (R)", "Squeeze (R)",
                                 "Matrix Rain", "Falling Blocks", "Fireflies", "Pong", "Snake", "Off" }; // (R): responds to the keys
static const char *fx_sids[] = { "Off", "RGB", "Neon", "Fire", "Ice", "Main Color" };
static const char *fx_sid_styles[] = { "Splashes", "Stage Lights", "Music Ink" };
static const char *fx_surfaces[] = { "Main Color", "Gold", "Copper", "Steel", "Titanium", "Oil Slick" };
static const char *fx_glows[] = { "Main Color", "Thermal", "Plasma", "Spectrum", "Radar" };
static const char *fx_persists[] = { "1/2 Second", "1 Second", "2 Seconds", "4 Seconds", "8 Seconds" };
static const char *fx_styles[] = { "Smooth", "Sharp" };
static const char *fx_idles[] = { "Off", "Matrix Rain", "Fire", "Snake", "Falling Blocks", "Lightning Storm",
                                  "Raindrops", "Pong", "Fireflies" };
static const char *fx_idle_times[] = { "10 Seconds", "30 Seconds", "1 Minute", "2 Minutes", "5 Minutes", "10 Minutes" };
static const char *pwl_blinks[] = { "Off", "Drive A", "Drive B", "Drive A + B" };
// the firmware's colours and one more
static const char *pwl_blink_colors[] = { "Red", "Scarlet", "Orange", "Amber", "Yellow", "Lemon-Lime", "Chartreuse",
                                          "Lime", "Green", "Jade", "Spring Green", "Aquamarine", "Cyan", "Deep Sky Blue",
                                          "Azure", "Royal Blue", "Blue", "Indigo", "Violet", "Purple", "Magenta",
                                          "Fuchsia", "Rose", "Cerise", "White", "Black (Off)" };
static const char *pwl_modes[] = { "Normal", "Custom" };
// The power LED header's options without the two for the IRQ line; order as in led_effects.h
static const char *pwl_sources[] = { "On", "Off", "Drive A Pwr", "DrvAPwr + DrvBPwr", "Drive A Act", "DrvAAct + DrvBAct",
                                     "DrvAPwr ^ DrvAAct", "USB Activity", "Any Activity", "!(DrvAAct)", "!(DrvAAct+DrvBAct)",
                                     "!(USB Act)", "!(Any Act)", "Drive B Act" };

// Set where the firmware tells the FPGA that USB or the printer is busy
extern volatile uint8_t led_usb_busy, led_usb_seen, led_printer_busy, led_printer_seen;

static const uint8_t tint_factors[] = { 0, 50, 100, 170 };

static struct t_cfg_definition cfg_definition[] = {
    { CFG_LED_MODE,             CFG_TYPE_ENUM,  "LedStrip Mode",                "%s", modes,        0,  7,  5  },
    { CFG_LED_AUTOSID,          CFG_TYPE_ENUM,  "LedStrip Auto SID Mode",       "%s", en_dis,       0,  1,  1  },
    { CFG_LED_PATTERN,          CFG_TYPE_ENUM,  "LedStrip Pattern",             "%s", patterns,     0,  4,  0  },
    { CFG_LED_SIDSELECT,        CFG_TYPE_ENUM,  "LedStrip SID Select",          "%s", sidsel,       0,  7,  0  },
    { CFG_LED_INTENSITY,        CFG_TYPE_VALUE, "Strip Intensity",              "%d", NULL,         0, 31,  6  },
    { CFG_LED_FIXED_COLOR,      CFG_TYPE_ENUM,  "Fixed Color",                  "%s", fixed_colors, 0, 24, 15  },
    { CFG_LED_FIXED_TINT,       CFG_TYPE_ENUM,  "Color tint",                   "%s", color_tints,  0,  3,  0  },
    { CFG_LED_RADIUS,           CFG_TYPE_VALUE, "Splash Radius",                "%d", NULL, FX_RADIUS_MIN, FX_RADIUS_MAX, 4 },
    { CFG_LED_SPLASH_COLORS,    CFG_TYPE_ENUM,  "Splash Colors",                "%s", splash_colors, 0, 1,  0  },
    { CFG_FX_KEY,               CFG_TYPE_ENUM,  "Splash Key Effect",            "%s", fx_keys,      0, 14,  0  },
    { CFG_FX_SURFACE,           CFG_TYPE_ENUM,  "Splash Surface",               "%s", fx_surfaces,  0,  5,  0  },
    { CFG_FX_GLOW,              CFG_TYPE_ENUM,  "Splash Glow Type",             "%s", fx_glows,     0,  4,  4  },
    { CFG_FX_PERSIST,           CFG_TYPE_ENUM,  "Splash Persistence",           "%s", fx_persists,  0,  4,  2  },
    { CFG_FX_SID,               CFG_TYPE_ENUM,  "Splash SID Notes",             "%s", fx_sids,      0,  5,  0  },
    { CFG_FX_SID_STYLE,         CFG_TYPE_ENUM,  "Splash SID Style",             "%s", fx_sid_styles, 0, 2,  0  },
    { CFG_FX_TRACKER,           CFG_TYPE_ENUM,  "Splash Drive Tracker",         "%s", pwl_blinks,   0,  3,  0  },
    { CFG_FX_TRACKER_COLOR,     CFG_TYPE_ENUM,  "Splash Tracker Color",         "%s", fixed_colors, 0, 24, 24  },
    { CFG_FX_TRACKER_STYLE,     CFG_TYPE_ENUM,  "Splash Tracker Style",         "%s", fx_styles,    0,  1,  0  },
    { CFG_FX_IDLE,              CFG_TYPE_ENUM,  "Splash Idle Show",             "%s", fx_idles,     0,  8,  0  },
    { CFG_FX_IDLE_AFTER,        CFG_TYPE_ENUM,  "Splash Idle Time",             "%s", fx_idle_times, 0, 5,  2  },
    { CFG_PWL_MODE,             CFG_TYPE_ENUM,  "Power LED Mode",               "%s", pwl_modes,    0,  1,  0  },
    { CFG_PWL_SOURCE1,          CFG_TYPE_ENUM,  "Power LED Output 1",           "%s", pwl_sources,  0, 13,  0  },
    { CFG_PWL_COLOR1,           CFG_TYPE_ENUM,  "Power LED Color 1",            "%s", fixed_colors, 0, 24,  8  },
    { CFG_PWL_SOURCE2,          CFG_TYPE_ENUM,  "Power LED Output 2",           "%s", pwl_sources,  0, 13,  4  },
    { CFG_PWL_COLOR2,           CFG_TYPE_ENUM,  "Power LED Color 2",            "%s", fixed_colors, 0, 24,  0  },
    { CFG_PWL_BRIGHT,           CFG_TYPE_VALUE, "Power LED Brightness",         "%d", NULL,         0, 31, 31  },
    { CFG_PWL_BLINK,            CFG_TYPE_ENUM,  "Power LED Track Blink",        "%s", pwl_blinks,   0,  3,  0  },
    { CFG_PWL_BLINK_COLOR,      CFG_TYPE_ENUM,  "Power LED Track Blink Color",  "%s", pwl_blink_colors, 0, 25, 24  },
    { CFG_PWL_C64,              CFG_TYPE_ENUM,  "Power LED C64 Override",       "%s", en_dis,       0,  1,  0  },
    { CFG_TYPE_END,             CFG_TYPE_END,    "", "", NULL, 0, 0, 0 }
};


static const uint8_t GAMMA22[256] = {
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   1,
    1,   1,   1,   1,   1,   1,   1,   1,   1,   2,   2,   2,   2,   2,   2,   2,
    3,   3,   3,   3,   3,   4,   4,   4,   4,   5,   5,   5,   5,   6,   6,   6,
    6,   7,   7,   7,   8,   8,   8,   9,   9,   9,  10,  10,  11,  11,  11,  12,
   12,  13,  13,  13,  14,  14,  15,  15,  16,  16,  17,  17,  18,  18,  19,  19,
   20,  20,  21,  22,  22,  23,  23,  24,  25,  25,  26,  26,  27,  28,  28,  29,
   30,  30,  31,  32,  33,  33,  34,  35,  35,  36,  37,  38,  39,  39,  40,  41,
   42,  43,  43,  44,  45,  46,  47,  48,  49,  49,  50,  51,  52,  53,  54,  55,
   56,  57,  58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  71,
   73,  74,  75,  76,  77,  78,  79,  81,  82,  83,  84,  85,  87,  88,  89,  90,
   91,  93,  94,  95,  97,  98,  99, 100, 102, 103, 105, 106, 107, 109, 110, 111,
  113, 114, 116, 117, 119, 120, 121, 123, 124, 126, 127, 129, 130, 132, 133, 135,
  137, 138, 140, 141, 143, 145, 146, 148, 149, 151, 153, 154, 156, 158, 159, 161,
  163, 165, 166, 168, 170, 172, 173, 175, 177, 179, 181, 182, 184, 186, 188, 190,
  192, 194, 196, 197, 199, 201, 203, 205, 207, 209, 211, 213, 215, 217, 219, 221,
  223, 225, 227, 229, 231, 234, 236, 238, 240, 242, 244, 246, 248, 251, 253, 255
};

// Map hue index (0..N-1) to fully saturated, full-brightness RGB.
// Even spacing around the HSV wheel, using integer ramps.
// If N is a multiple of 6, you'll land exactly on R, Y, G, C, B, M.

static inline RGB hue_index_to_rgb(uint16_t idx, uint16_t N)
{
    // Scale hue to [0..1536) == 6 * 256; 256 steps per primary-secondary edge.
    uint32_t h = ((uint32_t)idx * 1536u) / N;
    uint8_t seg = (uint8_t)(h >> 8);   // 0..5
    uint8_t f   = (uint8_t)(h & 0xFF); // 0..255

    RGB c;
    switch (seg) {
        case 0: c.r = 255;     c.g = f;       c.b = 0;       break; // R → Y
        case 1: c.r = 255 - f; c.g = 255;     c.b = 0;       break; // Y → G
        case 2: c.r = 0;       c.g = 255;     c.b = f;       break; // G → C
        case 3: c.r = 0;       c.g = 255 - f; c.b = 255;     break; // C → B
        case 4: c.r = f;       c.g = 0;       c.b = 255;     break; // B → M
        default:c.r = 255;     c.g = 0;       c.b = 255 - f; break; // M → R
    }
    return c;
}

// Mix one 8-bit channel toward another with t in [0..255]
// t=0 → a, t=255 → b (rounded).
static inline uint8_t mix8(uint8_t a, uint8_t b, uint8_t t)
{
    return (uint8_t)(((uint32_t)a * (255 - t) + (uint32_t)b * t + 127) / 255);
}

// Add white (tint). t=0 keeps the color, t=255 gives pure white.
static inline RGB alpha(RGB c, RGB x, uint8_t t)
{
    RGB o;
    o.r = mix8(c.r, x.r, t);
    o.g = mix8(c.g, x.g, t);
    o.b = mix8(c.b, x.b, t);
    return o;
}

static inline RGB tint_with_white(RGB c, uint8_t t)
{
    RGB o;
    o.r = mix8(c.r, 255, t);
    o.g = mix8(c.g, 255, t);
    o.b = mix8(c.b, 255, t);
    return o;
}

static inline RGB apply_intensity(RGB c, uint8_t t)
{
    RGB o;
    o.r = ((uint16_t)c.r * t) >> 5;
    o.g = ((uint16_t)c.g * t) >> 5;
    o.b = ((uint16_t)c.b * t) >> 5;
    return o;
}

// f = 256 leaves the colour as it is
static inline RGB scale_rgb(RGB c, uint32_t f)
{
    uint32_t r = (c.r * f) >> 8, g = (c.g * f) >> 8, b = (c.b * f) >> 8;
    RGB o;
    o.r = (r > 255) ? 255 : r;
    o.g = (g > 255) ? 255 : g;
    o.b = (b > 255) ? 255 : b;
    return o;
}

// After tint/brightness:
static inline void apply_gamma_inplace(RGB *c)
{
    c->r = GAMMA22[c->r];
    c->g = GAMMA22[c->g];
    c->b = GAMMA22[c->b];
}

#define LEDSTRIP_DATA ( (volatile uint8_t *)(U64II_BLINGBOARD_LEDS))
#define LEDSTRIP_FROM (LEDSTRIP_DATA[LED_STARTADDR])
#define LEDSTRIP_START  (LEDSTRIP_DATA[LED_START])
#define LEDSTRIP_INTENSITY (LEDSTRIP_DATA[LED_INTENSITY])
#define LEDSTRIP_MAP_ENABLE (LEDSTRIP_DATA[LED_MAP])
#define NUM_BLINGLEDS 71

#define BBKEY_SHIFT_LOCK  0x41
#define SHIFTLOCK_RED    LEDSTRIP_DATA[0xFA]
#define SHIFTLOCK_GREEN  LEDSTRIP_DATA[0xF9]
#define SHIFTLOCK_BLUE   LEDSTRIP_DATA[0xFB]

BlingBoard :: BlingBoard()
{
    speed = 10;
    radius = 4;
    splash_rainbow = 0;
    fx_key = fx_sid = fx_sid_style = fx_surface = fx_tracker = fx_sharp = fx_idle = 0;
    fx_tracker_color = 24;
    fx_idle_after = 2;
    fx_glow = FX_GLOW_RADAR;
    fx_persist = 2;
    fx_changed = true;
    fx_head_lit = false;
    pwl_custom = 0;
    pwl_c64 = 0;
    pwl_bright = 31;
    pwl_blink = 0;
    level_max = 0;
    shift_lock_lit = false;
    key_scale = power_scale = ring_scale = 256;
    memset(ring, 0, sizeof(ring));
    power_pos = 0;
    led70_entry = 3;
    power_mapped = false;

    key_queue = xQueueCreate(16, sizeof(uint8_t));
    register_store(0x44524557, "Keyboard Lighting", cfg_definition);

    cfg->set_change_hook(CFG_LED_MODE,        BlingBoard :: hot_effectuate);
    cfg->set_change_hook(CFG_LED_PATTERN,     BlingBoard :: hot_effectuate);
    cfg->set_change_hook(CFG_LED_AUTOSID,     BlingBoard :: hot_effectuate);
    cfg->set_change_hook(CFG_LED_INTENSITY,   BlingBoard :: hot_effectuate);
    cfg->set_change_hook(CFG_LED_FIXED_COLOR, BlingBoard :: hot_effectuate);
    cfg->set_change_hook(CFG_LED_FIXED_TINT,  BlingBoard :: hot_effectuate);
    cfg->set_change_hook(CFG_LED_SIDSELECT,   BlingBoard :: hot_effectuate);
    for (uint8_t id = CFG_LED_RADIUS; id <= CFG_FX_LAST; id++) {
        if (id != 0x2C) cfg->set_change_hook(id, BlingBoard :: hot_effectuate);
    }
    cfg->hide();

    offset = 0;
    xTaskCreate( BlingBoard :: task, "Bling Controller", configMINIMAL_STACK_SIZE, this, PRIO_REALTIME, NULL );
}

uint8_t BlingBoard :: irq_handler(void *context)
{
    BaseType_t woken = pdFALSE;
    BlingBoard *bb = (BlingBoard *)context;
    while (BLING_RX_FLAGS & UART_RxDataAv) {
        uint8_t key = BLING_RX_DATA;
        xQueueSendFromISR(bb->key_queue, &key, &woken);
        BLING_RX_GET  = 1;
    }
    return woken;
}

void BlingBoard :: ClearColors(void)
{
    LEDSTRIP_MAP_ENABLE = 0;
    for(int i=0;i<84*3;i++) {
        LEDSTRIP_DATA[i] = 0;
    }
    memset(ring, 0, sizeof(ring));
}

void BlingBoard :: MapDirect(void)
{
    LEDSTRIP_MAP_ENABLE = 1;
    for(int i=0;i<84*3;i++) {
        LEDSTRIP_DATA[i] = (uint8_t)i;
    }
    LEDSTRIP_MAP_ENABLE = 0;
    led70_entry = 70*3;
}

void BlingBoard :: MapSingleColor(void)
{
    LEDSTRIP_MAP_ENABLE = 1;
    int j = 0;
    for(int i=0;i<84;i++) {
        LEDSTRIP_DATA[j++] = 0;
        LEDSTRIP_DATA[j++] = 1;
        LEDSTRIP_DATA[j++] = 2;
    }
    j = 70*3;
    LEDSTRIP_DATA[j++] = 3;
    LEDSTRIP_DATA[j++] = 4;
    LEDSTRIP_DATA[j++] = 5;

    LEDSTRIP_MAP_ENABLE = 0;
    led70_entry = 3;
}

void BlingBoard :: MapLeftToRight(void)
{
    int mapping[] = { -1,  5, 36, -1, -1,
                      -1,  6, 35, 37, 69,
                       4,  7, 34, 38, 68,
                      -1,  8, 33, 39, 67,
                       3,  9, 32, 40, 66,
                      -1, 10, 31, 41, 65,
                       2, 11, 30, 42, 64,
                      -1, 12, 29, 43, 63,
                       1, 13, 28, 44, 62,
                      -1, 14, 27, 45, 61,
                       0, 15, 26, 46, 60,
                      -1, 16, 25, 47, 59,
                      -1, 17, 24, 48, 58,
                      -1, -1, 23, 49, 57,
                      -1, 18, 22, 50, 56,
                      -1, 19, 51, 54, 55,
                      -1, 20, 21, 52, 53,

                  };

    // Remember: the led controller reads the address where to find the colors, so these indices should be written in
    // on the addresses, sequenced in the list above.
    int *k = mapping;
    LEDSTRIP_MAP_ENABLE = 1;
    for(uint8_t i=0;i<17;i++) {
        for(int j=0;j<5;j++) {
            int n = *(k++);            
            if (n >= 0) {
                LEDSTRIP_DATA[3*n+0] = 3*i+0;
                LEDSTRIP_DATA[3*n+1] = 3*i+1;
                LEDSTRIP_DATA[3*n+2] = 3*i+2;
            }
        }
    }
    LEDSTRIP_MAP_ENABLE = 0;
}

void BlingBoard :: MapRightToLeft(void)
{
    int mapping[] = {
                      -1, 20, 21, 52, 53,
                      -1, 19, 51, 54, 55,
                      -1, 18, 22, 50, 56,
                      -1, -1, 23, 49, 57,
                      -1, 17, 24, 48, 58,
                      -1, 16, 25, 47, 59,
                       0, 15, 26, 46, 60,
                      -1, 14, 27, 45, 61,
                       1, 13, 28, 44, 62,
                      -1, 12, 29, 43, 63,
                       2, 11, 30, 42, 64,
                      -1, 10, 31, 41, 65,
                       3,  9, 32, 40, 66,
                      -1,  8, 33, 39, 67,
                       4,  7, 34, 38, 68,
                      -1,  6, 35, 37, 69,
                      -1,  5, 36, -1, -1,
                  };

    // Remember: the led controller reads the address where to find the colors, so these indices should be written in
    // on the addresses, sequenced in the list above.
    int *k = mapping;
    LEDSTRIP_MAP_ENABLE = 1;
    for(uint8_t i=0;i<17;i++) {
        for(int j=0;j<5;j++) {
            int n = *(k++);            
            if (n >= 0) {
                LEDSTRIP_DATA[3*n+0] = 3*i+0;
                LEDSTRIP_DATA[3*n+1] = 3*i+1;
                LEDSTRIP_DATA[3*n+2] = 3*i+2;
            }
        }
    }
    LEDSTRIP_MAP_ENABLE = 0;
}

void BlingBoard :: MapFromCenter(void)
{
    int mapping[] = {
                      62, 44, -1, -1, -1, -1, -1, -1, 61,
                      63, 43, 29, 12, -1, -1, 28, 45, 60,
                      64, 42, 30, 11,  2, 13, 27, 46, 59,
                      65, 41, 31, 10,  1, 14, 26, 47, 58,
                      66, 40, 32,  9,  3, 15, 25, 48, 57,
                      67, 39, 33,  8,  0, 16, 24, 49, 56,
                      68, 38, 34,  7,  4, 17, 23, 50, 55,
                      69, 37, 35,  6, -1, 18, 22, 51, 54,
                      36,  5, -1, 70, 19, 20, 21, 52, 53,
                  };

    // Remember: the led controller reads the address where to find the colors, so these indices should be written in
    // on the addresses, sequenced in the list above.
    int *k = mapping;
    LEDSTRIP_MAP_ENABLE = 1;
    for(uint8_t i=0;i<9;i++) {
        for(int j=0;j<9;j++) {
            int n = *(k++);            
            if (n >= 0) {
                LEDSTRIP_DATA[3*n+0] = 3*i+0;
                LEDSTRIP_DATA[3*n+1] = 3*i+1;
                LEDSTRIP_DATA[3*n+2] = 3*i+2;
            }
        }
    }
    LEDSTRIP_MAP_ENABLE = 0;
    led70_entry = 3*8;
}

void BlingBoard :: MapCircular1(void)
{
    short mapping[] = {
        28, -1, -1, -1, -1, -1, -1,
        27, 29, 44, -1, -1, -1, -1,
        12, 13, 43, 45, -1, -1, -1,
        11, 14, 26, 30, 46, 61, -1,
        1, 2, 42, 60, 62, -1, -1,
        10, 15, 25, 31, 47, 59, 63,
        0, 9, 16, 41, 64, -1, -1,
        3, 24, 32, 48, 58, -1, -1,
        8, 40, 57, 65, -1, -1, -1,
        17, 23, 33, 49, 66, -1, -1,
        4, 7, 39, 56, -1, -1, -1,
        18, 34, 38, 50, 67, -1, -1,
        22, 55, -1, -1, -1, -1, -1,
        6, 19, 35, 51, 68, -1, -1,
        37, 54, -1, -1, -1, -1, -1,
        5, 36, 69, -1, -1, -1, -1,
        20, 21, 52, 53, -1, -1, -1,
    };

    short *k = mapping;
    LEDSTRIP_MAP_ENABLE = 1;
    for(uint8_t i=0;i<17;i++) {
        for(int j=0;j<7;j++) {
            int n = *(k++);            
            if (n >= 0) {
                LEDSTRIP_DATA[3*n+0] = 3*i+0;
                LEDSTRIP_DATA[3*n+1] = 3*i+1;
                LEDSTRIP_DATA[3*n+2] = 3*i+2;
            }
        }
    }
    LEDSTRIP_MAP_ENABLE = 0;
}

void BlingBoard :: MapCircular2(void)
{
    short mapping2[] = {28, 27, 29, 44, 12, 13, 45, 43, 11, 14, 26, 30,
                        61, 46, 62, 1,  2,  60, 42, 63, 10, 15, 47, 25,
                        31, 59, 0,  41, 64, 9,  16, 3,  58, 48, 24, 32,
                        65, 40, 8,  57, 17, 49, 23, 33, 66, 39, 7,  4,
                        56, 50, 34, 67, 18, 38, 22, 55, 6,  35, 68, 19,
                        51, 54, 37, 69, 36, 5,  21, 20, 52, 53, 70 };

    // Remember: the led controller reads the address where to find the colors, so these indices should be written in
    // on the addresses, sequenced in the list above.

    uint8_t pos = 0;
    LEDSTRIP_MAP_ENABLE = 1;
    for(int i=0;i<71;i++) {
        LEDSTRIP_DATA[3*mapping2[i]+0] = pos++;
        LEDSTRIP_DATA[3*mapping2[i]+1] = pos++;
        LEDSTRIP_DATA[3*mapping2[i]+2] = pos++;
    }
    LEDSTRIP_MAP_ENABLE = 0;
    led70_entry = 70*3;
}

void BlingBoard :: ShiftInColor(RGB &fixed)
{
    ring[offset+0] = fixed.g;
    ring[offset+1] = fixed.r;
    ring[offset+2] = fixed.b;
    LEDSTRIP_DATA[offset+0] = (fixed.g * ring_scale) >> 8;
    LEDSTRIP_DATA[offset+1] = (fixed.r * ring_scale) >> 8;
    LEDSTRIP_DATA[offset+2] = (fixed.b * ring_scale) >> 8;
    LEDSTRIP_FROM = offset;
    if (offset <= 0) {
        offset = 3*70;
    } else {
        offset -= 3;
    }
}

void BlingBoard :: play_boot_pattern(void)
{
    // start with the right values
    mode      = led_mode_t(cfg->get_value(CFG_LED_MODE));
    pattern   = cfg->get_value(CFG_LED_PATTERN);
    intensity = cfg->get_value(CFG_LED_INTENSITY);
    hue       = cfg->get_value(CFG_LED_FIXED_COLOR);
    tint      = cfg->get_value(CFG_LED_FIXED_TINT);
    sidsel    = cfg->get_value(CFG_LED_SIDSELECT);
    autosid   = cfg->get_value(CFG_LED_AUTOSID);

    ClearColors();

    // shouldn't happen, but we don't want to crash
    while(!u64_configurator) {
        vTaskDelay(10);
    }
    model = u64_configurator->get_model();

    switch(model) {
    case 1:
        boot_pattern_starlight();
        break;
    case 2:
        boot_pattern_founders();
        break;
    }
}

void BlingBoard :: boot_pattern_starlight(void)
{
    MapCircular2(); // the smooth one
    LEDSTRIP_MAP_ENABLE = 0; // let shiftlock cycle too
    LEDSTRIP_INTENSITY = intensity << 2;

    // start with yellow and cycle through the hue values
    int rainbow_hue = 112;
    RGB fixed;

    // Soft start
    for(int i=0; i < 16; i++) {
        rainbow_hue+=1;
        if (rainbow_hue >= 768)
            rainbow_hue -= 768;
        fixed = hue_index_to_rgb(rainbow_hue, 768);
        fixed = alpha(fixed, {0,0,0}, 255-i*16);
        ShiftInColor(fixed);
        LEDSTRIP_START = 0;
        vTaskDelay(5);
    }

    for(int i=0; i < 128; i++) {
        rainbow_hue+=6;
        if (rainbow_hue >= 768)
            rainbow_hue -= 768;
        fixed = hue_index_to_rgb(rainbow_hue, 768);
        ShiftInColor(fixed);
        LEDSTRIP_START = 0;
        vTaskDelay(5);
    }
    // we are now on yellow again, let's fade to white
    for(int i=0;i<140;i++) {
        rainbow_hue+=6;
        fixed = hue_index_to_rgb(rainbow_hue, 768);
        int a = (i*7) >> 1;
        fixed = tint_with_white(fixed, a > 255 ? 255 : a);
        ShiftInColor(fixed);
        LEDSTRIP_START = 0;
        vTaskDelay(5);
    }
    // keyboard is now white, we can switch now to single color
    LEDSTRIP_MAP_ENABLE = 0;

    RGB target;
    switch(mode) {
    case e_led_off: // off 
    case e_led_sid: // sid music
    case e_led_splash:
        target = { 0, 0, 0 };
        MapSingleColor();
        break;
    case e_led_fixed: // fixed
        MapSingleColor();
        if (hue == 24) {
            goto done; // white -> white
        }
        target = hue_index_to_rgb(hue, 24);
        target = tint_with_white(target, tint_factors[tint]);
        break;
    }

    RGB now;
    if ((mode == e_led_off) || (mode == e_led_fixed) || (mode == e_led_sid) || (mode == e_led_splash)) {
        // fade to target
        for(int i=0;i<140;i++) {
            int a = (i*7) >> 1;
            now = alpha(fixed, target, a > 255 ? 255 : a);
            ShiftInColor(now);
            LEDSTRIP_START = 0;
            vTaskDelay(5);
        }
    }
done:
    soft_start = 255;
    // always do shiftlock once
    uint8_t k = 0x41;
    xQueueSend(key_queue, &k, 0);
    LEDSTRIP_MAP_ENABLE = 2; // Enable shift lock
}

void BlingBoard :: boot_pattern_founders(void)
{
    MapSingleColor();
    LEDSTRIP_MAP_ENABLE = 0; // let shiftlock cycle too
    LEDSTRIP_INTENSITY = intensity << 2;

    RGB fixed;

    // Soft start
    for(int i=0; i < 255; i++) {
        fixed = {(uint8_t)i, (uint8_t)i, (uint8_t)i};
        ShiftInColor(fixed);
        LEDSTRIP_START = 0;
        vTaskDelay(2);
    }
    for(int i=254; i > 43; i--) {
        fixed = {(uint8_t)i, (uint8_t)i, (uint8_t)i};
        ShiftInColor(fixed);
        LEDSTRIP_START = 0;
        vTaskDelay(2);
    }
}


void BlingBoard :: task(void *a)
{
    BlingBoard *strip = (BlingBoard *)a;
    strip->run();
}

void BlingBoard :: run(void)
{
    int rainbow_hue = 0;
    uint8_t v1, v2, v3;
    int v_total;
    int rnd, lfsr = 64738;
    uint8_t spp = 0x00, spr = 0, spg = 0, spb = 0;
    int sid_timeout = 0;
    RGB fixed;
    static uint8_t backup[252];
    static KeyEffects effects;
    static struct fx_settings fx;
    static struct fx_rgb lights[FX_KEYS];
    led_mode_t last_mode = e_led_off;
    bool last_custom = false;
    TickType_t splash_time = 0;
    uint8_t key;

    // SHIFT LOCK indicator on the video output
    static const uint8_t shiftlock_glyph[100] = {
        0x04, 0x04, 0x04, 0x0b, 0x0b, 0x0b, 0x0b, 0x04, 0x04, 0x04,
        0x04, 0x04, 0x0b, 0x0b, 0x01, 0x01, 0x0b, 0x0b, 0x04, 0x04,
        0x04, 0x0b, 0x0b, 0x01, 0x01, 0x01, 0x01, 0x0b, 0x0b, 0x04,
        0x0b, 0x0b, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x0b, 0x0b,
        0x0b, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x0b,
        0x0b, 0x0b, 0x0b, 0x0b, 0x01, 0x01, 0x0b, 0x0b, 0x0b, 0x0b,
        0x04, 0x04, 0x04, 0x0b, 0x01, 0x01, 0x0b, 0x04, 0x04, 0x04,
        0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b,
        0x0b, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x0b,
        0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b,
    };
    C64_GLYPH_XSIZE = 9;
    C64_GLYPH_YSIZE = 9;
    C64_GLYPH_XPOS = 420;
    C64_GLYPH_YPOS = 248;
    for (int i = 0; i < 100; i++) {
        C64_GLYPH_DATA[i] = shiftlock_glyph[i];
    }

    if (!hasBlingBoard()) { // No Bling Board: only the indicator on screen
        install_high_irq(4, &BlingBoard :: irq_handler, this);
        BLING_RX_IRQEN = 1;
        while(1) {
            if (xQueueReceive(key_queue, &key, portMAX_DELAY) == pdTRUE) {
                if (key == BBKEY_SHIFT_LOCK) {
                    if (BLING_RX_FLAGS & 0x02) {
                        C64_GLYPH_ENABLE = 1;
                    } else {
                        C64_GLYPH_ENABLE = 0;
                    }
                }
            }
        }
    }

    setup_config_menu();
    play_boot_pattern();
    effectuate_settings();
    update_menu();

    install_high_irq(4, &BlingBoard :: irq_handler, this);
    BLING_RX_IRQEN = 1;

    // The Starlight light show ends with a SHIFT LOCK code nobody pressed
    bool boot_key = (model == 1);

    while(1) {
        int wait = speed;
        if (mode == e_led_splash) {
            wait = 4; // 20 ms a frame
        } else if (pwl_custom && ((mode == e_led_off) || (mode == e_led_fixed))) {
            wait = 4;
        } else if (pwl_custom && (mode == e_led_programmatic)) {
            wait = pwl_c64 ? 8 : 1;
        }
        if (xQueueReceive(key_queue, &key, wait) == pdTRUE) {
            if (boot_key && (key == BBKEY_SHIFT_LOCK)) {
                boot_key = false;
            } else if ((mode == e_led_splash) && (last_mode == e_led_splash)) {
                effects.key(key, &fx);
            }
            if (key == BBKEY_SHIFT_LOCK) {
                if (BLING_RX_FLAGS & 0x02) {
                    C64_GLYPH_ENABLE = 1;
                    shift_lock_lit = true;
                    SHIFTLOCK_RED   = 0xC0;
                    SHIFTLOCK_GREEN = 0xA0;
                    SHIFTLOCK_BLUE  = 0x00;
                } else {
                    C64_GLYPH_ENABLE = 0;
                    shift_lock_lit = false;
                    SHIFTLOCK_RED   = 0x00;
                    SHIFTLOCK_GREEN = 0x00;
                    SHIFTLOCK_BLUE  = 0x00;
                }
            }
        }
        v1 = C64_VOICE_ADSR(sidsel * 4 + 0);
        v2 = C64_VOICE_ADSR(sidsel * 4 + 1);
        v3 = C64_VOICE_ADSR(sidsel * 4 + 2);
        v_total = v1 + v2 + v3;

        if ((mode == e_led_splash) && (last_mode != e_led_splash)) {
            effects.clear();
            fx_changed = true;
            splash_time = xTaskGetTickCount();
        }
        bool entered = (last_mode != mode);
        last_mode = mode;
        entered |= pwl_custom && !last_custom;
        last_custom = pwl_custom;
        UpdateLevels();

        switch (mode) {
        case e_led_off: // Off
            offset = 0;
            LEDSTRIP_DATA[0] = 0;
            LEDSTRIP_DATA[1] = 0;
            LEDSTRIP_DATA[2] = 0;

            WritePowerLed(3);

            // keys dark; a custom power LED stays lit
            LEDSTRIP_INTENSITY = pwl_custom ? level_max << 2 : 0;
            LEDSTRIP_FROM = 0x00;
            LEDSTRIP_START = 0;
            if (autosid && (v_total > 0)) {
                sid_timeout = SID_TIMEOUT_VALUE;
                ConfigurePattern();
                mode = e_led_sid;
            }
            break;
        case e_led_fixed: // Fixed Color
            offset = 0;
            if (hue == 25) {
                fixed = { 43, 43, 43 };
            } else if (hue == 24) {
                fixed = { 255, 255, 255 };
            } else {
                fixed = hue_index_to_rgb(hue, 24);
            }
            fixed = tint_with_white(fixed, tint_factors[tint]);
            fixed = scale_rgb(fixed, key_scale);
            LEDSTRIP_DATA[0] = fixed.g;
            LEDSTRIP_DATA[1] = fixed.r;
            LEDSTRIP_DATA[2] = fixed.b;

            WritePowerLed(3);

            LEDSTRIP_INTENSITY = level_max << 2;
            LEDSTRIP_FROM = 0x00;
            LEDSTRIP_START = 0;

            if (autosid && v_total > 0) {
                ConfigurePattern();
                mode = e_led_sid;
                sid_timeout = SID_TIMEOUT_VALUE;
            }
            break;
        case e_led_sid: // SID Scroll 1 // shift new data in.
            // So first data appears at address 0, offset 0
            // then new data is written to LED 83, and offset is set to 83.
            // then new data is written to LED 82, and offset it set to 82.
            // etc
            fixed = { v1, v2, v3 };
            ShiftInColor(fixed);
            HoldPowerLed();
            LEDSTRIP_INTENSITY = level_max << 2;
            LEDSTRIP_START = 0;

            if (autosid) {
                if (v_total == 0) {
                    if (sid_timeout <= 0) {
                        // switch back to selected mode
                        effectuate_settings();
                    } else {
                        sid_timeout -= speed;
                    }
                } else {
                    sid_timeout = SID_TIMEOUT_VALUE;
                }
            }
            break;
        case e_led_rainbow: // rainbow
            rainbow_hue+=1;
            if (rainbow_hue >= 768)
                rainbow_hue -= 768;
            fixed = hue_index_to_rgb(rainbow_hue, 768);
            if (soft_start) {
                fixed = tint_with_white(fixed, soft_start);
                soft_start -= 1; // should end with 0
            }
            fixed = tint_with_white(fixed, tint_factors[tint]);
            ShiftInColor(fixed);
            HoldPowerLed();
            LEDSTRIP_INTENSITY = level_max << 2;
            LEDSTRIP_START = 0;
            if (autosid && (v_total > 0)) {
                sid_timeout = SID_TIMEOUT_VALUE;
                ConfigurePattern();
                mode = e_led_sid;
            }
            break;

        case e_led_rsparkle: // rainbow with sparkle
            LEDSTRIP_INTENSITY = 0x7F; // do it with the data itself
            rainbow_hue+=10;
            if (rainbow_hue >= 768)
                rainbow_hue -= 768;

            fixed = hue_index_to_rgb(rainbow_hue, 768);
            if (soft_start) {
                fixed = tint_with_white(fixed, soft_start);
                soft_start -= 15; // should end with 0
            }
            fixed = tint_with_white(fixed, tint_factors[tint]);
            fixed = apply_intensity(fixed, intensity);
            backup[offset+0] = fixed.g;
            backup[offset+1] = fixed.r;
            backup[offset+2] = fixed.b;

            ShiftInColor(fixed);

            // restore sparkle color
            if (spr != 0xFF) {
                LEDSTRIP_DATA[spr*3+0] = backup[spr*3+0];
                LEDSTRIP_DATA[spr*3+1] = backup[spr*3+1];
                LEDSTRIP_DATA[spr*3+2] = backup[spr*3+2];
                spr = 0xFF;
            }
            if (lfsr < 0) {
                lfsr = (lfsr << 1) ^ 0x04C11DB7;
            } else {
                lfsr <<= 1;
            }
            rnd = lfsr & 0x03FF;
            if (rnd < NUM_BLINGLEDS) {
                spr = rnd;
                LEDSTRIP_DATA[rnd*3+0] = 0xFF;
                LEDSTRIP_DATA[rnd*3+1] = 0xFF;
                LEDSTRIP_DATA[rnd*3+2] = 0xFF;

            }
            HoldPowerLed();
            LEDSTRIP_START = 0;
            if (autosid && (v_total > 0)) {
                sid_timeout = SID_TIMEOUT_VALUE;
                ConfigurePattern();
                mode = e_led_sid;
            }
            break;

        case e_led_programmatic:
            // The C64 writes the lights itself. A custom power LED is written again and again,
            // so what a program puts there is gone within 5 ms; or, when the C64 may override
            // it, only when its colour changes.
            if (pwl_custom) {
                static RGB shown;
                RGB c = PowerLedOut();
                if (entered) {
                    LEDSTRIP_INTENSITY = intensity << 2;
                    LEDSTRIP_FROM = 0; // the show at power-on leaves the ring turned
                }
                if (entered || !pwl_c64 || (c.r != shown.r) || (c.g != shown.g) || (c.b != shown.b)) {
                    WritePowerLed(3*FX_POWER_LED);
                    LEDSTRIP_START = 0;
                    shown = c;
                }
            }
            break;

        case e_led_splash: { // pressed keys light up and send out a wave
            TickType_t now = xTaskGetTickCount();
            if (fx_changed) {
                fx_changed = false;
                FillFxSettings(&fx);
            }
            struct fx_input in = { { v1, v2, v3, C64_VOICE_ADSR((sidsel ^ 4) * 4 + 0), C64_VOICE_ADSR((sidsel ^ 4) * 4 + 1),
                                    C64_VOICE_ADSR((sidsel ^ 4) * 4 + 2) }, { { false, 0, 0, 0 }, { false, 0, 0, 0 } } };
            C1541 *drives[2] = { c1541_A, c1541_B };
            for (int i = 0; i < 2; i++) {
                if (fx.tracker && drives[i] && (drives[i]->get_led_status() == 3)) {
                    in.drive[i].on   = true;
                    in.drive[i].type = (uint8_t)drives[i]->get_drive_type();
                    in.drive[i].pos  = drives[i]->get_led_track();
                    in.drive[i].side = drives[i]->get_led_side();
                }
            }
            effects.advance((now - splash_time) * portTICK_PERIOD_MS, &in, &fx);
            splash_time = now;
            effects.render(lights, &fx, key_scale);
            fx_head_lit = effects.head_lit();
            for (int i = 0; i < FX_KEYS; i++) {
                LEDSTRIP_DATA[3*i+0] = lights[i].g;
                LEDSTRIP_DATA[3*i+1] = lights[i].r;
                LEDSTRIP_DATA[3*i+2] = lights[i].b;
            }
            WritePowerLed(3*FX_POWER_LED);
            LEDSTRIP_INTENSITY = level_max << 2;
            LEDSTRIP_FROM = 0x00;
            LEDSTRIP_START = 0;
            if (autosid && !fx_sid && (v_total > 0)) { // SID Notes shows the music itself
                sid_timeout = SID_TIMEOUT_VALUE;
                ConfigurePattern();
                mode = e_led_sid;
            }
            break; }

        default:
            mode = e_led_off;
        }
    }
}

void BlingBoard :: ConfigurePattern(void)
{
    // Ring position for a custom power LED. The patterns other than the smooth circle read
    // positions 0 to 50 only, so 204 to 212 are free; the smooth circle reads all of them
    // and gives 210 to LED 70 itself.
    uint8_t power_at = 207;
    switch(pattern) {
        case 0: // default = single color
            MapSingleColor();
            speed = 16;
            break;
        case 1: // left to right
            MapLeftToRight();
            speed = 12;
            break;
        case 2: // right to left
            MapRightToLeft();
            speed = 12;
            break;
        case 3: // circular
            if (mode == 2) { // music
                MapCircular1();
                speed = 12;
            } else {
                MapCircular2();
                speed = 5;
                power_at = 210;
            }
            break;
        case 4: // from center outward
            MapFromCenter();
            speed = 12;
            break;
        default:
            MapDirect();
            speed = 5;
            power_at = 210;
            break;
    }
    if (pwl_custom) {
        MapPowerLed(power_at);
    } else if (power_mapped) {
        MapPowerLed(led70_entry); // the entry the pattern left, as without the setting
        power_mapped = false;
    }
    LEDSTRIP_MAP_ENABLE = 2;
}

RGB BlingBoard :: FxColor(int color)
{
    RGB c = { 255, 255, 255 };
    if (color != 24) {
        c = hue_index_to_rgb(color, 24);
    }
    return c;
}

// Everything the Splash mode needs, from the settings
void BlingBoard :: FillFxSettings(struct fx_settings *s)
{
    static const uint8_t voices[4][3] = { { 0, 8, 16 }, { 21, 12, 6 }, { 0, 2, 4 }, { 16, 13, 24 } }; // RGB, Neon, Fire, Ice
    static const uint8_t second[4][3] = { { 20, 4, 12 }, { 18, 9, 3 }, { 23, 1, 3 }, { 14, 11, 18 } }; // the second SID
    // surfaces from shadow to highlight, with the hue that stands for them and that of single coloured ink
    static const struct { uint16_t hue, ink; struct fx_rgb c[5]; } metals[5] = {
        { 100, 500, { { 14, 2,  0 }, { 34, 11,  0 }, { 88, 42,   0 }, { 170, 100,   8 }, { 255, 220, 120 } } }, // Gold
        {  45, 390, { { 14, 1,  0 }, { 34,  6,  0 }, { 90, 22,   2 }, { 175,  60,  15 }, { 255, 185, 130 } } }, // Copper
        { 480,  70, { {  2, 3, 12 }, { 10, 16, 34 }, { 45, 58,  88 }, { 120, 140, 175 }, { 255, 255, 255 } } }, // Steel
        { 490, 110, { { 40, 0, 50 }, { 70,  0, 110 }, { 10, 40, 140 }, {   0, 150, 140 }, { 255, 190,  70 } } }, // Titanium
        { 330, 700, { { 60, 0, 60 }, { 30,  0, 120 }, {  0, 80,  80 }, { 110, 130,   0 }, { 255,  70, 140 } } }, // Oil Slick
    };
    static const uint8_t seconds[6] = { 1, 3, 6, 12, 30, 60 }; // tens of them
    static const uint16_t fades[5] = { 2621, 1311, 655, 328, 164 }; // dark after 0.5, 1, 2, 4, 8 seconds

    s->key_effect = fx_key;
    s->radius     = radius;
    s->sid        = (fx_sid != 0);
    s->sid_style  = fx_sid_style;
    s->rainbow    = (splash_rainbow != 0);
    s->tracker    = fx_tracker;
    s->sharp      = (fx_sharp != 0);
    s->idle_show  = fx_idle;
    s->glow_type  = fx_glow;
    s->fade       = fades[fx_persist];
    RGB m = tint_with_white(FxColor(hue), tint_factors[tint]);
    s->main       = { m.r, m.g, m.b };
    s->idle_ms    = seconds[fx_idle_after] * 10000;
    for (int i = 0; i < 171; i++) {
        RGB c;
        if (splash_rainbow) {
            // from the chosen colour at the key nearly once around the wheel (640 of 768) to
            // the edge; white starts at red
            int h = ((hue == 24) ? 0 : hue * 32) + ((i * 241) >> 6);
            c = hue_index_to_rgb((h >= 768) ? h - 768 : h, 768);
        } else {
            c = FxColor(hue);
        }
        c = tint_with_white(c, tint_factors[tint]);
        s->wheel[i] = { c.r, c.g, c.b };
    }
    for (int v = 0; v < 3; v++) {
        RGB c = FxColor(((fx_sid >= 1) && (fx_sid <= 4)) ? voices[fx_sid - 1][v] : hue);
        c = tint_with_white(c, tint_factors[tint]);
        s->voice[v] = { c.r, c.g, c.b };
    }
    for (int v = 3; v < 6; v++) {
        RGB c = tint_with_white(FxColor(((fx_sid >= 1) && (fx_sid <= 4)) ? second[fx_sid - 1][v - 3] : hue), tint_factors[tint]);
        s->voice[v] = { c.r, c.g, c.b };
    }
    int metal = (fx_surface >= 1) && (fx_surface <= 5) ? fx_surface - 1 : (hue == 24) ? 2 : -1; // white is steel
    if (metal >= 0) {
        s->hue     = metals[metal].hue;
        s->ink_hue = metals[metal].ink;
        for (int i = 0; i < 5; i++) s->metal[i] = metals[metal].c[i];
    } else {
        s->hue     = hue * 32;
        s->ink_hue = ((hue < 12) ? hue + 12 : hue - 12) * 32;
        for (int i = 0; i < 5; i++) {
            struct fx_rgb m = fx_metal(s->hue, (i == 4) ? 255 : i * 64);
            // the tint goes by brightness, or the shadows would turn grey
            int most = (m.r > m.g) ? m.r : m.g, t = tint_factors[tint];
            if (m.b > most) most = m.b;
            struct fx_rgb w = { (uint8_t)most, (uint8_t)most, (uint8_t)most };
            s->metal[i] = fx_mix(m, w, t);
        }
    }
    // Music Ink: the scheme's colours, for Main Color three away from that of the surface
    for (int v = 0; v < 6; v++) {
        int h = ((fx_sid >= 1) && (fx_sid <= 4)) ? ((v < 3) ? voices[fx_sid - 1][v] : second[fx_sid - 1][v - 3]) : -1;
        if (h == 24) h = 11; // Ice's white
        h = (h >= 0) ? h * 32 : s->hue + 192 + 64 * v;
        s->sid_hue[v] = (h >= 768) ? h - 768 : h;
    }
    // drive B in the opposite colour; blue goes with white
    RGB a = FxColor(fx_tracker_color);
    RGB b = FxColor((fx_tracker_color == 24) ? 16 : (fx_tracker_color < 12) ? fx_tracker_color + 12 : fx_tracker_color - 12);
    s->head[0] = { a.r, a.g, a.b };
    s->head[1] = { b.r, b.g, b.b };
}

// The colour of the power LED now. Output 2 covers output 1 while it is lit.
RGB BlingBoard :: PowerLedColor(void)
{
    static TickType_t usb_time, printer_time;
    static bool usb_on, printer_on;
    const TickType_t stretch = 50 / portTICK_PERIOD_MS; // as the header does

    TickType_t now = xTaskGetTickCount();
    if (led_usb_busy || led_usb_seen) {
        led_usb_seen = 0;
        usb_time = now;
        usb_on = true;
    } else if ((now - usb_time) >= stretch) {
        usb_on = false;
    }
    if (led_printer_busy || led_printer_seen) {
        led_printer_seen = 0;
        printer_time = now;
        printer_on = true;
    } else if ((now - printer_time) >= stretch) {
        printer_on = false;
    }

    RGB c = { 0, 255, 0 }; // the green it always had
    if (pwl_custom) {
        uint8_t a = c1541_A ? c1541_A->get_led_status() : 0;
        uint8_t b = c1541_B ? c1541_B->get_led_status() : 0;
        struct pwl_state s = { (a & 1) != 0, (b & 1) != 0, (a & 2) != 0, (b & 2) != 0, usb_on, usb_on || printer_on };
        int color = -1;
        if (pwl_lit(pwl_source2, &s)) {
            color = pwl_color2;
        } else if (pwl_lit(pwl_source1, &s)) {
            color = pwl_color1;
        }
        // each step of the head shows for 120 ms, so a long seek stays lit
        static uint8_t last_track[2] = { 0xFF, 0xFF };
        static TickType_t step_time;
        static bool stepped;
        C1541 *drives[2] = { c1541_A, c1541_B };
        for (int i = 0; i < 2; i++) {
            uint8_t track = (drives[i] && drives[i]->get_drive_power()) ? drives[i]->get_led_track() : 0xFF;
            if ((track != last_track[i]) && (track != 0xFF) && (last_track[i] != 0xFF) && (pwl_blink & (1 << i)) &&
                    (((i ? b : a) & 2) != 0)) { // motor on: not when the drive is reset
                stepped = true;
                step_time = now;
            }
            last_track[i] = track;
        }
        if (stepped && ((now - step_time) >= (120 / portTICK_PERIOD_MS))) {
            stepped = false;
        }
        if (stepped) {
            color = pwl_blink_color;
        }
        if ((color < 0) || (color == 25)) { // 25: Track Blink's Black
            c = { 0, 0, 0 };
        } else if (color == 24) {
            c = { 255, 255, 255 };
        } else {
            c = hue_index_to_rgb(color, 24);
        }
    }
    return c;
}

// ... at its own brightness
RGB BlingBoard :: PowerLedOut(void)
{
    RGB c = PowerLedColor();
    if (!pwl_custom) {
        return c;
    }
    if (mode == e_led_rsparkle) { // the hardware is at full
        return scale_rgb(c, pwl_bright << 3);
    }
    if (mode == e_led_programmatic) { // the hardware is at the keyboard's brightness or the C64's
        return scale_rgb(c, intensity ? (pwl_bright << 8) / intensity : 0);
    }
    return scale_rgb(c, power_scale);
}

void BlingBoard :: UpdateLevels(void)
{
    uint8_t keys = intensity, power = pwl_custom ? pwl_bright : keys;
    uint8_t top = (power > keys) ? power : keys;
    if (fx_head_lit && (mode == e_led_splash)) {
        top = 31;
    }
    level_max = top;
    key_scale   = top ? (keys << 8) / top : 256;
    power_scale = top ? (power << 8) / top : 256;

    // the SHIFT LOCK light keeps the brightness it has without a custom power LED
    static uint16_t lock_scale = 256;
    static bool lock_on = false;
    uint16_t lock = 256;
    if (pwl_custom && (mode == e_led_off)) {
        lock = 0;
    } else if ((mode != e_led_rsparkle) && (mode != e_led_programmatic)) {
        lock = key_scale;
    }
    if ((lock != lock_scale) || ((lock != 256) && (lock_on != shift_lock_lit))) {
        lock_scale = lock;
        SHIFTLOCK_RED   = shift_lock_lit ? (0xC0 * lock) >> 8 : 0;
        SHIFTLOCK_GREEN = shift_lock_lit ? (0xA0 * lock) >> 8 : 0;
        SHIFTLOCK_BLUE  = 0;
    }
    lock_on = shift_lock_lit;

    if (mode == e_led_rsparkle) {
        ring_scale = 256; // scales its colours itself
    } else if (((mode == e_led_sid) || (mode == e_led_rainbow)) && (ring_scale != key_scale)) {
        ring_scale = key_scale; // the colours that are already in the ring as well
        for (int i = 0; i < 3*NUM_BLINGLEDS; i++) {
            LEDSTRIP_DATA[i] = (ring[i] * ring_scale) >> 8;
        }
    }
}

void BlingBoard :: WritePowerLed(int at)
{
    RGB c = PowerLedOut();
    LEDSTRIP_DATA[at+0] = c.g;
    LEDSTRIP_DATA[at+1] = c.r;
    LEDSTRIP_DATA[at+2] = c.b;
}

// MapPowerLed and HoldPowerLed are from prkl_ultimate 1.2.1s2p23 (GPL-3.0)
void BlingBoard :: MapPowerLed(uint8_t pos)
{
    LEDSTRIP_MAP_ENABLE = 1;
    LEDSTRIP_DATA[70*3+0] = pos+0;
    LEDSTRIP_DATA[70*3+1] = pos+1;
    LEDSTRIP_DATA[70*3+2] = pos+2;
    LEDSTRIP_MAP_ENABLE = 0;
    power_pos = pos;
    power_mapped = true;
}

// Call before LEDSTRIP_START. Every map entry is read relative to the ring start, so the
// colour is written again at LED 70's position on each step. At 207 the position the
// next step moves it to (204) is written too, so the LED never reads a pattern colour.
void BlingBoard :: HoldPowerLed(void)
{
    if (!power_mapped || !pwl_custom) {
        return;
    }
    RGB c = PowerLedOut();
    int from = (offset == 3*70) ? 0 : offset + 3; // the start ShiftInColor() just set
    for (int pos = power_pos; pos >= ((power_pos == 207) ? 204 : power_pos); pos -= 3) {
        int slot = from + pos;
        if (slot >= 3*NUM_BLINGLEDS) {
            slot -= 3*NUM_BLINGLEDS;
        }
        LEDSTRIP_DATA[slot+0] = c.g;
        LEDSTRIP_DATA[slot+1] = c.r;
        LEDSTRIP_DATA[slot+2] = c.b;
    }
}

void BlingBoard :: effectuate_settings(void)
{
    radius      = cfg->get_value(CFG_LED_RADIUS);
    splash_rainbow = cfg->get_value(CFG_LED_SPLASH_COLORS);
    fx_key        = cfg->get_value(CFG_FX_KEY);
    fx_sid        = cfg->get_value(CFG_FX_SID);
    fx_sid_style  = cfg->get_value(CFG_FX_SID_STYLE);
    fx_surface    = cfg->get_value(CFG_FX_SURFACE);
    fx_tracker    = cfg->get_value(CFG_FX_TRACKER);
    fx_tracker_color = cfg->get_value(CFG_FX_TRACKER_COLOR);
    fx_sharp      = cfg->get_value(CFG_FX_TRACKER_STYLE);
    fx_idle       = cfg->get_value(CFG_FX_IDLE);
    fx_idle_after = cfg->get_value(CFG_FX_IDLE_AFTER);
    fx_glow       = cfg->get_value(CFG_FX_GLOW);
    fx_persist    = cfg->get_value(CFG_FX_PERSIST);
    pwl_custom  = cfg->get_value(CFG_PWL_MODE);
    pwl_source1 = cfg->get_value(CFG_PWL_SOURCE1);
    pwl_color1  = cfg->get_value(CFG_PWL_COLOR1);
    pwl_source2 = cfg->get_value(CFG_PWL_SOURCE2);
    pwl_color2  = cfg->get_value(CFG_PWL_COLOR2);
    pwl_c64     = cfg->get_value(CFG_PWL_C64);
    pwl_bright  = cfg->get_value(CFG_PWL_BRIGHT);
    pwl_blink   = cfg->get_value(CFG_PWL_BLINK);
    pwl_blink_color = cfg->get_value(CFG_PWL_BLINK_COLOR);
    mode      = led_mode_t(cfg->get_value(CFG_LED_MODE));
    pattern   = cfg->get_value(CFG_LED_PATTERN);
    intensity = cfg->get_value(CFG_LED_INTENSITY);
    hue       = cfg->get_value(CFG_LED_FIXED_COLOR);
    tint      = cfg->get_value(CFG_LED_FIXED_TINT);
    sidsel    = cfg->get_value(CFG_LED_SIDSELECT);
    autosid   = cfg->get_value(CFG_LED_AUTOSID);
    fx_changed = true;

    if(mode == e_led_default) {
        if(model == 1) { // starlight
            mode = e_led_rainbow;
        } else {
            mode = e_led_fixed;
            hue = 25; // low white
        }
    }

    switch(mode)
    {
        case e_led_off:
        case e_led_fixed:
            MapSingleColor();
            break;
        case e_led_programmatic:
            C64_VIC_SPLIT = 1; // allow range D200-D2FF to control the LEDs
            MapDirect();
            break;
        case e_led_splash:
            MapDirect();
            break;
        default:
            ConfigurePattern();
            break;
    }
    LEDSTRIP_MAP_ENABLE = 2;
}

void BlingBoard :: update_menu()
{
    int led_mode = cfg->get_value(CFG_LED_MODE);
    bool custom = cfg->get_value(CFG_PWL_MODE);
    bool splash = (led_mode == e_led_splash);
    int key_effect = cfg->get_value(CFG_FX_KEY), sid = cfg->get_value(CFG_FX_SID), idle = cfg->get_value(CFG_FX_IDLE);
    bool glows = (key_effect == FX_KEY_PHOSPHOR);
    int sid_style = sid ? cfg->get_value(CFG_FX_SID_STYLE) : -1;
    bool lit = ((key_effect >= FX_KEY_INK) && (key_effect <= FX_KEY_SQUEEZE)) || (sid_style == FX_SID_INK);
    cfg->find_item(CFG_FX_SURFACE)->setEnabled(splash && lit);
    cfg->find_item(CFG_FX_KEY)->setEnabled(splash);
    cfg->find_item(CFG_LED_RADIUS)->setEnabled(splash && ((key_effect < FX_KEY_MATRIX) || (sid_style == FX_SID_SPLASHES) || (sid_style == FX_SID_INK) || (idle == FX_IDLE_STORM) || (idle == FX_IDLE_RAIN)));
    cfg->find_item(CFG_LED_SPLASH_COLORS)->setEnabled(splash && ((key_effect <= FX_KEY_LIGHTNING) || (key_effect == FX_KEY_INK)));
    cfg->find_item(CFG_FX_GLOW)->setEnabled(splash && glows);
    cfg->find_item(CFG_FX_PERSIST)->setEnabled(splash && (glows || (key_effect == FX_KEY_INK) || (sid_style == FX_SID_INK)));
    cfg->find_item(CFG_FX_SID)->setEnabled(splash);
    cfg->find_item(CFG_FX_SID_STYLE)->setEnabled(splash && sid);
    cfg->find_item(CFG_FX_TRACKER)->setEnabled(splash);
    cfg->find_item(CFG_FX_TRACKER_COLOR)->setEnabled(splash && cfg->get_value(CFG_FX_TRACKER));
    cfg->find_item(CFG_FX_TRACKER_STYLE)->setEnabled(splash && cfg->get_value(CFG_FX_TRACKER));
    cfg->find_item(CFG_FX_IDLE)->setEnabled(splash);
    cfg->find_item(CFG_FX_IDLE_AFTER)->setEnabled(splash && cfg->get_value(CFG_FX_IDLE));
    cfg->find_item(CFG_LED_AUTOSID)->setEnabled(!(splash && sid)); // SID Notes shows the music itself
    cfg->find_item(CFG_PWL_BRIGHT)->setEnabled(custom);
    cfg->find_item(CFG_PWL_BLINK)->setEnabled(custom);
    cfg->find_item(CFG_PWL_BLINK_COLOR)->setEnabled(custom && cfg->get_value(CFG_PWL_BLINK));
    cfg->find_item(CFG_PWL_C64)->setEnabled(custom && (led_mode == e_led_programmatic));
    for (uint8_t id = CFG_PWL_SOURCE1; id <= CFG_PWL_COLOR2; id++) {
        cfg->find_item(id)->setEnabled(custom);
    }
    switch(cfg->get_value(CFG_LED_MODE)) {
    case e_led_off:
    case e_led_programmatic:
        cfg->find_item(CFG_LED_PATTERN)->setEnabled(false);
        cfg->find_item(CFG_LED_INTENSITY)->setEnabled(false);
        cfg->find_item(CFG_LED_FIXED_COLOR)->setEnabled(false);
        cfg->find_item(CFG_LED_FIXED_TINT)->setEnabled(false);
        break;
    case e_led_default:
        cfg->find_item(CFG_LED_PATTERN)->setEnabled(false);
        cfg->find_item(CFG_LED_INTENSITY)->setEnabled(true);
        cfg->find_item(CFG_LED_FIXED_COLOR)->setEnabled(false);
        cfg->find_item(CFG_LED_FIXED_TINT)->setEnabled(false);
        break;
    case e_led_splash:
    case e_led_fixed: // fixed color
        cfg->find_item(CFG_LED_PATTERN)->setEnabled(false);
        cfg->find_item(CFG_LED_INTENSITY)->setEnabled(true);
        cfg->find_item(CFG_LED_FIXED_COLOR)->setEnabled(true);
        cfg->find_item(CFG_LED_FIXED_TINT)->setEnabled(true);
        break;
    case e_led_sid: // music
        cfg->find_item(CFG_LED_PATTERN)->setEnabled(true);
        cfg->find_item(CFG_LED_INTENSITY)->setEnabled(true);
        cfg->find_item(CFG_LED_FIXED_COLOR)->setEnabled(false);
        cfg->find_item(CFG_LED_FIXED_TINT)->setEnabled(false);
        break;
    default:
        cfg->find_item(CFG_LED_PATTERN)->setEnabled(true);
        cfg->find_item(CFG_LED_INTENSITY)->setEnabled(true);
        cfg->find_item(CFG_LED_FIXED_COLOR)->setEnabled(false);
        cfg->find_item(CFG_LED_FIXED_TINT)->setEnabled(true);
    }
}

int BlingBoard :: hot_effectuate(ConfigItem *item)
{
    item->store->set_need_effectuate();
    item->store->effectuate();
    BlingBoard *bb = (BlingBoard *)item->store->get_first_object();
    bb->update_menu();
    // when switching TO rainbow sparkle, we start with zeros
    if(item->definition->id == CFG_LED_MODE) {
        bb->ClearColors();
    }
    LEDSTRIP_MAP_ENABLE = 2;
    return 1;
}

void BlingBoard :: setup_config_menu(void)
{
    ConfigGroup *grp = ConfigGroupCollection :: getGroup(GROUP_NAME_LEDS, SORT_ORDER_CFG_LEDS);
    grp->append(ConfigItem::heading("Keyboard Lights"));
    grp->append(cfg->find_item(CFG_LED_MODE)->set_item_altname("Mode"));
    grp->append(cfg->find_item(CFG_LED_AUTOSID)->set_item_altname("Music Detect"));
    grp->append(cfg->find_item(CFG_LED_PATTERN)->set_item_altname("Pattern"));
    grp->append(cfg->find_item(CFG_LED_INTENSITY)->set_item_altname("Brightness"));
    grp->append(cfg->find_item(CFG_LED_FIXED_COLOR)->set_item_altname("Color"));
    grp->append(cfg->find_item(CFG_LED_FIXED_TINT)->set_item_altname("Tint"));
    grp->append(ConfigItem::separator());
    grp->append(ConfigItem::heading("Splash Mode"));
    grp->append(cfg->find_item(CFG_FX_KEY)->set_item_altname("Key Effect"));
    grp->append(cfg->find_item(CFG_LED_RADIUS)->set_item_altname("Effect Radius"));
    grp->append(cfg->find_item(CFG_LED_SPLASH_COLORS)->set_item_altname("Effect Colors"));
    grp->append(cfg->find_item(CFG_FX_SURFACE)->set_item_altname("Surface"));
    grp->append(cfg->find_item(CFG_FX_GLOW)->set_item_altname("Glow Type"));
    grp->append(cfg->find_item(CFG_FX_PERSIST)->set_item_altname("Persistence"));
    grp->append(cfg->find_item(CFG_FX_SID)->set_item_altname("SID Notes"));
    grp->append(cfg->find_item(CFG_FX_SID_STYLE)->set_item_altname("SID Style"));
    grp->append(cfg->find_item(CFG_FX_TRACKER)->set_item_altname("Drive Tracker"));
    grp->append(cfg->find_item(CFG_FX_TRACKER_COLOR)->set_item_altname("Tracker Color"));
    grp->append(cfg->find_item(CFG_FX_TRACKER_STYLE)->set_item_altname("Tracker Style"));
    grp->append(cfg->find_item(CFG_FX_IDLE)->set_item_altname("Idle Show"));
    grp->append(cfg->find_item(CFG_FX_IDLE_AFTER)->set_item_altname("Idle Show After"));
    grp->append(ConfigItem::separator());
    grp->append(ConfigItem::heading("Keyboard Power LED"));
    grp->append(cfg->find_item(CFG_PWL_MODE)->set_item_altname("Power LED"));
    grp->append(cfg->find_item(CFG_PWL_SOURCE1)->set_item_altname("Output 1"));
    grp->append(cfg->find_item(CFG_PWL_COLOR1)->set_item_altname("Output 1 Color"));
    grp->append(cfg->find_item(CFG_PWL_SOURCE2)->set_item_altname("Output 2"));
    grp->append(cfg->find_item(CFG_PWL_COLOR2)->set_item_altname("Output 2 Color"));
    grp->append(cfg->find_item(CFG_PWL_BLINK)->set_item_altname("Track Blink"));
    grp->append(cfg->find_item(CFG_PWL_BLINK_COLOR)->set_item_altname("Track Blink Color"));
    grp->append(cfg->find_item(CFG_PWL_BRIGHT)->set_item_altname("LED Brightness"));
    grp->append(cfg->find_item(CFG_PWL_C64)->set_item_altname("C64 Override"));
    grp->append(ConfigItem::separator());
}
