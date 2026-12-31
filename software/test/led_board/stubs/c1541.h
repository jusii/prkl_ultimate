#ifndef LEDBOARD_C1541_H
#define LEDBOARD_C1541_H
#include <stdint.h>
struct C1541 {
    int status, track, asked;
    uint8_t get_led_status(void) { asked++; return status; }
    uint8_t get_led_track(void) { return track; }
    uint8_t get_led_side(void) { return 0; }
    uint8_t get_drive_type(void) { return 0; }
    bool get_drive_power(void) { return (status & 1) != 0; }
};
extern C1541 *c1541_A, *c1541_B;
#endif
