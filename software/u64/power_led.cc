/*
 * power_led.cc - what a custom power LED on the light board of the C64 Ultimate shows
 *
 * By Don Namron (pull request #5), first part of bling_board.cc.
 */

#include "power_led.h"
#include "FreeRTOS.h"
#include "task.h"
#include "itu.h"
#include "activity_led.h"
#include "c1541.h"
#include "config.h"

const char *pwl_drives[] = { "Off", "Drive A", "Drive B", "Drive A + B" };
// the firmware's colours and one more
const char *pwl_blink_colors[] = { "Red", "Scarlet", "Orange", "Amber", "Yellow", "Lemon-Lime", "Chartreuse",
                                   "Lime", "Green", "Jade", "Spring Green", "Aquamarine", "Cyan", "Deep Sky Blue",
                                   "Azure", "Royal Blue", "Blue", "Indigo", "Violet", "Purple", "Magenta",
                                   "Fuchsia", "Rose", "Cerise", "White", "Black (Off)" };
// The power LED header's options without the two for the IRQ line; order as in power_led.h
const char *pwl_sources[] = { "On", "Off", "Drive A Pwr", "DrvAPwr + DrvBPwr", "Drive A Act", "DrvAAct + DrvBAct",
                              "DrvAPwr ^ DrvAAct", "USB Activity", "Any Activity", "!(DrvAAct)", "!(DrvAAct+DrvBAct)",
                              "!(USB Act)", "!(Any Act)", "Drive B Act" };

void PowerLed :: read_settings(ConfigStore *cfg)
{
    source1     = cfg->get_value(CFG_PWL_SOURCE1);
    color1      = cfg->get_value(CFG_PWL_COLOR1);
    source2     = cfg->get_value(CFG_PWL_SOURCE2);
    color2      = cfg->get_value(CFG_PWL_COLOR2);
    blink       = cfg->get_value(CFG_PWL_BLINK);
    blink_color = cfg->get_value(CFG_PWL_BLINK_COLOR);
}

// An activity LED stays lit for 50 ms, as the power LED header does it
static bool stretched(volatile uint8_t &active, volatile uint8_t &touched, TickType_t now, TickType_t &time, bool &on)
{
    if (active || touched) {
        touched = 0;
        time = now;
        on = true;
    } else if ((now - time) >= (50 / portTICK_PERIOD_MS)) {
        on = false;
    }
    return on;
}

// Key LED 2 covers key LED 1 while it is lit.
int PowerLed :: color(void)
{
    static TickType_t usb_time, printer_time;
    static bool usb_on, printer_on;

    TickType_t now = xTaskGetTickCount();
    stretched(led_usb_active, led_usb_touched, now, usb_time, usb_on);
    stretched(led_printer_active, led_printer_touched, now, printer_time, printer_on);

    uint8_t a = c1541_A ? c1541_A->get_led_status() : 0;
    uint8_t b = c1541_B ? c1541_B->get_led_status() : 0;
    struct pwl_state s = { (a & 1) != 0, (b & 1) != 0, (a & 2) != 0, (b & 2) != 0, usb_on, usb_on || printer_on };
    int color = DARK;
    if (pwl_lit(source2, &s)) {
        color = color2;
    } else if (pwl_lit(source1, &s)) {
        color = color1;
    }
    // each step of the head shows for 120 ms, so a long seek stays lit
    static uint8_t last_track[2] = { 0xFF, 0xFF };
    static TickType_t step_time;
    static bool stepped;
    C1541 *drives[2] = { c1541_A, c1541_B };
    for (int i = 0; i < 2; i++) {
        uint8_t track = (drives[i] && drives[i]->get_drive_power()) ? drives[i]->get_led_track() : 0xFF;
        if ((track != last_track[i]) && (track != 0xFF) && (last_track[i] != 0xFF) && (blink & (1 << i)) &&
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
        color = blink_color;
    }
    return (color > WHITE) ? (int)DARK : color; // Track Blink's "Black (Off)"
}

void PowerLed :: setup_menu(ConfigGroup *grp, ConfigStore *cfg)
{
    grp->append(cfg->find_item(CFG_PWL_SOURCE1)->set_item_altname("Key LED 1"));
    grp->append(cfg->find_item(CFG_PWL_COLOR1)->set_item_altname("Key LED 1 Color"));
    grp->append(cfg->find_item(CFG_PWL_SOURCE2)->set_item_altname("Key LED 2"));
    grp->append(cfg->find_item(CFG_PWL_COLOR2)->set_item_altname("Key LED 2 Color"));
    grp->append(cfg->find_item(CFG_PWL_BLINK)->set_item_altname("Track Blink"));
    grp->append(cfg->find_item(CFG_PWL_BLINK_COLOR)->set_item_altname("Track Blink Color"));
    grp->append(cfg->find_item(CFG_PWL_BRIGHT)->set_item_altname("LED Brightness"));
    grp->append(cfg->find_item(CFG_PWL_C64)->set_item_altname("C64 Override"));
}

void PowerLed :: update_menu(ConfigStore *cfg, bool custom, bool programmatic)
{
    static const uint8_t ids[] = { CFG_PWL_SOURCE1, CFG_PWL_COLOR1, CFG_PWL_SOURCE2, CFG_PWL_COLOR2,
                                   CFG_PWL_BLINK, CFG_PWL_BLINK_COLOR, CFG_PWL_BRIGHT, CFG_PWL_C64 };
    for (unsigned i = 0; i < sizeof(ids); i++) {
        cfg->find_item(ids[i])->setShown(custom);
    }
    cfg->find_item(CFG_PWL_BLINK_COLOR)->setEnabled(cfg->get_value(CFG_PWL_BLINK) != 0);
    cfg->find_item(CFG_PWL_C64)->setEnabled(programmatic);
}
