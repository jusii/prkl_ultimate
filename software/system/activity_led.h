#ifndef ACTIVITY_LED_H
#define ACTIVITY_LED_H

#include <stdint.h>

// The FPGA's activity LEDs for USB storage and the printer. Their registers cannot be read back,
// so what is written is also kept here, for the power LED on the light board of the C64 Ultimate.
//
// active: busy now; touched: was busy since the reader last cleared it, so that an access that is
// over before the reader looks still shows. Single bytes with one writer: no lock.
//
// Include itu.h first.
extern volatile uint8_t led_usb_active, led_usb_touched;         // usb_scsi.cc
extern volatile uint8_t led_printer_active, led_printer_touched; // mps_printer.cc

static inline void activity_led(uint32_t reg, uint8_t on, volatile uint8_t &active, volatile uint8_t &touched)
{
    ioWrite8(reg, on);
    active = on;
    if (on) {
        touched = 1;
    }
}

#endif
