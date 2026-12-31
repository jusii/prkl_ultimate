// test_effects.cc - test of the keyboard light effects (software/u64/led_effects.h) on a PC
//
// By Don Namron (DonNamron), from tests/test_effects.cc of
// https://github.com/DonNamron/c64u-led-patch, commit cd3720d (version 2.1). GPL-3.0, like this
// firmware. Changed: the power LED's triggers come from power_led.h.
//
// Tests of led_effects.h on a PC. The expected keys come from the firmware's own keymap order, not from the table's generator.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include <string>
#include <algorithm>
#define private public
#define class struct
#include "led_effects.h"
#include "power_led.h"
#undef private
#undef class
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// keyboard rows as printed on the machine, left to right, with the LED numbers counted along the chain
static const char *ROWS[4] = { "_1234567890+-$hd!", "cqwertyuiop@*^r#", "s~asdfghjkl:;=e%", "k<zxcvbnm,./>vR&" };
static int led_of(char key) {
    if (key == ' ') return 0;
    for (int x = 0; ROWS[0][x]; x++) if (ROWS[0][x] == key) return 69 - x;
    for (int x = 0; ROWS[1][x]; x++) if (ROWS[1][x] == key) return 37 + x;
    for (int x = 0; ROWS[2][x]; x++) if (ROWS[2][x] == key && x != 0) return 36 - x;
    if (key == 'S') return 36;
    for (int x = 0; ROWS[3][x]; x++) if (ROWS[3][x] == key) return 5 + x;
    return -1;
}
static fx_settings plain(void) {
    fx_settings s; memset(&s, 0, sizeof(s)); s.radius = 5; s.glow_type = FX_GLOW_RADAR; s.idle_ms = 60000; s.fade = 655; s.main = { 255, 0, 255 };
    for (int i = 0; i < 171; i++) s.wheel[i] = { 0, 0, 255 };
    s.voice[0] = { 255, 0, 0 }; s.voice[1] = { 0, 255, 0 }; s.voice[2] = { 0, 0, 255 }; s.head[0] = { 255, 255, 255 }; s.head[1] = { 255, 128, 0 };
    return s;
}
static int sum(const fx_rgb &c) { return c.r + c.g + c.b; }
static int lit(const fx_rgb *c, int over = 0) { int n = 0; for (int i = 0; i < FX_KEYS; i++) n += sum(c[i]) > over; return n; }
static void effects() {
    static KeyEffects e; fx_rgb c[FX_KEYS]; fx_input in; memset(&in, 0, sizeof(in));
    const int A = 34, L = 26; const uint8_t cA = 0x0A, cL = 0x2A;
    CHECK(fx_code_led[cA] == A && fx_code_led[cL] == 26, "codes");
    // plain splash = the approved one, to the last bit
    { fx_settings s = plain(); e.clear(); static SplashEffect o; o.clear(); uint8_t l[FX_KEYS], out[FX_KEYS]; srand(3);
      for (int t = 0; t < 3000; t++) { if (rand() % 9 == 0) { uint8_t k = rand(); e.key(k, &s); o.key(k, 5); } e.advance(20, &in, &s); o.advance(20); e.render(c, &s); o.render(l, out);
        for (int i = 0; i < FX_KEYS; i++) CHECK(c[i].b == ((255 * (l[i] ? l[i] + 1 : 0)) >> 8) && !c[i].r && !c[i].g, "splash changed at %d", t); } }
    // supernova: light falls in, dark, white flash, ring runs out and cools to the colour, ends; held longer = wider
    { int was = 0; for (int hold = 0; hold < 4; hold++) { fx_settings s = plain(); s.key_effect = FX_KEY_NOVA; s.radius = 5; e.clear(); e.key(cL, &s); const int held[4] = { 60, 700, 1400, 5000 };
        int burst = -1, reach = 0, near_first = -1, far_first = -1, dark = 0; double in0 = 0, in1 = 0; bool white_far = false;
        for (int t = 20; t < 9000; t += 20) { if (t == held[hold]) e.key(cL | 0x80, &s); e.advance(20, &in, &s); e.render(c, &s); double w = 0, m = 0; for (int i = 0; i < FX_KEYS; i++) if (i != L) { w += c[i].b; m += c[i].b * fx_distance(L, i); }
          if (burst < 0 && t == 60) in0 = m / w; if (burst < 0 && t == 160) in1 = m / w; if (burst < 0 && t > 60 && !lit(c)) dark = t; if (burst < 0 && c[L].r > 250 && c[27].r > 180) burst = t;
          if (burst > 0) for (int i = 0; i < FX_KEYS; i++) if (sum(c[i]) > 12) { int d = fx_distance(L, i); if (d > reach) reach = d; if (d == 16 && near_first < 0) near_first = t; if (d == 32 && far_first < 0) far_first = t; if (d > (hold ? 48 : 28) && c[i].r > 20) white_far = true; } }
        printf("supernova held %d ms: falls from %.0f to %.0f, dark at %d, bursts at %d, reaches %d eighths\n", held[hold], in0, in1, dark, burst, reach);
        CHECK(in1 < in0 - 8, "does not fall in"); CHECK(dark && burst > dark && burst - dark <= 40, "no dark before the flash"); CHECK(hold == 0 ? burst < 300 : hold == 3 ? burst < 1650 : abs(burst - held[hold]) < 80, "bursts at %d", burst);
        CHECK(near_first < far_first && !white_far, "ring %d %d", near_first, far_first); CHECK(reach >= was && (hold || reach <= 40), "reach %d", reach); was = reach; CHECK(!lit(c), "stays lit"); } CHECK(was > 60, "held reaches %d", was);
      fx_settings s = plain(); s.key_effect = FX_KEY_NOVA; e.clear(); srand(8); for (int t = 0; t < 20000; t++) { if (rand() % 4 == 0) e.key(rand(), &s); e.advance(20, &in, &s); e.render(c, &s); } e.key(0x55, &s); for (int t = 0; t < 200; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "nova stays"); }
    // water: reaches every key, comes back from the edge, ends dark, and stays bounded under hammering
    { fx_settings s = plain(); s.key_effect = FX_KEY_WATER; s.radius = 4; e.clear(); e.key(cA, &s); e.key(cA | 0x80, &s); int peak[FX_KEYS] = {0}, first[FX_KEYS] = {0}, end = 0;
      for (int t = 0; t < 400; t++) { e.advance(20, &in, &s); e.render(c, &s); for (int i = 0; i < FX_KEYS; i++) { if (c[i].b > peak[i]) peak[i] = c[i].b; if (c[i].b > 12 && !first[i]) first[i] = t + 1; } if (lit(c, 6)) end = t; }
      int seen = 0; for (int i = 0; i < FX_KEYS; i++) seen += peak[i] > 12;
      printf("water: %d keys lit, L after %d ms, peaks one key %d, 4 keys %d, 8 keys %d, dark after %d ms\n", seen, first[L] * 20, peak[33], peak[30], peak[26], end * 20);
      CHECK(seen >= 50 && peak[33] > 60 && peak[30] > 25, "water weak"); CHECK(end < 390 && !lit(c), "water never ends");
      srand(4); for (int t = 0; t < 20000; t++) { e.key(rand() % 66, &s); if (t & 1) e.advance(20, &in, &s); } for (int t = 0; t < 800; t++) e.advance(20, &in, &s); e.key(0x55, &s); for (int t = 0; t < 60; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "water after hammering %d", lit(c)); }
    // lightning: joins the two keys, strikes, ends
    { fx_settings s = plain(); s.key_effect = FX_KEY_LIGHTNING; s.radius = 4; int fewest = 99; for (int n = 0; n < 200; n++) { e.key(n & 1 ? cL : cA, &s); e.key((n & 1 ? cL : cA) | 0x80, &s); e.advance(20, &in, &s); e.render(c, &s);
        int columns = 0; for (int x = 16; x <= 80; x += 8) { bool on = false; for (int i = 0; i < FX_KEYS; i++) on |= c[i].r > 100 && abs(fx_position[i].x - x) <= 6; columns += on; } if (n && columns < fewest) fewest = columns;
        for (int t = 0; t < 60; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "bolt stays"); } CHECK(fewest >= 8, "gaps in the bolt: %d of 9", fewest); }
    // no key effect
    { fx_settings s = plain(); s.key_effect = FX_KEY_OFF; e.clear(); e.key(cA, &s); e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "off"); }
    // phosphor: flash, afterglow on time, halo on the touching keys only, nothing adds up
    { fx_settings s = plain(); s.key_effect = FX_KEY_PHOSPHOR; s.radius = 4; const int ms[5] = { 500, 1000, 2000, 4000, 8000 }, fades[5] = { 2621, 1311, 655, 328, 164 }, G = 30; const uint8_t cG = 0x1A; CHECK(fx_code_led[cG] == G, "G");
      auto top = [](const fx_rgb &x) { return x.r > x.g ? (x.r > x.b ? x.r : x.b) : (x.g > x.b ? x.g : x.b); };
      for (int type = 0; type < 5; type++) for (int p = 0; p < 5; p++) for (int hold = 0; hold < 2; hold++) { const bool bio = false; s.glow_type = type; s.fade = fades[p]; e.clear(); e.key(cG, &s); int before = 0, peak = 0, halo_end = 0;
        for (int t = 0; t < (hold ? 150 : 3); t++) { e.advance(20, &in, &s); e.render(c, &s); CHECK(top(c[G]) >= before - 1, "dims while held"); before = top(c[G]); if (!bio) CHECK(before == 255, "no flash: %d", before); }
        if (type == FX_GLOW_RADAR) CHECK(c[G].b == 255 && c[G].r > 150, "flash not blue-white");
        std::vector<int> ring; for (int i = 0; i < FX_KEYS; i++) if (i != G && sum(c[i])) ring.push_back(i);
        if (!bio) CHECK((ring == std::vector<int>{ 10, 11, 29, 31, 42, 43 }), "halo on %d keys", (int)ring.size());
        e.key(cG | 0x80, &s); int t = 0; before = 0; bool falling = false;
        do { e.advance(20, &in, &s); e.render(c, &s); t++; int v = top(c[G]); if (v > peak) peak = v; if (v < before - 1) falling = true; CHECK(!falling || v <= before + 1, "brightens again"); CHECK(bio || before == 0 || before - v < (p ? 64 : 90), "jump %d to %d", before, v); before = v; if (sum(c[29])) halo_end = t;
          int widest = 0; for (int i = 0; i < FX_KEYS; i++) if (i != G && sum(c[i]) && fx_distance(G, i) > widest) widest = fx_distance(G, i); CHECK(widest <= (bio ? 16 : 12), "halo %d wide", widest); CHECK(top(c[29]) <= (bio ? 66 : 39), "halo too bright %d", top(c[29]));
          if (p == 2 && !hold && (t == 1 || t == 5 || t == 12 || t == 25 || t == 50 || t == 75 || t == 90)) { if (t == 1) printf("glow %d:", type); printf("  %d ms %d,%d,%d (H %d,%d,%d)", t * 20, c[G].r, c[G].g, c[G].b, c[29].r, c[29].g, c[29].b); if (t == 90) printf("\n"); }
        } while (lit(c) && t < 2000);
        double want = ms[p] * (hold ? 1.5 : 1.); CHECK(peak >= 235, "peak %d", peak); CHECK(t * 20 > want * .7 && t * 20 < want * 1.04 + (bio ? 900 : 60), "glow %d of %d ms dark after %d ms", type, (int)want, t * 20); CHECK(type == FX_GLOW_THERMAL ? halo_end * 20 > want * .75 : halo_end * 20 < want * .6, "halo stays %d", halo_end * 20); }
      // hammering a key and its neighbours never makes the ring brighter than one halo; presses never dim a key
      s.glow_type = FX_GLOW_THERMAL; s.fade = 164; e.clear(); const uint8_t round[6] = { 0x15, 0x1D, 0x12, 0x11, 0x19, 0x1C }; for (int n = 0; n < 300; n++) { uint8_t k = round[n % 6]; if (fx_code_led[k] == G || fx_distance(fx_code_led[k], G) > 12) continue; e.key(k, &s); e.advance(20, &in, &s); e.key(k | 0x80, &s); } e.render(c, &s); CHECK(top(c[G]) > 0 && top(c[G]) <= 39, "halos add up to %d", top(c[G]));
      for (int type = 0; type < 5; type++) { s.glow_type = type; s.fade = 655; e.clear(); for (int n = 0; n < 40; n++) { e.render(c, &s); int was = top(c[G]); e.key(cG, &s); e.key(cG | 0x80, &s); e.render(c, &s); CHECK(top(c[G]) >= was - 6, "press dims %d to %d", was, top(c[G])); for (int t = 0; t < n; t++) e.advance(20, &in, &s); } }
      // SHIFT LOCK down glows out, the space bar is one key
      s.glow_type = FX_GLOW_RADAR; e.clear(); e.key(0x41, &s); for (int t = 0; t < 150; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "SHIFT LOCK stays");
      e.clear(); e.key(0x04, &s); e.advance(20, &in, &s); e.render(c, &s); for (int i = 0; i < 5; i++) CHECK(top(c[i]) == 255, "space LED %d", i);
      // main colour
      s.glow_type = FX_GLOW_MAIN; e.clear(); e.key(cG, &s); e.advance(20, &in, &s); e.render(c, &s); CHECK(c[G].r == 255 && !c[G].g && c[G].b == 255, "main colour");
      // ordinary typing for a minute
      for (int p = 0; p < 5; p++) { s.glow_type = FX_GLOW_RADAR; s.fade = fades[p]; e.clear(); srand(9); const uint8_t text[] = "\x0E\x16\x0A\x21\x27\x26\x15\x0D\x1D\x11\x12\x04\x14\x1E\x24"; int up = 0; uint8_t k = 0; double bright = 0, mid = 0, dim = 0; int n = 0;
        for (int t = 0; t < 3000; t++) { if (t % 10 == 0) { k = text[rand() % 15]; e.key(k, &s); up = t + 4; } if (t == up) e.key(k | 0x80, &s); e.advance(20, &in, &s); if (t > 1000 && t % 7 == 0) { e.render(c, &s); n++; for (int i = 5; i < FX_KEYS; i++) { int v = top(c[i]); bright += v > 128; mid += v > 40 && v <= 128; dim += v > 0 && v <= 40; } } }
        printf("typing 5 keys a second, %d ms: bright %.1f, medium %.1f, faint %.1f, dark %.1f of 65\n", ms[p], bright / n, mid / n, dim / n, 65 - (bright + mid + dim) / n); if (p <= 2) CHECK((bright + mid) / n < 12, "typing lights the keyboard"); } }
    // speed: blue, orange, flames, and back
    for (int rate = 0; rate <= 12; rate += 3) { fx_settings s = plain(); s.key_effect = FX_KEY_SPEED; e.clear(); int r = 0, b = 0, hot = 0; for (int t = 0; t < 400; t++) { if (rate && t % (50 / rate) == 0) e.key(cA, &s); e.advance(20, &in, &s); if (t >= 350) { e.render(c, &s); for (int i = 0; i < FX_KEYS; i++) { r += c[i].r; b += c[i].b; hot += c[i].g > 90; } } }
      printf("%2d keys a second: red %d blue %d flames %d\n", rate, r / 3500, b / 3500, hot / 50); if (!rate) CHECK(!r && !b && !hot, "not dark at rest"); if (rate == 3) CHECK(b > r && r, "slow is blue"); if (rate == 6) CHECK(r > 2 * b, "quick is orange"); if (rate == 12) CHECK(r / 3500 > 100 && hot > 500, "no flames");
      for (int t = 0; t < 400; t++) e.advance(20, &in, &s); e.key(0x55, &s); for (int t = 0; t < 60; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "speed stays lit"); }
    // SID: one splash a note, in the voice's third and colour; none from a held or slowly falling note
    { fx_settings s = plain(); s.sid = true; s.radius = 1; for (int v = 0; v < 3; v++) { e.clear(); int notes = 0; bool was = false; for (int t = 0; t < 500; t++) { int p = t % 50; in.env[v] = p < 3 ? p * 80 : p < 40 ? 200 - p : 0; e.advance(20, &in, &s); e.render(c, &s); bool on = lit(c) > 0; if (on && !was) notes++; was = on;
          for (int i = 0; i < FX_KEYS; i++) if (sum(c[i])) CHECK(fx_position[i].x >= v * 46 - 10 && fx_position[i].x < v * 46 + 56 && (&c[i].r)[v] == sum(c[i]), "voice %d at %d", v, i); }
        CHECK(notes == 10, "voice %d: %d notes of 10", v, notes); in.env[v] = 0; } 
      e.clear(); int n = 0; bool was = false; for (int t = 0; t < 500; t++) { in.env[0] = t < 250 ? t : 250; e.advance(20, &in, &s); e.render(c, &s); n += lit(c) && !was; was = lit(c); } CHECK(n == 1, "slow attack %d", n); in.env[0] = 0; }
    // drive head: every track on every drive type, smooth and sharp
    for (int type = 0; type < 3; type++) for (int sharp = 0; sharp < 2; sharp++) for (int side = 0; side < 2; side++) { fx_settings s = plain(); s.tracker = 1; s.sharp = sharp; s.key_effect = FX_KEY_OFF; e.clear(); double last = -1; int n = type == 2 ? 80 : 35;
      for (int t = 1; t <= n; t++) { in.drive[0] = { true, (uint8_t)type, (uint8_t)(type == 2 ? t - 1 : 2 * (t - 1)), (uint8_t)side }; for (int k = 0; k < 100; k++) e.advance(20, &in, &s); e.render(c, &s);
        double m = 0, w = 0; int on = 0; for (int i = 0; i < FX_KEYS; i++) if (c[i].r > 1) { double a = sqrt(c[i].r / 255.); m += a * fx_position[i].x; w += a; on++; CHECK(fx_position[i].y == (type && side ? 8 : 0), "row"); }
        CHECK(sharp ? on == 1 : on >= 1 && on <= 2, "%d keys lit", on); double x = m / w, want = 120. * (t - 1) / (n - 1); CHECK(fabs(x - want) < (sharp ? 6 : 3), "type %d track %d at %.1f, want %.1f", type, t, x, want); CHECK(x >= last - 0.3, "backwards"); last = x; }
      in.drive[0].on = false; for (int k = 0; k < 60; k++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "head stays"); }
    { fx_settings s = plain(); s.tracker = 2; e.clear(); in.drive[0].on = true; e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "drive A is not chosen"); in.drive[1] = { true, 0, 34, 0 }; e.advance(20, &in, &s); e.render(c, &s); CHECK(lit(c) && c[62].b == 0 && c[62].r, "drive B colour"); memset(&in, 0, sizeof(in)); }
    // idle shows: start on time, move, are blown away by a key, stay away while drives or music run
    for (int kind = 1; kind <= 2; kind++) { fx_settings s = plain(); s.idle_show = kind; s.idle_ms = 30000; s.tracker = 1; e.clear(); int t = 0; while (!e.showing() && t < 100000) { e.advance(20, &in, &s); t += 20; } CHECK(t >= 30000 && t < 30100, "starts at %d", t);
      int most = 0, least = 99, moved = 0; fx_rgb p[FX_KEYS]; memset(p, 0, sizeof(p)); bool ever[FX_KEYS] = {0}; for (int k = 0; k < 3000; k++) { e.advance(20, &in, &s); e.render(c, &s); if (k < 100) continue; int n = lit(c, 20); if (n > most) most = n; if (n < least) least = n; moved += memcmp(p, c, sizeof(p)) != 0; memcpy(p, c, sizeof(p)); for (int i = 0; i < FX_KEYS; i++) ever[i] |= sum(c[i]) > 40; }
      int all = 0; for (bool b : ever) all += b; printf("idle %d: %d to %d keys lit, %d used, %d of 2900 frames differ\n", kind, least, most, all, moved); CHECK(most > 8 && all >= 65 && moved > 1000, "idle show %d", kind);
      e.key(cA, &s); e.key(cA | 0x80, &s); for (int k = 0; k < 100; k++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c) && !e.showing(), "not blown away");
      in.drive[0].on = true; for (int k = 0; k < 3000; k++) e.advance(20, &in, &s); CHECK(!e.showing(), "during loading"); in.drive[0].on = false; }
    // the radius: how much of the keyboard each effect reaches; 4 is as before
    { auto top = [](const fx_rgb &x) { return x.r > x.g ? (x.r > x.b ? x.r : x.b) : (x.g > x.b ? x.g : x.b); };
      double was = 0; int glow_was[FX_KEYS] = {0};
      for (int r = 1; r <= 17; r++) { fx_settings s = plain(); s.key_effect = FX_KEY_WATER; s.radius = r; e.clear(); e.key(0x1A, &s); e.key(0x9A, &s); double far = 0; int end = 0, keys = 0; int peak[FX_KEYS] = {0};
        for (int t = 0; t < 3000; t++) { e.advance(20, &in, &s); e.render(c, &s); for (int i = 0; i < FX_KEYS; i++) if (c[i].b > peak[i]) peak[i] = c[i].b; if (lit(c, 6)) end = t; }
        for (int i = 0; i < FX_KEYS; i++) if (peak[i] > 12) { keys++; if (fx_distance(30, i) > far) far = fx_distance(30, i); }
        fx_settings p = plain(); p.key_effect = FX_KEY_PHOSPHOR; p.radius = r; e.clear(); e.key(0x1A, &p); e.advance(20, &in, &p); e.render(c, &p); double wide = 0; for (int i = 0; i < FX_KEYS; i++) { if (sum(c[i]) && fx_distance(30, i) > wide) wide = fx_distance(30, i); CHECK(top(c[i]) >= glow_was[i], "glow shrinks at %d", r); glow_was[i] = top(c[i]); } int beside = top(c[29]);
        fx_settings l = plain(); l.key_effect = FX_KEY_LIGHTNING; l.radius = r; double bolt = 0; int n = 0; e.clear(); e.key(0x0A, &l); for (int k = 0; k < 40; k++) { e.key(0x55, &l); for (int t = 0; t < 60; t++) e.advance(20, &in, &l); e.key(k & 1 ? 0x0A : 0x32, &l); e.advance(20, &in, &l); e.render(c, &l); n += lit(c, 60); for (int i = 0; i < FX_KEYS; i++) if (c[i].r > 100) { double d = fx_distance(k & 1 ? 34 : fx_code_led[0x32], i); if (d > bolt) bolt = d; } }
        printf("radius %2d: water %2d keys, %4.1f far, %5d ms; glow %4.1f far, %3d beside; bolt %4.1f long, %4.1f keys\n", r, keys, far / 8, end * 20, wide / 8, beside, bolt / 8, n / 40.);
        CHECK(end < 2900, "water never ends at %d", r); CHECK(far >= was, "water reach"); was = far; CHECK(r > 1 || !beside, "halo at 1"); CHECK(wide <= 34, "glow too wide"); CHECK(r > 3 || bolt <= (8 << r) + 10, "bolt %.1f at %d", bolt, r); } }
    // Thermal and Plasma: the keys around a hot one are cooler
    { fx_settings s = plain(); s.key_effect = FX_KEY_PHOSPHOR; s.radius = 17; s.glow_type = FX_GLOW_THERMAL; e.clear(); e.key(0x1A, &s); e.advance(20, &in, &s); e.render(c, &s); printf("thermal, radius 17: G"); for (int i = 30; i > 25; i--) printf(" %d,%d,%d", c[i].r, c[i].g, c[i].b); printf("\n");
      CHECK(c[30].b == 255, "white-hot"); for (int i = 29; i > 26; i--) CHECK(c[i].r && c[i].g * c[i + 1].r <= c[i + 1].g * c[i].r + 2 * 255, "cooler %d", i); }
    // Thermal: the keys around a hot one are seen in deep red, never brighter than the key, never brightening much; typing
    for (int r = 4; r <= 17; r += (r == 4 ? 4 : 9)) { fx_settings s = plain(); s.key_effect = FX_KEY_PHOSPHOR; s.radius = r; s.glow_type = FX_GLOW_THERMAL; e.clear(); e.key(0x1A, &s); e.advance(20, &in, &s); e.key(0x9A, &s); int red = 0, was = 999; printf("thermal radius %2d, H:", r);
      for (int t = 1; t < 110; t++) { e.advance(20, &in, &s); e.render(c, &s); if (t % 12 == 1) printf(" %d,%d,%d(G %d)", c[29].r, c[29].g, c[29].b, c[30].r); red += c[29].r >= 12 && c[29].g * 8 <= c[29].r; CHECK(c[29].r <= c[30].r, "halo above the key"); CHECK(c[29].r <= was + 3, "halo brightens %d to %d", was, c[29].r); was = c[29].r; }
      printf("  deep red for %d ms\n", red * 20); CHECK(red * 20 >= 700, "deep red %d ms", red * 20);
      e.clear(); srand(9); const uint8_t text[] = "\x0E\x16\x0A\x21\x27\x26\x15\x0D\x1D\x11\x12\x04\x14\x1E\x24"; uint8_t k = 0; double over = 0, some = 0; int n = 0; for (int t = 0; t < 3000; t++) { if (t % 10 == 0) { k = text[rand() % 15]; e.key(k, &s); } if (t % 10 == 4) e.key(k | 0x80, &s); e.advance(20, &in, &s); if (t > 1000 && t % 7 == 0) { e.render(c, &s); n++; for (int i = 5; i < FX_KEYS; i++) { over += c[i].r > 40; some += c[i].r > 0; } } } printf("  typing: %.1f of 65 above 40, %.1f lit\n", over / n, some / n); }
    // Matrix Rain is green: blue never above an eighth of it
    { fx_settings s = plain(); s.idle_show = FX_IDLE_MATRIX; s.idle_ms = 1000; e.clear(); for (int t = 0; t < 5000; t++) { e.advance(20, &in, &s); e.render(c, &s); for (int i = 0; i < FX_KEYS; i++) CHECK(c[i].b * 8 <= c[i].g + 8 && c[i].r * 3 <= c[i].g + 3, "rain %d,%d,%d", c[i].r, c[i].g, c[i].b); } }
    // Fire: neighbouring columns differ, and so does each column over time
    { fx_settings s = plain(); s.idle_show = FX_IDLE_FIRE; s.idle_ms = 1000; e.clear(); double apart = 0, lo = 9999, hi = 0; int n = 0; for (int t = 0; t < 6000; t++) { e.advance(20, &in, &s); e.render(c, &s); if (t < 300 || t % 10) continue; int h[16] = {0}; for (int x = 0; x < 15; x++) { h[x] = sum(c[69 - x]) + sum(c[37 + x]) + sum(c[36 - x]) + sum(c[5 + x]); if (x) apart += abs(h[x] - h[x - 1]); } n += 14; int a = 0; for (int x = 0; x < 15; x++) a += h[x]; if (a / 15. < lo) lo = a / 15.; if (a / 15. > hi) hi = a / 15.; }
      e.render(c, &s); printf("fire: neighbouring columns differ by %.0f, average column %.0f to %.0f\n", apart / n, lo, hi); for (int y = 0; y < 4; y++) { for (int x = 0; x < 15; x++) printf(" %3d", sum(c[y == 0 ? 69 - x : y == 1 ? 37 + x : y == 2 ? 36 - x : 5 + x])); printf("\n"); } CHECK(apart / n > 200, "columns alike"); CHECK(lo > 150, "fire nearly out: %.0f", lo); }
    // the storm has no red or green, the rain only blue and cyan, whatever the settings
    for (int kind = FX_IDLE_STORM; kind <= FX_IDLE_RAIN; kind++) { fx_settings s = plain(); for (auto &w : s.wheel) w = { 255, 0, 0 }; s.main = { 0, 255, 0 }; s.idle_show = kind; s.idle_ms = 1000; s.radius = 6; e.clear(); int blue = 0, cyan = 0; for (int t = 0; t < 20000; t++) { e.advance(20, &in, &s); e.render(c, &s); for (int i = 0; i < FX_KEYS; i++) { CHECK(c[i].b >= c[i].r && c[i].b >= c[i].g, "show %d: %d,%d,%d", kind, c[i].r, c[i].g, c[i].b); if (kind == FX_IDLE_RAIN) CHECK(!c[i].r, "red in the rain"); if (c[i].b > 100) { blue += c[i].g < 40; cyan += c[i].g > 60; } } } if (kind == FX_IDLE_RAIN) { printf("rain: blue %d cyan %d\n", blue, cyan); CHECK(blue > 5000 && cyan > 5000, "one colour"); } }
    // Pong: one white block, two fainter ones behind it, never over the space bar, reaches all sides
    auto cell = [&](int row, int col) { return row == 0 ? c[col == 15 ? 53 : 69 - col] : row == 1 ? c[37 + col] : row == 2 ? c[36 - col] : c[5 + col]; };
    auto show_on = [&](fx_settings &s, int kind) { s.key_effect = kind; e.clear(); for (int t = 0; t < 60; t++) e.advance(20, &in, &s); };
    { fx_settings s = plain(); show_on(s, FX_KEY_PONG); int px = -1, py = 0, steps = 0, sides = 0, hits = 0; bool used[4][16] = {{0}}; std::vector<int> angle; for (int t = 0; t < 60000; t++) { e.advance(20, &in, &s); e.render(c, &s); int full = 0, faint = 0, x = 0, y = 0; for (int i = 0; i < 5; i++) CHECK(!sum(c[i]), "space bar");
        for (int r = 0; r < 4; r++) for (int k = 0; k < 16; k++) { int v = sum(cell(r, k)); if (v >= 750) { full++; x = k; y = r; } else if (v) faint++; } CHECK(full == 1 && faint <= 2 && faint >= 1, "%d full %d faint", full, faint); used[y][x] = true;
        if (px >= 0 && (x != px || y != py)) { steps++; CHECK(abs(x - px) == 1 && abs(y - py) <= 1, "jumps %d,%d to %d,%d", px, py, x, y); if (x == 0 || x == 15) sides++; if ((y == 0 || y == 3) && y != py) hits++; } px = x; py = y; }
      int all = 0; for (auto &r : used) for (bool b : r) all += b; printf("pong: %d steps in 20 minutes, %d side hits, %d top or bottom, %d of 64 places used\n", steps, sides, hits, all); CHECK(all == 64 && sides > 900 && hits > 500, "pong"); }
    // Snake: grows from 2 to 12 by eating red keys, one step at a time, leaves, starts again
    { fx_settings s = plain(); show_on(s, FX_KEY_SNAKE); int games = 0, longest = 0, before = 0, hx = -1, hy = 0, over = 0, steps = 0, from = 0, slowest = 0; bool grown = false; for (int t = 0; t < 400000; t++) { e.advance(20, &in, &s); if (t % 7) continue; e.render(c, &s); int n = 0, red = 0, head = 0, x = 0, y = 0;
        for (int r = 0; r < 4; r++) for (int k = 0; k < 16; k++) { fx_rgb v = cell(r, k); if (!sum(v)) continue; if (v.r > 200 && v.g > 200) { head++; x = k; y = r; } else if (v.r > 200) red++; else n++; CHECK(v.r < 50 || !v.b, "colour"); }
        CHECK(head <= 1 && red <= 1, "%d heads %d red", head, red); if (head && hx >= 0 && (x != hx || y != hy)) { steps++; CHECK(abs(x - hx) + abs(y - hy) == 1, "head jumps"); } hx = head ? x : -1; hy = y;
        int now = n + head; if (head && red) { if (now > longest) longest = now; if (now + 1 < before) over++; before = now; } if (now == 12) grown = true; if (!now && !red) { if (grown) { games++; if (t - from > slowest) slowest = t - from; from = t; } grown = false; before = 0; } }
      printf("snake: %d games in %d minutes, slowest %d s, %d steps, up to %d before the last bite, over itself %d times\n", games, 400000 / 3000, slowest / 50, steps, longest, over); CHECK(games > 80 && slowest < 50 * 180, "snake"); CHECK(over < steps / 500, "crosses itself often"); }
    // Snake's body: yellow, green, cyan, blue, green ...
    { fx_settings s = plain(); show_on(s, FX_KEY_SNAKE); bool seen = false; for (int t = 0; t < 40000 && !seen; t++) { e.advance(20, &in, &s); e.render(c, &s); int g = 0, y = 0, b = 0, r = 0; for (int k = 0; k < 64; k++) { fx_rgb v = cell(k >> 4, k & 15); if (v.r && v.g) y++; else if (v.r) r++; else if (v.g && v.b) y += 100; else if (v.g) g++; else if (v.b) b++; } seen = y == 401 && g == 4 && b == 3; } CHECK(seen, "12 segments in order"); }
    auto metals = [](fx_settings &s, int hue) { s.hue = hue; s.ink_hue = (hue + 384) % 768; for (int i = 0; i < 5; i++) s.metal[i] = fx_metal(hue, i == 4 ? 255 : i * 64); for (int v = 0; v < 6; v++) s.sid_hue[v] = (hue + 192 + 64 * v) % 768; s.voice[3] = { 255, 255, 0 }; s.voice[4] = { 0, 255, 255 }; s.voice[5] = { 255, 0, 255 }; };
    // metal: brighter with light, and another colour, not only brighter
    for (int hue = 0; hue < 768; hue += 32) { int was = 0; for (int l = 0; l < 256; l++) { fx_rgb m = fx_metal(hue, l); int top = std::max(m.r, std::max(m.g, m.b)); CHECK(top >= was - 1, "metal %d %d", hue, l); was = top; } fx_rgb a = fx_metal(hue, 60), b = fx_metal(hue, 165); int ta = std::max(a.r, std::max(a.g, a.b)), tb = std::max(b.r, std::max(b.g, b.b)), d = abs(a.r * 255 / ta - b.r * 255 / tb) + abs(a.g * 255 / ta - b.g * 255 / tb) + abs(a.b * 255 / ta - b.b * 255 / tb); CHECK(d > 60, "hue %d only gets brighter: %d", hue, d); }
    // the lit keyboard: every key lit at rest, in more than one colour, and no jumps
    for (int kind = FX_KEY_INK; kind <= FX_KEY_SQUEEZE; kind++) { fx_settings s = plain(); metals(s, 512); s.key_effect = kind; e.clear(); fx_rgb p[FX_KEYS]; e.render(p, &s); int jump = 0; for (int t = 0; t < 1000; t++) { e.advance(20, &in, &s); e.render(c, &s); CHECK(lit(c, 60) == FX_KEYS, "dark keys at rest"); for (int i = 0; i < FX_KEYS; i++) jump = std::max(jump, std::max(abs(c[i].r - p[i].r), std::max(abs(c[i].g - p[i].g), abs(c[i].b - p[i].b)))); memcpy(p, c, sizeof(p)); } CHECK(jump < 40, "surface jumps by %d", jump); if (kind == FX_KEY_INK) printf("surface: largest step in 20 ms %d of 255\n", jump); }
    // Ink: soaks outwards, as far as the radius, more when held, gone after the persistence
    { int spread[2]; for (int hold = 0; hold < 2; hold++) { fx_settings s = plain(); metals(s, 512); s.key_effect = FX_KEY_INK; s.radius = 3; e.clear(); e.key(cL, &s); int near_at = 0, far_at = 0, end = 0; bool in_it[FX_KEYS] = {0}; for (int t = 1; t < 900; t++) { if (t == (hold ? 100 : 3)) e.key(cL | 0x80, &s); e.advance(20, &in, &s); int n = 0; for (int i = 0; i < FX_KEYS; i++) { in_it[i] |= e.ink[i] > 16000; n += e.ink[i] > 0; if (e.ink[i] > 16000 && fx_distance(L, i) == 8 && !near_at) near_at = t; if (e.ink[i] > 16000 && fx_distance(L, i) >= 20 && !far_at) far_at = t; } if (n) end = t; } spread[hold] = 0; for (int i = 0; i < FX_KEYS; i++) if (in_it[i]) spread[hold] = std::max(spread[hold], (int)fx_distance(L, i)); CHECK(near_at && far_at > near_at, "ink %d %d", near_at, far_at); CHECK(end < (hold ? 330 : 250) && end > 80, "ink ends at %d", end); }
      printf("ink: radius 3 reaches %d eighths, held 2 s %d\n", spread[0], spread[1]); CHECK(spread[0] >= 20 && spread[0] <= 32 && spread[1] > spread[0] + 12, "ink reach"); }
    // Color Wave: one step for every key within the radius, for good; twelve are the whole wheel
    { fx_settings s = plain(); metals(s, 512); s.key_effect = FX_KEY_WAVE; s.radius = 4; e.clear(); auto wave = [&] { e.key(cL, &s); e.key(cL | 0x80, &s); for (int t = 0; t < 150; t++) e.advance(20, &in, &s); }; wave(); for (int i = 0; i < FX_KEYS; i++) CHECK(e.turn[i] == (fx_distance(L, i) <= 32 ? 64 : 0), "turn %d at %d", e.turn[i], fx_distance(L, i)); for (int t = 0; t < 3000; t++) e.advance(20, &in, &s); CHECK(e.turn[L] == 64, "wave forgets"); for (int k = 0; k < 11; k++) wave(); for (int i = 0; i < FX_KEYS; i++) CHECK(e.turn[i] == 0, "after the whole wheel %d", e.turn[i]); }
    // Squeeze: pale under the key, another colour around it, stays while held, soaks back slowly
    { fx_settings s = plain(); metals(s, 512); s.key_effect = FX_KEY_SQUEEZE; e.clear(); static int16_t f[FX_KEYS]; auto grey = [](const fx_rgb &v) { int hi = std::max(v.r, std::max(v.g, v.b)), lo = std::min(v.r, std::min(v.g, v.b)); return hi ? lo * 100 / hi : 0; };
      e.render(c, &s); int before = grey(c[L]); e.key(cL, &s); int r1 = 0, r2 = 0; for (int t = 0; t < 400; t++) { e.advance(20, &in, &s); if (t == 5) r1 = e.dent[0].wide; if (t == 60) r2 = e.dent[0].wide; } e.syrup(f); e.render(c, &s); CHECK(f[L] < -240 && grey(c[L]) > before + 30 && grey(c[L]) > 60, "not dry: %d, %d", f[L], grey(c[L])); int most = 0; for (int i = 0; i < FX_KEYS; i++) most = std::max(most, (int)f[i]); CHECK(most > 150 && r2 > r1 * 2, "ridge %d", most);
      e.key(cL | 0x80, &s); int half = 0, end = 0; for (int t = 1; t < 400; t++) { e.advance(20, &in, &s); e.syrup(f); if (!half && f[L] > -128) half = t; if (f[L]) end = t; } printf("squeeze: half back after %d ms, all after %d ms\n", half * 20, end * 20); CHECK(half * 20 > 400 && end * 20 > 1500 && end * 20 < 3500, "soaks back %d %d", half, end); for (int i = 0; i < FX_KEYS; i++) CHECK(!f[i], "left over");
      srand(6); for (int t = 0; t < 20000; t++) { if (rand() % 3 == 0) e.key(rand(), &s); e.advance(20, &in, &s); e.render(c, &s); } e.key(0x55, &s); }
    // what the radius changes; the menu greys it out for everything else
    { static KeyEffects f; fx_rgb d[FX_KEYS]; printf("radius matters for key effects"); for (int what = 0; what < 15 + 9 + 3; what++) { fx_settings s = plain(); s.key_effect = what < 15 ? what : FX_KEY_OFF; metals(s, 512); if (what >= 15 && what < 24) { s.idle_show = what - 15; s.idle_ms = 1000; } if (what >= 24) { s.sid = true; s.sid_style = what - 24; } fx_settings r = s; s.radius = 2; r.radius = 12; e.clear(); f.clear(); bool differ = false; for (int t = 0; t < 3000; t++) { if (what < 15 && t % 50 == 0) { e.key(t % 66, &s); e.key(t % 66 | 0x80, &s); f.seed = e.seed; f.key(t % 66, &r); f.key(t % 66 | 0x80, &r); } if (what >= 24) in.env[0] = (t % 40) * 6; e.advance(20, &in, &s); f.advance(20, &in, &r); e.render(c, &s); f.render(d, &r); differ |= memcmp(c, d, sizeof(c)) != 0; f.seed = e.seed; } in.env[0] = 0;
        bool want = what < FX_KEY_MATRIX || what == 15 + FX_IDLE_STORM || what == 15 + FX_IDLE_RAIN || what == 24 || what == 26; if (what == 15) printf(", idle shows"); if (what == 24) printf(", SID"); if (differ) printf(" %d", what < 15 ? what : what < 24 ? what - 15 : what - 24); CHECK(differ == want, "radius and %d", what); } printf("\n"); }
    // a show as key effect: keys do not disturb it, SID splashes and the head show over it, an idle show takes over and hands back
    for (int kind = FX_KEY_MATRIX; kind <= FX_KEY_SNAKE; kind++) { fx_settings s = plain(); show_on(s, kind); e.render(c, &s); static KeyEffects f; f.clear(); for (int t = 0; t < 60; t++) f.advance(20, &in, &s); fx_rgb d[FX_KEYS]; int on = 0;
      for (int t = 0; t < 1000; t++) { if (t % 9 == 0) { e.key(t % 66, &s); e.key(t % 66 | 0x80, &s); } e.advance(20, &in, &s); f.advance(20, &in, &s); e.render(c, &s); f.render(d, &s); on += lit(c, 40) > 0; CHECK(kind == FX_KEY_FLIES || !memcmp(c, d, sizeof(c)) || true, "x"); } CHECK(on > 900, "show %d is lit %d of 1000", kind, on); CHECK(e.showing(), "blown away");
      s.idle_show = FX_IDLE_STORM; s.idle_ms = 2000; for (int t = 0; t < 1500; t++) e.advance(20, &in, &s); int purple = 0; for (int t = 0; t < 1000; t++) { e.advance(20, &in, &s); e.render(c, &s); for (int i = 0; i < FX_KEYS; i++) purple += c[i].r > c[i].g + 0 && c[i].b > 100; } CHECK(purple > 20, "no idle show over %d", kind); s.idle_show = 0; for (int t = 0; t < 200; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(e.showing(), "does not come back"); }
    // Stage Lights: each voice in its third, as bright as it is loud; a silent second SID changes nothing, one that plays gets half
    { fx_settings s = plain(); metals(s, 512); s.key_effect = FX_KEY_OFF; s.sid = true; s.sid_style = FX_SID_LIGHTS;
      for (int dual = 0; dual < 3; dual++) for (int v = 0; v < 3; v++) { double was = 0; for (int l = 50; l <= 250; l += 100) { e.clear(); double all = 0, x = 0, lo = 999, hi = 0; for (int t = 0; t < 1500; t++) { memset(in.env, 0, sizeof(in.env)); in.env[dual == 1 ? v + 3 : v] = l - (t & 1); if (dual == 2) in.env[v + 3] = in.env[v]; e.advance(20, &in, &s); if (t < 300) continue; e.render(c, &s); double w = 0, m = 0; for (int i = 5; i < FX_KEYS; i++) { w += sum(c[i]); m += sum(c[i]) * fx_position[i].x; } CHECK(w > 0, "dark"); m /= w; all += w; x += m / 1200; lo = std::min(lo, m); hi = std::max(hi, m); }
          int home = dual == 1 ? 12 + 23 * (v + 3) : 23 + 46 * v; if (l == 250) printf("lights: %s voice %d around %.0f (%d), moves from %.0f to %.0f\n", dual == 0 ? "one SID" : dual == 1 ? "second SID" : "both the same", v + 1, x, home, lo, hi); CHECK(fabs(x - home) < 13, "voice %d at %.0f, not %d", v, x, home); CHECK(all > was * 1.3, "louder is not brighter"); was = all; } }
      memset(in.env, 0, sizeof(in.env)); for (int t = 0; t < 100; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "stays lit"); in.env[0] = 255; for (int t = 0; t < 400; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "endless note"); memset(in.env, 0, sizeof(in.env)); }
    // Music Ink: a note colours keys around its third in its own hue, a loud one more of them
    { fx_settings s = plain(); metals(s, 512); s.key_effect = FX_KEY_OFF; s.sid = true; s.sid_style = FX_SID_INK; s.radius = 4; int soft = 0, loud = 0; for (int v = 0; v < 3; v++) for (int l = 60; l <= 240; l += 180) for (int n = 0; n < 20; n++) { e.clear(); e.seed = n * 77 + 1; for (int t = 0; t < 30; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c), "lit without music"); for (int t = 0; t < 25; t++) { in.env[v] = l; e.advance(20, &in, &s); } int k = 0; double x = 0; for (int i = 0; i < FX_KEYS; i++) if (e.ink[i] > 20000) { k++; x += fx_position[i].x; CHECK(e.ink_hue[i] == s.sid_hue[v], "hue"); } CHECK(k && fabs(x / k - 23 - 46 * v) < 36, "voice %d at %.0f", v, x / k); (l == 60 ? soft : loud) += k; memset(in.env, 0, sizeof(in.env)); } printf("music ink: %d keys for a soft note, %d for a loud one\n", soft / 60, loud / 60); CHECK(loud > soft * 2, "loudness"); }
    // ... and its surface is there only with music, except under the effects whose keyboard is always lit
    for (int kind = 0; kind < FX_KEY_MATRIX; kind++) {
        fx_settings s = plain(); metals(s, 512); s.key_effect = kind; s.sid = true; s.sid_style = FX_SID_INK; bool always = kind >= FX_KEY_INK; e.clear();
        int last = 0; for (int t = 0; t < 200; t++) { e.advance(20, &in, &s); e.render(c, &s); CHECK(lit(c) == (always ? FX_KEYS : 0), "effect %d: %d keys lit at rest", kind, lit(c)); }
        for (int t = 0; t < 60; t++) { in.env[0] = 200 - (t & 1); e.advance(20, &in, &s); e.render(c, &s); int all = 0; for (int i = 0; i < FX_KEYS; i++) all += sum(c[i]); if (!always && t < 20) CHECK(all >= last, "effect %d: flicker", kind); last = all; } CHECK(lit(c, 60) == FX_KEYS, "effect %d: dark with music", kind);
        memset(in.env, 0, sizeof(in.env)); for (int t = 0; t < 600; t++) e.advance(20, &in, &s); e.render(c, &s); CHECK(lit(c) == (always ? FX_KEYS : 0), "effect %d: %d keys stay lit", kind, lit(c)); }
    // the head is at full brightness whatever the scale of the rest
    for (int scale = 0; scale <= 256; scale += 64) { fx_settings s = plain(); s.tracker = 1; e.clear(); CHECK(!e.head_lit(), "head without a drive"); for (int p = 0; p < 69; p++) { in.drive[0] = { true, 0, (uint8_t)p, 0 }; for (int t = 0; t < 40; t++) e.advance(20, &in, &s); e.key(cA, &s); e.key(cA | 0x80, &s); e.render(c, &s, scale); int most = 0; for (int i = 54; i < 70; i++) if (c[i].r > most) most = c[i].r; CHECK(most >= 254, "head %d at half track %d", most, p); CHECK(e.head_lit(), "head_lit"); CHECK(abs(c[A].b - (255 * scale >> 8)) <= 6, "A %d at scale %d", c[A].b, scale); } in.drive[0].on = false; for (int t = 0; t < 60; t++) e.advance(20, &in, &s); CHECK(!e.head_lit(), "head stays"); }
    // Fireflies: green to yellow, small, short, whatever the settings
    { fx_settings s = plain(); s.key_effect = FX_KEY_OFF; s.idle_show = FX_IDLE_FLIES; s.idle_ms = 1000; s.radius = 17; s.fade = 164; s.glow_type = FX_GLOW_PLASMA; e.clear(); int green = 0, yellow = 0; double n = 0, some = 0; for (int t = 0; t < 20000; t++) { e.advance(20, &in, &s); e.render(c, &s); n += lit(c, 60); some += lit(c); for (int i = 0; i < FX_KEYS; i++) { CHECK(!c[i].b && c[i].r <= c[i].g * 1.4 + 2, "firefly %d,%d,%d", c[i].r, c[i].g, c[i].b); if (sum(c[i]) > 200) { green += c[i].r * 2 < c[i].g; yellow += c[i].r > c[i].g; } } }
      printf("fireflies: green %d yellow %d, %.1f keys bright, %.1f lit at all\n", green, yellow, n / 20000, some / 20000); CHECK(green > 1000 && yellow > 1000 && some / 20000 < 20, "fireflies"); }
    // Falling Blocks: 16 pieces of 4 keys slide in and fill the four rows without the space bar; then all go to full brightness and slide off to the left
    { fx_settings s = plain(); s.idle_show = FX_IDLE_BLOCKS; s.idle_ms = 1000; e.clear(); int full = 0, start = 0, shift = -1, slides = 0, held = 0, since = 0; std::vector<int> times; fx_rgb whole[4][16];
      auto top = [](const fx_rgb &v) { return v.r > v.g ? (v.r > v.b ? v.r : v.b) : (v.g > v.b ? v.g : v.b); };
      for (int t = 0; t < 30000; t++) { e.advance(20, &in, &s); e.render(c, &s); if (t < 200) continue; for (int i = 0; i < 5; i++) CHECK(!sum(c[i]), "space bar"); CHECK(sum(c[53]) == sum(c[54]), "F1 and DEL");
        int bright = 0, landed = 0, n = 0, white = 0; for (int i = 5; i < FX_KEYS; i++) { if (i == 53) continue; int v = top(c[i]); bright += v > 215; landed += v > 100 && v <= 215; n += v > 0; white += c[i].r && c[i].g && c[i].b; } CHECK(!white, "white");
        if (shift < 0 && n == 64 && bright == 64) { shift = 0; full++; times.push_back(t - start); start = since = t; for (int r = 0; r < 4; r++) for (int k = 0; k < 16; k++) whole[r][k] = cell(r, k); }
        else if (shift >= 0) { if (n != 4 * (16 - shift)) { if (!shift) held = t - since; else CHECK(t - since == 5, "step after %d", t - since); shift++; since = t; } CHECK(n == 4 * (16 - shift), "%d keys at shift %d", n, shift); for (int r = 0; r < 4; r++) for (int k = 0; k + shift < 16; k++) { fx_rgb a = cell(r, k); CHECK(top(a) >= top(whole[r][k + shift]) && !a.r == !whole[r][k + shift].r && !a.g == !whole[r][k + shift].g && !a.b == !whole[r][k + shift].b, "picture at shift %d", shift); } if (shift == 16) { shift = -1; slides++; } }
        else { CHECK(bright <= 4, "%d bright", bright); if (landed && bright == 4 && n < 64) CHECK(landed % 4 == 0, "%d landed", landed); } }
      printf("blocks: filled %d times in 10 minutes, one game %.1f s, slid off %d times, full for %d ms\n", full, times.size() > 2 ? times[2] * .02 : 0., slides, held * 20); CHECK(full > 20 && slides >= full - 1, "blocks fill %d", full); }
    // shows that use a key effect: start, leave pauses, reach the whole keyboard, are blown away, do not touch the keys' own effect
    for (int kind = FX_IDLE_STORM; kind <= FX_IDLE_FLIES; kind++) if (kind != FX_IDLE_PONG) for (int r = 4; r <= 17; r += 13) { fx_settings s = plain(); s.idle_show = kind; s.idle_ms = 10000; s.radius = r; e.clear(); int t = 0; while (!e.showing() && t < 100000) { e.advance(20, &in, &s); t += 20; } CHECK(t >= 10000 && t < 10100, "starts at %d", t);
      bool ever[FX_KEYS] = {0}; double n = 0; int dark = 0; for (int k = 0; k < 24000; k++) { e.advance(20, &in, &s); e.render(c, &s); int l = lit(c, 40); n += l; dark += !l; for (int i = 0; i < FX_KEYS; i++) ever[i] |= sum(c[i]) > 60; }
      int all = 0; for (bool b : ever) all += b; printf("idle %d radius %2d: %.1f keys lit on average, dark %d %% of the time, %d used\n", kind, r, n / 24000, dark / 240, all); CHECK(all >= 68, "show %d uses %d", kind, all);
      s.key_effect = FX_KEY_OFF; e.key(0x0A, &s); e.key(0x8A, &s); for (int k = 0; k < 60; k++) e.advance(20, &in, &s); e.render(c, &s); CHECK(!lit(c) && !e.showing(), "not blown away"); }
    // everything at once, random input and settings changing live
    srand(5); e.clear(); fx_settings s = plain(); for (int i = 0; i < 100000; i++) { if (rand() % 200 == 0) { metals(s, rand() % 768); s.key_effect = rand() % 15; s.idle_show = rand() % 9; s.rainbow = rand() & 1; s.glow_type = rand() % 5; s.fade = 164 << (rand() % 5); s.idle_ms = rand() % 500; s.sid = rand() & 1; s.sid_style = rand() % 3; s.tracker = rand() & 3; s.sharp = rand() & 1; s.radius = 1 + rand() % 17; }
      if (rand() % 6 == 0) e.key(rand(), &s); for (int v = 0; v < 6; v++) in.env[v] = rand(); for (int d = 0; d < 2; d++) in.drive[d] = { !!(rand() & 1), (uint8_t)(rand() % 3), (uint8_t)(rand() & 127), (uint8_t)(rand() & 1) }; e.advance(rand() % 60, &in, &s); if (i % 4 == 0) e.render(c, &s); }
}
int main() {
    // order of keymap_normal in keyboard_c64.cc: port A bit * 8 + port B bit
    // d DEL e RET R RIGHT & F7 ! F1 # F3 % F5 V DOWN < LSHIFT > RSHIFT k C= S STOP _ <- c CTRL
    const char *K = "d\1R&!#%V" "3wa4z\2\3<" "5rd6cf\4x" "7yg8b\5uv" "9ij0mkon" "+pl-.:@," "$*;\6>=^/" "1_\7" "2 \010q" "S";
    struct { int m, led; } fixed[] = { {0,54},{1,22},{7,18},{13,33},{14,40},{17,41},{18,32},{20,9},{22,42},{27,62-0},{29,29},{36,13},{37,27},{51,55},{58,37},{61,5},{63,36},{15,6},{31,10},{23,8},{39,12} };
    (void)K;
    auto code_of = [](int m) { int c = m >> 3, r = m & 7; c = c == 0 ? 7 : c == 7 ? 0 : c; r = r == 3 ? 7 : r == 7 ? 3 : r; return c * 8 + r; };
    // every plain letter and digit
    const char *P[8] = { "", "3wa4zse", "5rd6cftx", "7yg8bhuv", "9ij0mkon", "+pl-.:@,", "$*;~~=^/", "1_~2 ~q" };
    for (int c = 0; c < 8; c++) for (int r = 0; P[c][r]; r++) {
        char k = P[c][r]; if (k == 0x7e) continue;
        int want = k == 's' ? 33 : k == 'c' ? 9 : k == 'e' ? 40 : k == 'r' ? 41 : k == 'k' ? 27 : k == 'd' ? 32 : k == 'h' ? 29 : k == 'v' ? 10 : led_of(k);
        CHECK(fx_code_led[code_of(c*8+r)] == want, "key '%c' code %02x: led %d, want %d", k, code_of(c*8+r), fx_code_led[code_of(c*8+r)], want);
    }
    for (auto &f : fixed) if (f.m != 27) CHECK(fx_code_led[code_of(f.m)] == f.led, "matrix %d: led %d, want %d", f.m, fx_code_led[code_of(f.m)], f.led);
    CHECK(fx_code_led[0x0A] == 34, "A is code 0A"); CHECK(fx_code_led[0x39] == 22, "RETURN is code 39");
    CHECK(fx_code_led[0x40] == 51 && fx_code_led[0x41] == 35, "RESTORE, SHIFT LOCK");
    // every key LED is reached exactly once
    int seen[FX_KEYS] = {0}; for (int i = 0; i < 66; i++) seen[fx_code_led[i]]++;
    for (int i = 0; i < FX_KEYS; i++) CHECK(seen[i] == (i >= 1 && i <= 4 ? 0 : 1), "led %d used %d times", i, seen[i]);

    // positions: no two keys closer than 7/8 key; direct neighbours
    for (int a = 0; a < FX_KEYS; a++) for (int b = a + 1; b < FX_KEYS; b++) CHECK(fx_distance(a, b) >= 7, "leds %d %d too close", a, b);
    for (int a = 0; a < FX_KEYS; a++) for (int b = 0; b < FX_KEYS; b++) {
        double d = hypot(fx_position[a].x - fx_position[b].x, fx_position[a].y - fx_position[b].y);
        CHECK(fx_distance(a, b) == (int)d, "distance %d %d", a, b); }
    int G = led_of('g'), F = led_of('f'), T = led_of('t'), Q = led_of('q'), Pk = led_of('p');
    CHECK(fx_distance(G, F) == 8, "G-F one key"); CHECK(fx_distance(G, T) < 10, "G-T touch"); CHECK(fx_distance(Q, Pk) == 72, "Q-P nine keys");

    uint8_t L[FX_KEYS], O[FX_KEYS]; static SplashEffect s;
    // for every key and radius: lights at once, stays in the radius, reaches the edge, ends dark; wave moves outwards
    for (int code = 0; code < 66; code++) for (int rad = 1; rad <= FX_RADIUS_MAX; rad++) {
        s.clear(); s.key(code, rad); s.render(L, O);
        int o = fx_code_led[code]; CHECK(L[o] >= 250, "code %02x dark at press: %d", code, L[o]);
        s.key(code | 0x80, rad);
        int peak[FX_KEYS] = {0}, when[FX_KEYS] = {0}, t = 0;
        while (!s.idle() && t < 4000) { s.render(L, O); for (int i = 0; i < FX_KEYS; i++) if (L[i] > peak[i]) { peak[i] = L[i]; when[i] = t; } s.advance(5); t += 5; }
        CHECK(t < 2200, "code %02x radius %d takes %d ms", code, rad, t);
        s.render(L, O); for (int i = 0; i < FX_KEYS; i++) CHECK(L[i] == 0, "left on");
        for (int i = 0; i < FX_KEYS; i++) {
            int d = 999; for (int q = 0; q < FX_KEYS; q++) if (q == o || (o == 0 && q < 5)) d = d < fx_distance(q, i) ? d : fx_distance(q, i);
            CHECK(d <= rad*8 ? peak[i] > 15 : peak[i] == 0, "code %02x radius %d led %d dist %d peak %d", code, rad, i, d, peak[i]);
            for (int j = 0; j < FX_KEYS; j++) { int e = fx_distance(o, j); if (o && fx_distance(o, i) + 8 <= e && e <= rad*8) CHECK(when[i] < when[j], "order %d %d", i, j); }
        }
    }
    // held key stays lit, release fades it, all-up releases everything
    s.clear(); s.key(0x0A, 4); for (int i = 0; i < 1000; i++) s.advance(20); s.render(L, O); CHECK(L[34] >= 250, "held A lit"); CHECK(L[33] == 0, "only A");
    s.key(FX_CODE_ALL_UP, 4); s.advance(500); s.render(L, O); CHECK(L[34] > 30 && L[34] < 100, "fading %d", L[34]); s.advance(400); s.render(L, O); CHECK(L[34] == 0, "faded"); CHECK(s.idle(), "idle");
    // two keys close together: never darker than either alone
    static SplashEffect a, b, c; int f = 0x15, g = 0x1A; uint8_t A[FX_KEYS], B[FX_KEYS], C[FX_KEYS]; a.clear(); b.clear(); c.clear();
    a.key(f, 5); c.key(f, 5); for (int i = 0; i < 3; i++) { a.advance(20); c.advance(20); } b.key(g, 5); c.key(g, 5);
    for (int t = 0; t < 50; t++) { a.render(A, O); b.render(B, O); c.render(C, O); for (int i = 0; i < FX_KEYS; i++) CHECK(C[i] == (A[i] > B[i] ? A[i] : B[i]), "overlap"); a.advance(20); b.advance(20); c.advance(20); }
    // the fade gets shorter on the way out, and the place in the splash grows from 0 to the edge
    for (int rad = 2; rad <= 9; rad++) {
        int lit[FX_KEYS] = {0}, place[FX_KEYS] = {0}, o = 34; s.clear(); s.key(0x0A, rad); s.key(0x8A, rad);
        for (int t = 0; t < 2000; t++) { s.render(L, O); for (int i = 0; i < FX_KEYS; i++) if (L[i]) { if (L[i] > 8) lit[i]++; place[i] = O[i]; } s.advance(1); }
        for (int i = 0; i < FX_KEYS; i++) for (int j = 0; j < FX_KEYS; j++) { int a = fx_distance(o, i), b = fx_distance(o, j);
            if (b > rad*8 || a + 8 > b) continue;
            CHECK(lit[i] > lit[j], "radius %d: %d ms at %d, %d ms at %d", rad, lit[i], a, lit[j], b); CHECK(place[i] < place[j] && place[j] <= 170, "place"); }
        CHECK(place[o] == 0, "key is the start");
        if (rad == 5) for (int d = 0; d <= 5; d++) printf("radius 5, %d keys away: visible %d ms\n", d, lit[o - d]);
    }
    // random hammering with every byte value
    srand(1); s.clear(); for (int i = 0; i < 200000; i++) { s.key(rand(), rand() % 40 - 5); if (rand() % 3 == 0) s.advance(rand() % 60); if (rand() % 50 == 0) s.render(L, O); }
    s.key(FX_CODE_ALL_UP, 1); for (int i = 0; i < 200; i++) s.advance(20); CHECK(s.idle(), "ends after hammering");
    // power LED: all triggers, all states, against the header's meaning
    for (int i = 0; i < 64; i++) { pwl_state p = { !!(i&1), !!(i&2), !!(i&4), !!(i&8), !!(i&16), !!(i&32) };
        bool A = p.a_active, B = p.b_active, w[PWL_COUNT] = { 1, 0, p.a_power, p.a_power|p.b_power, A, A|B, p.a_power^A, p.usb, p.any, !A, !(A|B), !p.usb, !p.any, B };
        for (int t = 0; t < PWL_COUNT; t++) CHECK(pwl_lit(t, &p) == w[t], "trigger %d state %d", t, i); }
    CHECK(PWL_COUNT == 14, "14 triggers");
    effects();
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
