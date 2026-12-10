#pragma once
#include "lwip/sys.h"
typedef sys_mutex_t StaticSemaphore_t;
typedef sys_mutex_t* SemaphoreHandle_t;
#define portMAX_DELAY 0
static inline SemaphoreHandle_t xSemaphoreCreateMutexStatic(StaticSemaphore_t* storage)
{
  return sys_mutex_new(storage) == ERR_OK ? storage : NULL;
}
#define xSemaphoreTake(lock, timeout) sys_mutex_lock(lock)
#define xSemaphoreGive(lock) sys_mutex_unlock(lock)
