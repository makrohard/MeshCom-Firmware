// FreeRTOS as MeshCom uses it, on the node's own tasks (port.h): tasks, queues, semaphores, critical sections.
// One task runs at a time and is switched only where it waits, so a critical section needs no lock here.
#pragma once
#include <stdint.h>
#include "port.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef unsigned int UBaseType_t;
typedef uint32_t StackType_t;
typedef void (*TaskFunction_t)(void *);
typedef PortTask *TaskHandle_t;
typedef struct PortQueue *QueueHandle_t;
typedef QueueHandle_t SemaphoreHandle_t;

#define pdFALSE 0
#define pdTRUE 1
#define pdPASS 1
#define pdFAIL 0
#define errQUEUE_FULL 0
#define errQUEUE_EMPTY 0
#define configTICK_RATE_HZ 1000
#define portTICK_PERIOD_MS 1
#define portTICK_RATE_MS 1
#define portMAX_DELAY ((TickType_t)0xffffffffUL)
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define pdTICKS_TO_MS(ticks) ((uint32_t)(ticks))
#define tskNO_AFFINITY 0x7fffffff
#define tskIDLE_PRIORITY 0
#define taskSCHEDULER_SUSPENDED 0
#define taskSCHEDULER_NOT_STARTED 1
#define taskSCHEDULER_RUNNING 2

typedef struct { int unused; } portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED { 0 }
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
#define portENTER_CRITICAL_ISR(mux) ((void)(mux))
#define portEXIT_CRITICAL_ISR(mux) ((void)(mux))
#define portENTER_CRITICAL_SAFE(mux) ((void)(mux))
#define portEXIT_CRITICAL_SAFE(mux) ((void)(mux))
#define taskENTER_CRITICAL(mux) ((void)(mux))
#define taskEXIT_CRITICAL(mux) ((void)(mux))
#define portYIELD() port_yield()
#define taskYIELD() port_yield()
#define portYIELD_FROM_ISR(...) ((void)0)
#define xPortGetCoreID() 0
#define xPortInIsrContext() 0

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack, void *arg,
                                   UBaseType_t priority, TaskHandle_t *handle, BaseType_t core);
#define xTaskCreate(fn, name, stack, arg, priority, handle) \
    xTaskCreatePinnedToCore(fn, name, stack, arg, priority, handle, 0)
#define xTaskCreateUniversal xTaskCreatePinnedToCore
void vTaskDelete(TaskHandle_t task);
void vTaskDelay(TickType_t ticks);
TickType_t xTaskGetTickCount(void);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
TaskHandle_t xTaskGetIdleTaskHandleForCPU(UBaseType_t cpu);
TaskHandle_t xTaskGetHandle(const char *name);
const char *pcTaskGetName(TaskHandle_t task);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task);
UBaseType_t uxTaskPriorityGet(TaskHandle_t task);
UBaseType_t uxTaskGetNumberOfTasks(void);
#define vTaskSuspendAll() ((void)0)
#define xTaskResumeAll() (pdFALSE)
#define xTaskGetSchedulerState() (taskSCHEDULER_RUNNING)

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t item_size);
void vQueueDelete(QueueHandle_t queue);
BaseType_t xQueueSend(QueueHandle_t queue, const void *item, TickType_t ticks);
#define xQueueSendToBack xQueueSend
BaseType_t xQueueReceive(QueueHandle_t queue, void *item, TickType_t ticks);
UBaseType_t uxQueueMessagesWaiting(QueueHandle_t queue);

SemaphoreHandle_t xSemaphoreCreateMutex(void);
SemaphoreHandle_t xSemaphoreCreateBinary(void);
SemaphoreHandle_t xSemaphoreCreateCounting(UBaseType_t max_count, UBaseType_t initial_count);
#define xSemaphoreTake(sem, ticks) xQueueReceive(sem, 0, ticks)
#define xSemaphoreGive(sem) xQueueSend(sem, 0, 0)
#define vSemaphoreDelete(sem) vQueueDelete(sem)

#ifdef __cplusplus
}
#endif
