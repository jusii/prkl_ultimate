#include "FreeRTOS.h"
TickType_t xTaskGetTickCount(void);
void vTaskDelay(TickType_t ticks);
#define xTaskCreate(function, name, stack, param, prio, handle) ((void)&function)
