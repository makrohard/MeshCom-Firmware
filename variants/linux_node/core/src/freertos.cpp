// FreeRTOS calls on the node's tasks. A semaphore is a queue whose items have no size, as in FreeRTOS itself.
#include "freertos/FreeRTOS.h"

#include <cstring>
#include <deque>
#include <vector>

struct PortQueue {
    size_t length = 0, item_size = 0, count = 0;
    std::deque<std::vector<uint8_t>> items;  // unused when item_size is 0
    PortWait *readers = port_wait_new();
    PortWait *writers = port_wait_new();
};

namespace {
uint64_t ticks_to_us(TickType_t ticks) { return ticks == portMAX_DELAY ? PORT_FOREVER : (uint64_t)ticks * 1000; }

// Waits at `where` until ready() or the time is over. The deadline is kept across wake-ups.
template <typename Ready> bool wait_until(PortWait *where, TickType_t ticks, Ready ready) {
    uint64_t timeout = ticks_to_us(ticks);
    uint64_t deadline = timeout == PORT_FOREVER ? PORT_FOREVER : port_now_us() + timeout;
    while (!ready()) {
        uint64_t now = deadline == PORT_FOREVER ? 0 : port_now_us();
        if (deadline != PORT_FOREVER && now >= deadline) return false;
        port_wait(where, deadline == PORT_FOREVER ? PORT_FOREVER : deadline - now);
    }
    return true;
}

QueueHandle_t new_queue(size_t length, size_t item_size, size_t count) {
    PortQueue *q = new PortQueue;
    q->length = length;
    q->item_size = item_size;
    q->count = count;
    return q;
}
}  // namespace

extern "C" {

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t, void *arg, UBaseType_t priority,
                                   TaskHandle_t *handle, BaseType_t) {
    PortTask *t = port_task_create(fn, arg, name, (int)priority);
    if (handle) *handle = t;
    return pdPASS;
}

void vTaskDelete(TaskHandle_t task) { port_task_delete(task); }
void vTaskDelay(TickType_t ticks) { port_sleep_us((uint64_t)ticks * 1000); }
TickType_t xTaskGetTickCount(void) { return (TickType_t)(port_now_us() / 1000); }
TaskHandle_t xTaskGetCurrentTaskHandle(void) { return port_task_self(); }
TaskHandle_t xTaskGetIdleTaskHandleForCPU(UBaseType_t) { return nullptr; }
TaskHandle_t xTaskGetHandle(const char *) { return nullptr; }
const char *pcTaskGetName(TaskHandle_t task) { return port_task_name(task); }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 8192; }  // Linux grows task stacks itself
UBaseType_t uxTaskPriorityGet(TaskHandle_t) { return 1; }
UBaseType_t uxTaskGetNumberOfTasks(void) { return (UBaseType_t)port_task_count(); }

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t item_size) { return new_queue(length, item_size, 0); }

void vQueueDelete(QueueHandle_t q) {
    if (!q) return;
    port_wait_free(q->readers);
    port_wait_free(q->writers);
    delete q;
}

BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t ticks) {
    if (!wait_until(q->writers, ticks, [&] { return q->count < q->length; })) return pdFALSE;
    if (q->item_size) q->items.emplace_back((const uint8_t *)item, (const uint8_t *)item + q->item_size);
    q->count++;
    port_wake_one(q->readers);
    return pdTRUE;
}

BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t ticks) {
    if (!wait_until(q->readers, ticks, [&] { return q->count > 0; })) return pdFALSE;
    if (q->item_size) {
        memcpy(item, q->items.front().data(), q->item_size);
        q->items.pop_front();
    }
    q->count--;
    port_wake_one(q->writers);
    return pdTRUE;
}

UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q) { return (UBaseType_t)q->count; }

SemaphoreHandle_t xSemaphoreCreateMutex(void) { return new_queue(1, 0, 1); }
SemaphoreHandle_t xSemaphoreCreateBinary(void) { return new_queue(1, 0, 0); }
SemaphoreHandle_t xSemaphoreCreateCounting(UBaseType_t max_count, UBaseType_t initial_count) {
    return new_queue(max_count, 0, initial_count);
}

}  // extern "C"
