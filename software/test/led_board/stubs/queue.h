#ifndef LEDBOARD_QUEUE_H
#define LEDBOARD_QUEUE_H
#include "FreeRTOS.h"
typedef int QueueHandle_t;
#define xQueueCreate(length, size) 1
BaseType_t xQueueReceive(QueueHandle_t q, uint8_t *item, TickType_t wait);
BaseType_t xQueueSend(QueueHandle_t q, const uint8_t *item, TickType_t wait);
#define xQueueSendFromISR(q, item, woken) xQueueSend(q, item, 0)
#endif
