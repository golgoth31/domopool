#pragma once

#include <FreeRTOS.h>

#include <cstring>
#include <deque>
#include <mutex>
#include <new>
#include <vector>

struct HostQueue
{
    HostQueue(UBaseType_t capacityValue, UBaseType_t itemSizeValue)
        : capacity(capacityValue), itemSize(itemSizeValue)
    {
    }

    UBaseType_t capacity;
    UBaseType_t itemSize;
    std::deque<std::vector<uint8_t>> messages;
    std::mutex mutex;
};

using QueueHandle_t = HostQueue *;

inline QueueHandle_t xQueueCreate(UBaseType_t capacity, UBaseType_t itemSize)
{
    return new (std::nothrow) HostQueue(capacity, itemSize);
}

inline BaseType_t xQueueSend(QueueHandle_t queue, const void *item, TickType_t)
{
    if (queue == nullptr || item == nullptr)
    {
        return errQUEUE_FULL;
    }

    std::lock_guard<std::mutex> lock(queue->mutex);
    if (queue->messages.size() >= queue->capacity)
    {
        return errQUEUE_FULL;
    }

    const auto *begin = static_cast<const uint8_t *>(item);
    queue->messages.emplace_back(begin, begin + queue->itemSize);
    return pdPASS;
}

inline BaseType_t xQueueReceive(QueueHandle_t queue, void *item, TickType_t)
{
    if (queue == nullptr || item == nullptr)
    {
        return errQUEUE_EMPTY;
    }

    std::lock_guard<std::mutex> lock(queue->mutex);
    if (queue->messages.empty())
    {
        return errQUEUE_EMPTY;
    }

    std::memcpy(item, queue->messages.front().data(), queue->itemSize);
    queue->messages.pop_front();
    return pdPASS;
}
