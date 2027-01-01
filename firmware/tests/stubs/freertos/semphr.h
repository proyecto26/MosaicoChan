// Host stub: the tests run on one thread, so a mutex is always free.
//
// On the robot another task can run in between. fake_other_task() stands for
// it: when set, it is called at each moment when the code under test holds no
// mutex, and can use the same object as if it came from that task.
#pragma once
#include "FreeRTOS.h"
#include <functional>

inline std::function<void()>& fake_other_task() {
    static std::function<void()> task;
    return task;
}
inline int& fake_mutexes_held() {
    static int held = 0;
    return held;
}
inline void fake_task_switch() {
    static bool inside = false;
    if (fake_mutexes_held() == 0 && !inside && fake_other_task()) {
        inside = true;
        fake_other_task()();
        inside = false;
    }
}

inline SemaphoreHandle_t xSemaphoreCreateMutex() { return reinterpret_cast<SemaphoreHandle_t>(1); }
struct StaticSemaphore_t {};
inline SemaphoreHandle_t xSemaphoreCreateMutexStatic(StaticSemaphore_t*) { return xSemaphoreCreateMutex(); }
inline int xSemaphoreTake(SemaphoreHandle_t, TickType_t) {
    fake_task_switch();
    ++fake_mutexes_held();
    return pdTRUE;
}
inline int xSemaphoreGive(SemaphoreHandle_t) {
    --fake_mutexes_held();
    fake_task_switch();
    return pdTRUE;
}
