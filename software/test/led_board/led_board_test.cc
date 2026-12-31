/*
 * led_board_test.cc
 *
 * Host test of the light board code of the C64 Ultimate (u64/bling_board.cc), with the real
 * config.cc. The LED registers are replaced by an object that writes down every access.
 *
 * 1. With "Lighting Effects" off, every write is the one that the firmware before the effects
 *    made. golden.inc holds a checksum per case of what bling_board.cc of prkl-next 6328adeb
 *    wrote; "make golden BLING=<that file>" makes it again.
 * 2. With it off, no code of the effects or of the custom power LED runs, and a stored
 *    "Effects" or "Custom" counts as the default. It is back when the switch is on.
 */
#include <vector> // before integer.h defines max()
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include "config.h"
#include "FreeRTOS.h"

extern "C" void outbyte(int c) { }

// ---------------------------------------------------------------- the hardware
static uint32_t log_sum;
static int log_writes;
static void note(int what, int value)
{
    log_sum = (log_sum ^ (uint32_t)what) * 16777619u;
    log_sum = (log_sum ^ (uint32_t)value) * 16777619u;
}

struct Reg {
    static uint8_t mem[2][256]; // colours, and the map
    int n;
    uint8_t &cell(void) const { return mem[(mem[0][0xFC] & 1) && (n < 0xF9)][n]; }
    operator uint8_t() const { return cell(); }
    int operator=(int v) { note(n, v & 0xFF); log_writes++; cell() = (uint8_t)v; return v; }
    int operator=(const Reg &r) { return *this = (int)(uint8_t)r; }
    Reg(int i) : n(i) { }
    Reg(const Reg &r) : n(r.n) { }
};
uint8_t Reg::mem[2][256];
struct Regs { Reg operator[](int i) const { return Reg(i); } };
static const Regs led_registers = {};

volatile uint8_t hw_rx[4], hw_voice[32], hw_glyph[512], hw_vic_split;
static int effects_used; // the Makefile puts a count into effects(), the only way to them

#include "bling_board_under_test.inc"
#include "c1541.h"

const char *fixed_colors[25] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
                                 "15", "16", "17", "18", "19", "20", "21", "22", "23", "White" };
const char *color_tints[] = { "Pure", "Bright", "Pastel", "Whisper" };
static U64Config machine;
U64Config *u64_configurator = &machine;
static C1541 drive_a, drive_b;
C1541 *c1541_A = &drive_a, *c1541_B = &drive_b;
volatile uint8_t led_usb_active, led_usb_touched, led_printer_active, led_printer_touched;

// ---------------------------------------------------------------- time, keys and music
static jmp_buf done; // run() never returns
static TickType_t ticks;
static int frame, frames;
static std::vector<uint8_t> keys;
static void (*at_frame)(int frame);
static ConfigStore *settings;

TickType_t xTaskGetTickCount(void) { return ticks; }
void vTaskDelay(TickType_t t) { ticks += t; note(0x1000, t); }
BaseType_t xQueueSend(QueueHandle_t, const uint8_t *item, TickType_t) { keys.push_back(*item); return pdTRUE; }
BaseType_t xQueueReceive(QueueHandle_t, uint8_t *item, TickType_t wait)
{
    note(0x1001, wait); // the speed counts as well
    note(0x1002, hw_glyph[511]);
    note(0x1003, hw_vic_split);
    if (++frame >= frames) {
        longjmp(done, 1);
    }
    if (at_frame) {
        at_frame(frame);
    }
    if (keys.size()) {
        *item = keys[0];
        keys.erase(keys.begin());
        return pdTRUE;
    }
    ticks += wait;
    return pdFALSE;
}

static int checks, failed;
static void check(bool ok, const char *what)
{
    checks++;
    if (!ok) {
        failed++;
    }
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static void set(int id, int value) { settings->find_item(id)->setValue(value); }
static void apply(void) { settings->at_close_config(); }

static void run(BlingBoard *b, int n, void (*script)(int))
{
    frame = 0;
    frames = n;
    at_frame = script;
    keys.clear();
    b->offset = 0; // as after power-on
    ticks = 1000;
    memset(Reg::mem, 0, sizeof(Reg::mem));
    memset((void *)hw_voice, 0, sizeof(hw_voice));
    memset((void *)hw_rx, 0, sizeof(hw_rx));
    hw_glyph[511] = hw_vic_split = 0;
    log_sum = 2166136261u;
    log_writes = 0;
    if (!setjmp(done)) {
        b->run();
    }
}

// ---------------------------------------------------------------- 1: the same writes
static int next_mode, next_power;
static void play(int f)
{
    // music comes and goes; it is over long enough for the timeout of Music Detect
    bool music = (f > 60) && (f < 100);
    for (int i = 0; i < 32; i++) {
        hw_voice[i] = music ? (uint8_t)(f * 7 + i * 31) : 0;
    }
    if ((f == 20) || (f == 90)) { // SHIFT LOCK down
        hw_rx[2] = 2;
        keys.push_back(0x41);
    }
    if ((f == 35) || (f == 130)) {
        hw_rx[2] = 0;
        keys.push_back(0x41);
    }
    if (f % 11 == 0) {
        keys.push_back(f & 0x3F);
    }
    if (f == 40) { // the drives work, with nothing to show for it
        drive_a.status = 3;
        led_usb_touched = 1;
    }
    drive_a.track = f & 63;
    if (f == 760) {
        set(CFG_LED_POWER, next_power);
        apply();
    }
    if (f == 800) {
        set(CFG_LED_MODE, next_mode);
        apply();
    }
    if (f == 830) {
        set(CFG_LED_INTENSITY, 9);
        set(CFG_LED_FIXED_COLOR, 3);
        apply();
    }
}

static std::vector<uint32_t> play_all(BlingBoard *b)
{
    std::vector<uint32_t> sums;
    for (int model = 0; model < 3; model++)
    for (int mode = 0; mode < 7; mode++)
    for (int pattern = 0; pattern < 5; pattern++)
    for (int power = 0; power < 3; power++)
    for (int autosid = 0; autosid < 2; autosid++) {
        machine.model = model;
        set(CFG_LED_MODE, mode);
        set(CFG_LED_PATTERN, pattern);
        set(CFG_LED_POWER, power);
        set(CFG_LED_AUTOSID, autosid);
        set(CFG_LED_INTENSITY, 20 + pattern);
        set(CFG_LED_FIXED_COLOR, (mode * 5 + pattern * 3 + power) % 25);
        set(CFG_LED_FIXED_TINT, pattern & 3);
        set(CFG_LED_SIDSELECT, model * 2);
        next_mode = (mode + 1 + pattern) % 7;
        next_power = (power + 1) % 3;
        run(b, 900, play);
        sums.push_back(log_sum);
    }
    return sums;
}

#ifndef MAKE_GOLDEN
static const uint32_t golden[] = {
#include "golden.inc"
};

// ---------------------------------------------------------------- 2: the switch
static int stored(int id) { return settings->find_item(id)->getValue(); }
static int in_use(int id) { return settings->find_item(id)->valueInUse(); }
static uint8_t red70, green70, blue70;
static void see(int f)
{
    if (f == frames - 1) { // LED 70 through the map, which counts from the start of the ring
        uint8_t *m = &Reg::mem[1][210];
        int from = Reg::mem[0][LED_STARTADDR];
        green70 = Reg::mem[0][(from + m[0]) % RING_BYTES];
        red70   = Reg::mem[0][(from + m[1]) % RING_BYTES];
        blue70  = Reg::mem[0][(from + m[2]) % RING_BYTES];
    }
}
static void typing(int f)
{
    if (f % 9 == 0) keys.push_back(f & 0x3F);
    drive_a.track = f & 63;
}
static void off_midway(int f)
{
    typing(f);
    if (f == 100) {
        effects_used = drive_a.asked = 0;
        set(CFG_LED_EFFECTS, 0);
        apply();
    }
}
static bool lights_kept;
static void flip_programmatic(int f) // a C64 program has set the lights, and the switch goes on and off
{
    if (f == 50) {
        for (int i = 0; i < 210; i++) Reg::mem[0][i] = 77;
    }
    if ((f == 60) || (f == 80)) {
        set(CFG_LED_EFFECTS, f == 60);
        apply();
    }
    if ((f == 70) || (f == 90)) {
        for (int i = 0; i < 210; i++) lights_kept = lights_kept && (Reg::mem[0][i] == 77);
    }
}
static bool listed(int id, const char *label)
{
    IndexedList<ConfigSetting *> list(8, NULL);
    settings->find_item(id)->fetch_possible_settings(list);
    for (int i = 0; i < list.get_elements(); i++) {
        if (!strcmp(list[i]->setting_name.c_str(), label)) return true;
    }
    return false;
}
static int shown_items(void)
{
    int n = 0;
    for (int id = 1; id < 0x40; id++) {
        ConfigItem *it = settings->find_item(id);
        if (it && it->isShown()) n++;
    }
    return n;
}

static void test_switch(BlingBoard *b)
{
    machine.model = 1;
    int before = shown_items();
    check(before == 9, "off: the menu has the eight old settings and the switch");
    check(!listed(CFG_LED_MODE, "Effects") && !listed(CFG_LED_POWER, "Custom"), "off: Effects and Custom are not offered");

    // On changes no light by itself
    set(CFG_LED_MODE, e_led_rainbow);
    set(CFG_LED_POWER, POWER_LED_RED);
    set(CFG_LED_PATTERN, 1);
    run(b, 300, typing);
    uint32_t off = log_sum;
    set(CFG_LED_EFFECTS, 1);
    run(b, 300, typing);
    check(log_sum == off, "on: with an old mode and a red power LED every write is the same as off");
    check(listed(CFG_LED_MODE, "Effects") && listed(CFG_LED_POWER, "Custom"), "on: Effects and Custom are offered");
    check(shown_items() == before + 13, "on: the settings of the effects are shown, those of Custom are not");

    set(CFG_LED_EFFECTS, 0);
    set(CFG_LED_MODE, e_led_programmatic);
    lights_kept = true;
    run(b, 100, flip_programmatic);
    check(lights_kept, "on and off in Programmatic: the lights a program has set stay");
    set(CFG_LED_EFFECTS, 1);

    set(CFG_LED_MODE, e_led_effects);
    set(CFG_LED_POWER, POWER_LED_CUSTOM);
    check(shown_items() == before + 21, "Custom: its settings are shown");
    drive_a.status = 3;
    effects_used = drive_a.asked = 0;
    run(b, 300, typing);
    check(effects_used && drive_a.asked, "on: Effects and Custom run");

    set(CFG_LED_EFFECTS, 0);
    check((stored(CFG_LED_MODE) == e_led_effects) && (stored(CFG_LED_POWER) == POWER_LED_CUSTOM), "off: both stay stored");
    check((in_use(CFG_LED_MODE) == e_led_default) && (in_use(CFG_LED_POWER) == POWER_LED_FOLLOW), "off: they count as Default and Follow lighting");
    check(shown_items() == before, "off: the menu is the old one again");
    effects_used = drive_a.asked = 0;
    run(b, 300, typing);
    uint32_t fallen_back = log_sum;
    check(!effects_used && !drive_a.asked, "off: nothing of them runs, also when they are stored");
    set(CFG_LED_MODE, e_led_default);
    set(CFG_LED_POWER, POWER_LED_FOLLOW);
    run(b, 300, typing);
    check(log_sum == fallen_back, "off: the lights are those of Default and Follow lighting");

    set(CFG_LED_MODE, e_led_effects);
    set(CFG_LED_POWER, POWER_LED_CUSTOM);
    set(CFG_LED_EFFECTS, 1);
    effects_used = 0;
    run(b, 300, typing);
    check(effects_used && (in_use(CFG_LED_POWER) == POWER_LED_CUSTOM), "on again: both are back");

    set(CFG_LED_MODE, e_led_effects);
    run(b, 200, off_midway);
    check(!effects_used && !drive_a.asked, "off in the middle of an effect: nothing of it runs from then on");
    check(b->mode != e_led_effects, "off in the middle of an effect: the mode is another one");

    // Green and Red in every mode that draws the power LED, switch on and off
    bool ok = true;
    for (int on = 0; on < 2; on++)
    for (int mode = 0; mode < 8; mode++) {
        if ((mode == e_led_programmatic) || ((mode == e_led_effects) && !on)) continue;
        set(CFG_LED_EFFECTS, on);
        set(CFG_LED_MODE, mode);
        set(CFG_LED_INTENSITY, 31);
        set(CFG_LED_POWER, POWER_LED_GREEN);
        run(b, 200, see);
        bool good = green70 && !red70 && !blue70;
        set(CFG_LED_POWER, POWER_LED_RED);
        run(b, 200, see);
        good = good && red70 && !green70 && !blue70;
        if (!good) printf("     mode %d, switch %d: %d %d %d\n", mode, on, red70, green70, blue70);
        ok = ok && good;
    }
    check(ok, "Green and Red show in every mode, with the switch on and off");
}
#endif

int main()
{
    BlingBoard *b = new BlingBoard();
    settings = b->cfg;
    std::vector<uint32_t> sums = play_all(b);
#ifdef MAKE_GOLDEN
    for (size_t i = 0; i < sums.size(); i++) {
        fprintf(stderr, "0x%08X,%s", sums[i], ((i % 8) == 7) || (i + 1 == sums.size()) ? "\n" : " ");
    }
    return 0;
#else
    size_t same = 0, wanted = sizeof(golden) / sizeof(golden[0]);
    for (size_t i = 0; (i < sums.size()) && (i < wanted); i++) {
        if (sums[i] == golden[i]) same++;
        else if (same == i) printf("     first other case: %d\n", (int)i);
    }
    printf("%d of %d cases write the same\n", (int)same, (int)sums.size());
    check((same == sums.size()) && (same == wanted), "off: every write to the LEDs is the one of prkl-next 6328adeb");
    check(!effects_used && !drive_a.asked, "off: no code of the effects or of the custom power LED ran");
    test_switch(b);
    printf("\n%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
#endif
}
