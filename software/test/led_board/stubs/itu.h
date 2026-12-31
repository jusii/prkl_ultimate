#ifndef LEDBOARD_ITU_H
#define LEDBOARD_ITU_H
#include <stdint.h>
#define ENTER_SAFE_SECTION
#define LEAVE_SAFE_SECTION
#define UART_RxDataAv 0x01
#include "iomap.h"
#define install_high_irq(nr, handler, context) ((void)0)
#endif
