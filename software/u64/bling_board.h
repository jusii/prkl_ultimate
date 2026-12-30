/*
 * bling_board.h
 *
 *  Created on: Jul 26, 2025
 *      Author: gideon
 *
 * This is basically a copy of led_strip.h/.cc, but with some different mappings and functions.
 */

#ifndef BLING_BOARD_H_
#define BLING_BOARD_H_

#include "FreeRTOS.h"
#include "queue.h"
#include "config.h"
#include "led_effects.h"

#define CFG_LED_MODE          0x01
#define CFG_LED_RED           0x02
#define CFG_LED_GREEN         0x03
#define CFG_LED_BLUE          0x04
#define CFG_LED_INTENSITY     0x05
#define CFG_LED_SIDSELECT     0x06
#define CFG_LED_FIXED_COLOR   0x07
#define CFG_LED_FIXED_TINT    0x08

#define CFG_LED_PATTERN       0x0B
#define CFG_LED_AUTOSID       0x0C
#define CFG_LED_RADIUS        0x20
#define CFG_PWL_MODE          0x21
#define CFG_PWL_SOURCE1       0x22
#define CFG_PWL_COLOR1        0x23
#define CFG_PWL_SOURCE2       0x24
#define CFG_PWL_COLOR2        0x25
#define CFG_PWL_C64           0x26
#define CFG_LED_SPLASH_COLORS 0x27
#define CFG_PWL_BRIGHT        0x28
#define CFG_PWL_BLINK         0x29
#define CFG_PWL_BLINK_COLOR   0x2A
#define CFG_FX_KEY            0x2B
// 0x2C, 0x33 and 0x34 were used by earlier test versions: do not use them again
#define CFG_FX_SID            0x2D
#define CFG_FX_TRACKER        0x2E
#define CFG_FX_TRACKER_COLOR  0x2F
#define CFG_FX_TRACKER_STYLE  0x30
#define CFG_FX_IDLE           0x31
#define CFG_FX_IDLE_AFTER     0x32
#define CFG_FX_PERSIST        0x35
#define CFG_FX_GLOW           0x36
#define CFG_FX_SID_STYLE      0x37
#define CFG_FX_SURFACE        0x38
#define CFG_FX_LAST           CFG_FX_SURFACE

#define LED_MAP       0xFC
#define LED_STARTADDR 0xFD
#define LED_INTENSITY 0xFE
#define LED_START     0xFF

typedef struct { uint8_t r, g, b; } RGB;
typedef enum {
    e_led_off = 0,
    e_led_fixed,
    e_led_sid,
    e_led_rainbow,
    e_led_rsparkle,
    e_led_default,
    e_led_programmatic,
    e_led_splash,
} led_mode_t;

class BlingBoard : public ConfigurableObject
{
    volatile led_mode_t mode;
    volatile uint8_t intensity, sidsel, pattern, autosid;
    volatile uint8_t hue, tint, offset, soft_start;
    volatile int speed;
    volatile uint8_t radius, splash_rainbow;
    volatile uint8_t fx_key, fx_sid, fx_tracker, fx_tracker_color, fx_sharp, fx_idle, fx_idle_after, fx_glow, fx_persist, fx_sid_style, fx_surface;
    volatile bool fx_changed;
    bool fx_head_lit; // the Drive Tracker's light, always at full brightness
    volatile uint8_t pwl_custom, pwl_source1, pwl_color1, pwl_source2, pwl_color2, pwl_c64, pwl_bright, pwl_blink, pwl_blink_color;
    // The hardware has one brightness for all LEDs. With a custom power LED it is set to the
    // brighter of the two settings, and the colours of the other are scaled down (256 = as is).
    uint8_t  level_max;
    uint16_t key_scale, power_scale, ring_scale;
    bool     shift_lock_lit;
    uint8_t  ring[84*3]; // the colours in the ring before scaling
    // LED 70 70 in the shifting patterns: the ring position it reads while held,
    // and the map entry the pattern itself gave it
    volatile uint8_t power_pos, led70_entry;
    volatile bool power_mapped;

    int model;
    QueueHandle_t key_queue;

    static uint8_t irq_handler(void *context);
    static void task(void *);
    void run(void);
    static int hot_effectuate(ConfigItem *item);
    void setup_config_menu(void);
    void play_boot_pattern(void);
    void boot_pattern_starlight(void);
    void boot_pattern_founders(void);
    void update_menu(void);

    void MapDirect(void);
    void MapSingleColor(void);
    void MapLeftToRight(void);
    void MapRightToLeft(void);
    void MapFromCenter(void);
    void MapCircular1(void);
    void MapCircular2(void);
    void ClearColors(void);
    void ShiftInColor(RGB &color);
    void ConfigurePattern(void);
    RGB  FxColor(int color);
    void FillFxSettings(struct fx_settings *s);
    RGB  PowerLedColor(void);
    void WritePowerLed(int at);
    void MapPowerLed(uint8_t pos);
    void HoldPowerLed(void);
    RGB  PowerLedOut(void);
    void UpdateLevels(void);
public:
    BlingBoard();
    void effectuate_settings(void);
};

#endif /* BLING_BOARD_H_ */
