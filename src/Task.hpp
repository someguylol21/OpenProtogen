#pragma once
#include "Arduino.h"

// core: 0 or 1 to pin, tskNO_AFFINITY to let either core run it
inline TaskHandle_t CreateThread(const char *name, TaskFunction_t func, UBaseType_t priority = 1, BaseType_t core = tskNO_AFFINITY, uint32_t stackSize = 4096, void *arg = nullptr) {
    TaskHandle_t handle = nullptr;
    xTaskCreatePinnedToCore(func, name, stackSize, arg, priority, &handle, core);
    return handle;
}
