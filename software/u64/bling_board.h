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
#define CFG_LED_POWER         0x0D

#define POWER_LED_FOLLOW      0
#define POWER_LED_GREEN       1
#define POWER_LED_RED         2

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
} led_mode_t;

class BlingBoard : public ConfigurableObject
{
    volatile led_mode_t mode;
    volatile uint8_t intensity, sidsel, pattern, autosid;
    volatile uint8_t hue, tint, offset, soft_start;
    volatile uint8_t power;
    // LED 70 in the shifting patterns: the ring position it reads while held,
    // and the map entry the pattern itself gave it
    volatile uint8_t power_pos, led70_entry;
    volatile bool power_mapped;
    volatile int speed;

    int model;
    QueueHandle_t key_queue;

    static uint8_t irq_handler(void *context);
    static void task(void *);
    void run(void);
    static int hot_effectuate(ConfigItem *item);
    static int hot_power_led(ConfigItem *item);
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
    void MapPowerLed(uint8_t pos);
    void HoldPowerLed(bool scaled);
public:
    BlingBoard();
    void effectuate_settings(void);
};

#endif /* BLING_BOARD_H_ */
