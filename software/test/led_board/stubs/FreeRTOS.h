// Stand-in for the host test of the light board: only what bling_board.cc uses
#ifndef LEDBOARD_FREERTOS_H
#define LEDBOARD_FREERTOS_H
#include <stdint.h>
#include <string.h>
typedef uint32_t TickType_t;
typedef int BaseType_t;
#define pdTRUE 1
#define pdFALSE 0
#define portTICK_PERIOD_MS 5
#define portMAX_DELAY 0xFFFFFFFFu
#define configMINIMAL_STACK_SIZE 1600
#define PRIO_REALTIME 9
#endif
