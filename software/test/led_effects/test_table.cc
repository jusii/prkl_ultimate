// test_table.cc - the effects through their tables (software/u64/led_effects.h) draw the same frames
// as Don Namron's original (original/led_effects.h, pull request #5, commit 6023c0f0), byte for byte
//
// Both get the same keys, music, drive heads, settings and times. After every frame the lights, the
// random number generator and what the firmware asks about must be equal.
//   Part 1: every key effect with every idle show and every SID style (and SID notes off), each with
//           several sets of the other settings.
//   Part 2: the settings change while everything runs, at any moment.
// When an effect is changed or added on purpose, the original no longer holds for it: leave it out of
// both parts here (KEPT_EFFECTS, KEPT_SHOWS), and the rest is still held to the original.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define private public
#define class struct
namespace original {
#include "original/led_effects.h"
}
#undef LED_EFFECTS_H
namespace table {
#include "led_effects.h"
}
#undef private
#undef class

enum { KEPT_EFFECTS = original::FX_KEY_OFF + 1, KEPT_SHOWS = original::FX_IDLE_FLIES + 1, STYLES = 4, SETS = 3 };
static const char *style_name[STYLES] = { "SID off", "Splashes", "Stage Lights", "Music Ink" };

static uint32_t state;
static uint32_t rnd(uint32_t n) { state = state * 1664525u + 1013904223u; return (uint32_t)(((uint64_t)state * n) >> 32); }

struct t_seen { uint32_t frames, lit, show, music, head, wipe; };

static original::KeyEffects was;
static table::KeyEffects now;
static table::fx_settings now_settings;
static table::fx_input now_input;

static void same_settings(const original::fx_settings &s)
{
    static_assert(sizeof(s) == sizeof(now_settings), "fx_settings differ");
    memcpy(&now_settings, &s, sizeof(s));
}

static void some_settings(original::fx_settings *s) // all but key effect, idle show and SID style
{
    s->radius = (uint8_t)(1 + rnd(17));
    s->tracker = (uint8_t)rnd(4);
    s->sharp = rnd(2);
    s->rainbow = rnd(2);
    s->hue = (uint16_t)rnd(768);
    s->ink_hue = (uint16_t)rnd(768);
    s->idle_ms = 400 + rnd(1200);
    s->glow_type = (uint8_t)rnd(5);
    s->fade = (uint16_t)(1310720 / (500u << rnd(5)));
    uint8_t *c = (uint8_t *)&s->main;
    for (unsigned i = 0; i < sizeof(s->main); i++) c[i] = (uint8_t)rnd(256);
    for (int i = 0; i < 6; i++) s->sid_hue[i] = (uint16_t)rnd(768);
    c = (uint8_t *)s->metal; for (unsigned i = 0; i < sizeof(s->metal); i++) c[i] = (uint8_t)rnd(256);
    c = (uint8_t *)s->wheel; for (unsigned i = 0; i < sizeof(s->wheel); i++) c[i] = (uint8_t)rnd(256);
    c = (uint8_t *)s->voice; for (unsigned i = 0; i < sizeof(s->voice); i++) c[i] = (uint8_t)rnd(256);
    c = (uint8_t *)s->head;  for (unsigned i = 0; i < sizeof(s->head); i++) c[i] = (uint8_t)rnd(256);
}

static void set_style(original::fx_settings *s, int style)
{
    s->sid = style != 0;
    s->sid_style = (uint8_t)(style ? style - 1 : rnd(3));
}

// What happens in a stretch of time
enum { KEYS = 1, HOLD = 2, MUSIC = 4, SECOND = 8, HUM = 16, DRIVES = 32 }; // HUM: sound without new notes, so a show can run beside it
static const struct { int frames, what; } script[] = {
    { 90, KEYS }, { 160, 0 }, { 30, KEYS }, { 90, KEYS | MUSIC }, { 60, MUSIC | SECOND }, { 160, HUM },
    { 70, DRIVES }, { 40, KEYS | DRIVES | MUSIC }, { 90, HOLD }, { 260, 0 }, { 40, KEYS | HOLD }, { 60, 0 },
};

static uint8_t held[4];
static int notes[6];

static bool frame(int what, const original::fx_settings &s, struct t_seen *seen)
{
    original::fx_input in;
    memset(&in, 0, sizeof(in));
    int presses = (what & KEYS) ? (int)rnd(3) : ((what & HOLD) && !rnd(8)) ? 1 : 0;
    for (int i = 0; i < presses; i++) {
        uint8_t code = (uint8_t)(!rnd(40) ? rnd(256) : rnd(66)); // now and then any byte
        was.key(code, &s);
        now.key(code, &now_settings);
        int h = (int)rnd(4);
        if (!(what & HOLD) || !rnd(3)) {
            was.key(held[h] | 0x80, &s);
            now.key(held[h] | 0x80, &now_settings);
        }
        held[h] = code & 0x7F;
    }
    if (!(what & (KEYS | HOLD))) {
        was.key(FX_CODE_ALL_UP, &s);
        now.key(FX_CODE_ALL_UP, &now_settings);
    }
    for (int v = 0; v < 6; v++) {
        if (what & MUSIC) {
            if (!rnd(12)) notes[v] = 40 + (int)rnd(216);
            else if (notes[v] > 6) notes[v] -= (int)rnd(12);
            if (notes[v] < 0) notes[v] = 0;
            in.env[v] = (uint8_t)notes[((v >= 3) && !(what & SECOND)) ? v - 3 : v];
        } else if (what & HUM) {
            in.env[v] = (uint8_t)(12 + rnd(6));
        }
    }
    for (int d = 0; d < 2; d++) {
        in.drive[d].on = (what & DRIVES) && rnd(20);
        in.drive[d].type = (uint8_t)((s.radius + d) % 3);
        in.drive[d].pos = (uint8_t)rnd(84);
        in.drive[d].side = (uint8_t)rnd(2);
    }
    static_assert(sizeof(in) == sizeof(now_input), "fx_input differ");
    memcpy(&now_input, &in, sizeof(in));
    static const uint16_t odd[6] = { 0, 5, 15, 35, 100, 260 };
    uint32_t ms = rnd(6) ? 20 : odd[rnd(6)], scale = rnd(4) ? 256 : rnd(257);
    was.advance(ms, &in, &s);
    now.advance(ms, &now_input, &now_settings);
    original::fx_rgb a[FX_LEDS];
    table::fx_rgb b[FX_LEDS];
    memset(a, 0xA5, sizeof(a)); // the power LED's place is left alone
    memset(b, 0xA5, sizeof(b));
    was.render(a, &s, scale);
    now.render(b, &now_settings, scale);
    seen->frames++;
    for (int i = 0; i < FX_KEYS; i++) if (a[i].r | a[i].g | a[i].b) { seen->lit++; break; }
    seen->show  += was.showing();
    seen->music += was.music_on != 0;
    seen->head  += was.head_lit();
    seen->wipe  += was.wiping;
    return !memcmp(a, b, sizeof(a)) && (was.seed == now.seed) && (was.quiet == now.quiet) &&
           (was.showing() == now.showing()) && (was.head_lit() == now.head_lit());
}

static int every_combination(void)
{
    int failed = 0;
    uint32_t frames = 0;
    original::fx_settings s;
    int combinations = 0;
    struct t_seen all[STYLES];
    memset(all, 0, sizeof(all));
    for (int effect = 0; effect < KEPT_EFFECTS; effect++) {
        for (int idle = 0; idle < KEPT_SHOWS; idle++) {
            for (int style = 0; style < STYLES; style++) {
                struct t_seen seen;
                memset(&seen, 0, sizeof(seen));
                bool same = true;
                for (int set = 0; same && (set < SETS); set++) {
                    state = 1 + set + 10 * (style + 10 * (idle + 100 * effect));
                    memset(&s, 0, sizeof(s));
                    some_settings(&s);
                    s.tracker = (uint8_t)(1 + set % 3); // drive A, B, both
                    s.key_effect = (uint8_t)effect;
                    s.idle_show = (uint8_t)idle;
                    set_style(&s, style);
                    same_settings(s);
                    was.clear();
                    now.clear();
                    memset(notes, 0, sizeof(notes));
                    for (unsigned p = 0; same && (p < sizeof(script) / sizeof(script[0])); p++) {
                        for (int f = 0; same && (f < script[p].frames); f++) {
                            same = frame(script[p].what, s, &seen);
                            if (!same) printf("FAIL %s, idle show %s, %s, set %d: stretch %u, frame %d\n", now.effect_name(effect),
                                              now.show_name(idle), style_name[style], set, p, f);
                        }
                    }
                }
                combinations++;
                frames += seen.frames;
                // the comparison means nothing if what it is about never happened
                bool shows = idle || was.base_show(effect), happened = (seen.show != 0) == shows;
                happened = happened && seen.head && ((style < 2) || seen.music) && (seen.lit > seen.frames / 20);
                if (shows && idle) happened = happened && (was.base_show(effect) == idle || seen.wipe);
                if (!happened) printf("FAIL %s, idle show %s, %s: not everything ran (show %u, music %u, heads %u, lit %u)\n",
                                      now.effect_name(effect), now.show_name(idle), style_name[style], seen.show, seen.music, seen.head, seen.lit);
                if (!same || !happened) failed++;
                all[style].frames += seen.frames; all[style].lit += seen.lit; all[style].show += seen.show;
                all[style].music += seen.music; all[style].head += seen.head; all[style].wipe += seen.wipe;
            }
        }
    }
    printf("%d combinations (%d key effects, %d idle shows, SID off and %d styles), %d sets of other settings each: %u frames\n",
           combinations, KEPT_EFFECTS, KEPT_SHOWS, STYLES - 1, SETS, frames);
    for (int i = 0; i < STYLES; i++) {
        printf("  %-12s %u frames: lit %u, idle show %u (cleared by a key %u), music %u, drive heads %u\n", style_name[i],
               all[i].frames, all[i].lit, all[i].show, all[i].wipe, all[i].music, all[i].head);
    }
    return failed;
}

static int changing_settings(void)
{
    int failed = 0;
    original::fx_settings s;
    static bool passed[KEPT_EFFECTS][KEPT_EFFECTS];
    struct t_seen seen;
    memset(&seen, 0, sizeof(seen));
    int changes = 0, ways = 0;
    for (int run = 0; run < 400; run++) {
        state = 77777 + run;
        memset(&s, 0, sizeof(s));
        some_settings(&s);
        s.key_effect = (uint8_t)rnd(KEPT_EFFECTS);
        was.clear();
        now.clear();
        int what = 0;
        bool same = true;
        for (int f = 0; same && (f < 2500); f++) {
            if (!rnd(40)) what = (int)rnd(2) * (int)rnd(64);
            if (!rnd(60)) {
                int before = s.key_effect;
                if (!rnd(4)) some_settings(&s);
                if (rnd(4))  s.key_effect = (uint8_t)rnd(KEPT_EFFECTS);
                if (rnd(2))  s.idle_show = (uint8_t)rnd(KEPT_SHOWS);
                if (rnd(2))  set_style(&s, (int)rnd(STYLES));
                passed[before][s.key_effect] = true;
                changes++;
            }
            if (!rnd(1500)) { was.clear(); now.clear(); }
            same_settings(s);
            same = frame(what, s, &seen);
            if (!same) printf("FAIL settings that change, run %d, frame %d: %s, idle show %s, SID %d style %d\n", run, f,
                              now.effect_name(s.key_effect), now.show_name(s.idle_show), s.sid, s.sid_style);
        }
        if (!same) failed++;
    }
    for (int a = 0; a < KEPT_EFFECTS; a++) for (int b = 0; b < KEPT_EFFECTS; b++) ways += passed[a][b];
    if (ways != KEPT_EFFECTS * KEPT_EFFECTS) { printf("FAIL only %d changes from one key effect to another ran\n", ways); failed++; }
    printf("%d changes of settings while it runs, all %d from one key effect to another: %u frames (lit %u, idle show %u, music %u, drive heads %u)\n",
           changes, ways, seen.frames, seen.lit, seen.show, seen.music, seen.head);

    return failed;
}

// test_table [1|2]: one part, or both
int main(int argc, char **argv)
{
    int failed = 0;
    char part = (argc > 1) ? argv[1][0] : 0;
    if (part != '2') failed += every_combination();
    if (part != '1') failed += changing_settings();
    printf("tables against the original%s%s: %d failed\n", part ? ", part " : "", part ? argv[1] : "", failed);
    return failed ? 1 : 0;
}
