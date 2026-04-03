#pragma once

#include <cstdint>

struct SimTaskInfo;
struct SimMutex;

using TaskHandle_t = SimTaskInfo*;
using SemaphoreHandle_t = SimMutex*;
using TickType_t = unsigned;
using BaseType_t = int;

constexpr int pdPASS = 1;
constexpr int pdTRUE = 1;
constexpr int pdFALSE = 0;
constexpr TickType_t portMAX_DELAY = 0xFFFFFFFF;
constexpr int portTICK_PERIOD_MS = 1;

enum eNotifyAction {
  eNoAction = 0,
  eSetBits = 1,
  eIncrement = 2,
  eSetValueWithOverwrite = 3,
  eSetValueWithoutOverwrite = 4,
};

BaseType_t xTaskCreate(void (*fn)(void*), const char* name, unsigned stack, void* param, int prio,
                       TaskHandle_t* handle);
void vTaskDelete(TaskHandle_t h);
TaskHandle_t xTaskGetCurrentTaskHandle();
BaseType_t xTaskNotify(TaskHandle_t h, uint32_t value, eNotifyAction action);
uint32_t ulTaskNotifyTake(BaseType_t clearCountOnExit, TickType_t timeout);

SemaphoreHandle_t xSemaphoreCreateMutex();
BaseType_t xSemaphoreTake(SemaphoreHandle_t m, TickType_t timeout);
BaseType_t xSemaphoreGive(SemaphoreHandle_t m);
TaskHandle_t xSemaphoreGetMutexHolder(SemaphoreHandle_t m);
BaseType_t xQueuePeek(SemaphoreHandle_t m, void* item, TickType_t timeout);
void vSemaphoreDelete(SemaphoreHandle_t m);

void vTaskDelay(unsigned ms);

void vSimTaskEnterCritical();
void vSimTaskExitCritical();

#define taskENTER_CRITICAL(mux) vSimTaskEnterCritical()
#define taskEXIT_CRITICAL(mux) vSimTaskExitCritical()
