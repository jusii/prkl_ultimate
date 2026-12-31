/*
 * power_led.h - what a custom power LED on the light board of the C64 Ultimate shows
 *
 * By Don Namron (pull request #5), first part of led_effects.h and bling_board.cc. The triggers
 * use no hardware, so they are also tested on a PC. GPL-3.0, like the firmware.
 */
#ifndef POWER_LED_H
#define POWER_LED_H

#include <stdint.h>

class ConfigStore;
class ConfigGroup;

// 0x21 was "Power LED Mode" in c64u-led-patch: do not use it
#define CFG_PWL_SOURCE1       0x22
#define CFG_PWL_COLOR1        0x23
#define CFG_PWL_SOURCE2       0x24
#define CFG_PWL_COLOR2        0x25
#define CFG_PWL_C64           0x26
#define CFG_PWL_BRIGHT        0x28
#define CFG_PWL_BLINK         0x29
#define CFG_PWL_BLINK_COLOR   0x2A

// What the power LED outputs can show: the options of the power LED header ("LED Select Top/Bot")
// in the same order, without "IRQ Line" and "!(IRQ Line)", which the firmware cannot read.
enum {
    PWL_ON = 0, PWL_OFF, PWL_A_PWR, PWL_AB_PWR, PWL_A_ACT, PWL_AB_ACT, PWL_A_PWR_XOR_ACT, PWL_USB, PWL_ANY,
    PWL_NOT_A_ACT, PWL_NOT_AB_ACT, PWL_NOT_USB, PWL_NOT_ANY, PWL_B_ACT, PWL_COUNT
};

struct pwl_state { bool a_power, b_power, a_active, b_active, usb, any; };

static inline bool pwl_lit(uint8_t trigger, const struct pwl_state *s)
{
    switch (trigger) {
    case PWL_ON:            return true;
    case PWL_A_PWR:         return s->a_power;
    case PWL_AB_PWR:        return s->a_power || s->b_power;
    case PWL_A_ACT:         return s->a_active;
    case PWL_AB_ACT:        return s->a_active || s->b_active;
    case PWL_A_PWR_XOR_ACT: return s->a_power != s->a_active;
    case PWL_USB:           return s->usb;
    case PWL_ANY:           return s->any;
    case PWL_NOT_A_ACT:     return !s->a_active;
    case PWL_NOT_AB_ACT:    return !(s->a_active || s->b_active);
    case PWL_NOT_USB:       return !s->usb;
    case PWL_NOT_ANY:       return !s->any;
    case PWL_B_ACT:         return s->b_active;
    }
    return false; // PWL_OFF
}

extern const char *pwl_sources[], *pwl_drives[], *pwl_blink_colors[]; // for the settings

class PowerLed
{
    volatile uint8_t source1, color1, source2, color2, blink, blink_color;
public:
    enum { DARK = -1, WHITE = 24 };

    void read_settings(ConfigStore *cfg);
    int  color(void); // now: DARK, one of the 24 colours, or WHITE

    static void setup_menu(ConfigGroup *grp, ConfigStore *cfg);
    static void update_menu(ConfigStore *cfg, bool custom, bool programmatic);
};

#endif
