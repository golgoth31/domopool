#pragma once

#include <FreeRTOS.h>

#include <mutex>
#include <new>

using SemaphoreHandle_t = std::mutex *;

inline SemaphoreHandle_t xSemaphoreCreateMutex()
{
    return new (std::nothrow) std::mutex();
}

inline BaseType_t xSemaphoreTake(SemaphoreHandle_t semaphore, TickType_t)
{
    if (semaphore == nullptr)
    {
        return pdFALSE;
    }
    semaphore->lock();
    return pdPASS;
}

inline BaseType_t xSemaphoreGive(SemaphoreHandle_t semaphore)
{
    if (semaphore == nullptr)
    {
        return pdFALSE;
    }
    semaphore->unlock();
    return pdPASS;
}
